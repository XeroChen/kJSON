#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "kjson_stream.h"

/* 0 selects the byte DFA, 1 portable word loads, 2 the target ABI's scanner. */
#ifndef KJSON_SCAN_MODE
#define KJSON_SCAN_MODE 2
#endif
#if KJSON_SCAN_MODE == 2 && defined(__SSE2__)
#include <emmintrin.h>
#define KJSON_SSE2 1
#endif

#if KJSON_SCAN_MODE
static size_t plain_prefix(const unsigned char *data, size_t size, unsigned quote) {
    size_t i = 0;
#ifdef KJSON_SSE2
    const __m128i q = _mm_set1_epi8((char)quote);
    const __m128i slash = _mm_set1_epi8(92), space = _mm_set1_epi8(32);
    for (; size - i >= 16; i += 16) {
        __m128i v = _mm_loadu_si128((const __m128i *)(data + i));
        __m128i special = _mm_or_si128(_mm_cmpeq_epi8(v, q), _mm_cmpeq_epi8(v, slash));
        /* Signed comparison also catches all bytes with the high bit set. */
        unsigned mask = (unsigned)_mm_movemask_epi8(_mm_or_si128(special, _mm_cmplt_epi8(v, space)));
        if (mask) return i + (unsigned)__builtin_ctz(mask);
    }
#else
    const uint64_t ones = UINT64_C(0x0101010101010101), high = ones * 128;
    for (; size - i >= 8; i += 8) {
        uint64_t word;
        memcpy(&word, data + i, sizeof word);
        uint64_t q = word ^ (ones * quote), slash = word ^ (ones * 92);
        if ((word | ((word - ones * 32) & ~word) |
             ((q - ones) & ~q) | ((slash - ones) & ~slash)) & high) break;
    }
#endif
    while (i < size && data[i] >= 32 && data[i] < 128 && data[i] != quote && data[i] != 92) ++i;
    return i;
}
#endif

enum expectation {
    ROOT_VALUE, ROOT_END, ARRAY_FIRST, ARRAY_VALUE, ARRAY_END,
    OBJECT_FIRST, OBJECT_KEY, OBJECT_COLON, OBJECT_VALUE, OBJECT_END
};
enum lexer {
    IDLE, STRING, STRICT_ATOM, LOOSE_ATOM, IDENTIFIER,
    COMMENT_SLASH, COMMENT_LINE, COMMENT_BLOCK, COMMENT_STAR
};
enum lifecycle { READY, ACTIVE, FINISHED, FAILED };

struct kjson_parser_s {
    kjson_config_t config;
    kjson_event_handlers_t handlers;
    void *user;
    enum lifecycle life;
    enum expectation expect;
    enum lexer lex;
    kjson_status_t error;
    size_t offset, depth;
    /* Raw payload = saved bytes in scratch followed by a borrowed fragment. */
    const unsigned char *fragment;
    unsigned char *scratch;
    size_t length, saved, capacity;
    void (*token_handler)(const char *, size_t, void *);
    int cs, is_key;
    unsigned id_escape, id_code;
    unsigned char utf[4];
    unsigned utf_used;
    unsigned char short_token[64];
    unsigned char stack[];
};

/* String and strict-scalar lexical states resume at the exact byte boundary.
   A scalar consumes its delimiter as lookahead; the structural parser sees it again. */
%%{
    machine lex;
    alphtype unsigned char;
    getkey data[p];
    action stop { *closed = 1; fbreak; }
    action zero_single { fgoto single_zero; }
    action zero_double { fgoto double_zero; }
    # Resume the block scan after the DFA has consumed a special sequence.
    # On short tails it is cheaper to stay inside the DFA.
    action resume_strict { if (KJSON_SCAN_MODE && pe - p > 32) { fnext strict_string; fbreak; } }
    action resume_single { if (KJSON_SCAN_MODE && pe - p > 32) { fnext single; fbreak; } }
    action resume_double { if (KJSON_SCAN_MODE && pe - p > 32) { fnext double5; fbreak; } }
    cont = 0x80..0xbf;
    wide = 0xc2..0xdf cont | 0xe0 0xa0..0xbf cont | 0xe1..0xec cont{2} |
           0xed 0x80..0x9f cont | 0xee..0xef cont{2} | 0xf0 0x90..0xbf cont{2} |
           0xf1..0xf3 cont{3} | 0xf4 0x80..0x8f cont{2};
    slash = 0x5c;
    escaped = slash ( [bfnrt/] | '"' | slash | 'u' xdigit{4} );
    escaped5 = slash ((0..127 - (digit | [xu])) | wide | 'x' xdigit{2} |
                      'u' xdigit{4} | '\r\n');
    strict_string := ((0x20..0x7f - ('"' | slash)) @resume_strict | wide | escaped)* '"' @stop;
    single := ((0..127 - ("'" | slash | '\r' | '\n')) @resume_single | wide | escaped5 |
               (slash '0' @zero_single))* "'" @stop;
    double5 := ((0..127 - ('"' | slash | '\r' | '\n')) @resume_double | wide | escaped5 |
                (slash '0' @zero_double))* '"' @stop;
    single_zero := (any - digit) @{ fhold; fgoto single; };
    double_zero := (any - digit) @{ fhold; fgoto double5; };
    number = '-'? ('0' | [1-9] digit*) ('.' digit+)? ([eE] ('+' | '-')? digit+)?;
    atom := (number | 'true' | 'false' | 'null') ([ \r\n\t,\]}] @stop)?;
    write data;
}%%

static size_t scan_dfa(int *state, const unsigned char *data, size_t pe, int *closed) {
    size_t p = 0;
    int cs = *state;
    %% write exec;
    *state = cs;
    return p;
}

static kjson_status_t fail(kjson_parser_t *s, kjson_status_t status, size_t at,
                           const char *reason) {
    s->life = FAILED;
    s->error = status;
    if (s->handlers.on_error) {
        char message[128];
        int n = snprintf(message, sizeof(message), "%s at byte %zu", reason, at);
        s->handlers.on_error(message, (size_t)n, s->user);
    }
    return status;
}

static int syntax(kjson_parser_t *s, size_t at, const char *reason) {
    return fail(s, KJSON_ERROR_INVALID_JSON, at, reason);
}

static int spill(kjson_parser_t *s, size_t at) {
    if (s->fragment) {
        if (s->capacity < s->length) {
            size_t cap = s->capacity <= SIZE_MAX / 2 ? s->capacity * 2 : SIZE_MAX;
            if (cap < 64) cap = 64;
            if (cap < s->length) cap = s->length;
            unsigned char *buf;
            if (cap <= sizeof(s->short_token)) {
                buf = s->short_token;
            } else if (s->scratch == s->short_token) {
                buf = malloc(cap);
                if (buf) memcpy(buf, s->short_token, s->saved);
            } else {
                buf = realloc(s->scratch, cap);
            }
            if (!buf) return fail(s, KJSON_ERROR_MEMORY, at, "Cannot retain token");
            s->scratch = buf;
            s->capacity = cap;
        }
        memcpy(s->scratch + s->saved, s->fragment, s->length - s->saved);
        s->saved = s->length;
        s->fragment = NULL;
    }
    return KJSON_OK;
}

static int append(kjson_parser_t *s, const unsigned char *bytes, size_t n, size_t at) {
    if (!n) return KJSON_OK;
    size_t limit = s->config.max_string_length;
    if (limit && (s->is_key || s->lex == STRING) && n > limit - s->length)
        return fail(s, KJSON_ERROR_MAX_STRING_LENGTH_EXCEEDED, at + (limit - s->length),
                    "String length limit exceeded");
    if (s->token_handler) {
        if (s->fragment && s->fragment + (s->length - s->saved) != bytes) {
            if (spill(s, at)) return s->error;
        }
        if (!s->fragment) s->fragment = bytes;
    }
    s->length += n;
    return KJSON_OK;
}

static void start_token(kjson_parser_t *s, enum lexer kind, int key) {
    s->lex = kind;
    s->is_key = key;
    s->token_handler = key ? s->handlers.on_key : s->handlers.on_value;
    s->length = s->saved = 0;
    s->fragment = NULL;
}

static int emit(kjson_parser_t *s, size_t at) {
    if (s->token_handler) {
        const unsigned char *bytes = s->fragment;
        if (s->saved) {
            if (spill(s, at)) return s->error;
            bytes = s->scratch;
        }
        s->token_handler(bytes ? (const char *)bytes : "", s->length, s->user);
    }
    s->fragment = NULL;
    s->length = s->saved = 0;
    s->lex = IDLE;
    return KJSON_OK;
}

static int hex_digit(unsigned c) {
    if (c >= '0' && c <= '9') return (int)c - '0';
    c |= 32;
    return c >= 'a' && c <= 'f' ? (int)c - 'a' + 10 : -1;
}

static unsigned identifier_kind(unsigned c) {
    if (c < 128) {
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '$' || c == '_')
            return 2;
        return c >= '0' && c <= '9';
    }
    static const struct { uint32_t first, last; unsigned char kind; } ranges[] = {
#include "identifier_ranges.inc"
    };
    size_t lo = 0, hi = sizeof(ranges) / sizeof(ranges[0]);
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (c < ranges[mid].first) hi = mid;
        else if (c > ranges[mid].last) lo = mid + 1;
        else return ranges[mid].kind;
    }
    return 0;
}

/* Whitespace can terminate an unquoted key. A partial UTF-8 prefix can
   establish a key-length violation as soon as it excludes every such space. */
static int includes_wide_space(unsigned first, unsigned last) {
    static const uint16_t ranges[][2] = {
        {0xa0,0xa0}, {0x1680,0x1680}, {0x2000,0x200a}, {0x2028,0x2029},
        {0x202f,0x202f}, {0x205f,0x205f}, {0x3000,0x3000}, {0xfeff,0xfeff}
    };
    for (size_t i = 0; i < sizeof ranges / sizeof ranges[0]; ++i) {
        if (last < ranges[i][0]) break;
        if (first <= ranges[i][1]) return 1;
    }
    return 0;
}

static int whitespace(unsigned c, int json5) {
    if (c == ' ' || c == 9 || c == 10 || c == 13) return 1;
    return json5 && (c < 128 ? c == 11 || c == 12 : includes_wide_space(c, c));
}

static int separator(unsigned c) {
    return c == ',' || c == ']' || c == '}' || c == '[' || c == '{' ||
           c == ':' || c == '"' || c == '/';
}

/* Decode a non-ASCII character for identifiers, trivia or a tolerant scalar.
   Strings use the DFA's UTF-8 states directly. */
static int wide_char(kjson_parser_t *s, const unsigned char *data, size_t size,
                     size_t *index, unsigned *cp, const unsigned char **bytes,
                     size_t *width) {
    size_t start = *index;
    unsigned old = s->utf_used;
    unsigned first = old ? s->utf[0] : data[(*index)++];
    if (first < 0xc2 || first > 0xf4)
        return syntax(s, s->offset + start, "Invalid UTF-8 lead byte");
    unsigned total = first < 0xe0 ? 2 : first < 0xf0 ? 3 : 4;
    unsigned used = old ? old : 1;
    unsigned value = first & (0x7f >> total);
    for (unsigned j = 1; j < used; ++j) value = (value << 6) | (s->utf[j] & 63);
    int key = s->lex == IDENTIFIER || (s->lex == IDLE &&
              (s->expect == OBJECT_FIRST || s->expect == OBJECT_KEY));
    size_t limit = s->config.max_string_length;
    size_t remaining = (limit && s->lex == IDENTIFIER) ? limit - s->length : limit;
    for (;;) {
        if (s->config.allow_json5 && key && limit && used > remaining) {
            unsigned shift = (total - used) * 6;
            unsigned low = value << shift, high = low + (1u << shift) - 1;
            if (!includes_wide_space(low, high))
                return fail(s, KJSON_ERROR_MAX_STRING_LENGTH_EXCEEDED,
                            s->offset + start - old + remaining, "String length limit exceeded");
        }
        if (used == total || *index == size) break;
        unsigned c = data[*index];
        if (c < 0x80 || c > 0xbf || (used == 1 &&
            ((first == 0xe0 && c < 0xa0) || (first == 0xed && c >= 0xa0) ||
             (first == 0xf0 && c < 0x90) || (first == 0xf4 && c >= 0x90))))
            return syntax(s, s->offset + *index, "Invalid UTF-8 continuation");
        value = (value << 6) | (c & 63);
        ++used;
        ++*index;
    }
    const unsigned char *raw = data + start;
    if (old || used < total) {
        memcpy(s->utf + old, raw, *index - start);
        raw = s->utf;
    }
    s->utf_used = used < total ? used : 0;
    if (s->utf_used) return KJSON_OK;
    *bytes = raw;
    *width = total;
    *cp = value;
    return KJSON_OK;
}

static int identifier_byte(kjson_parser_t *s, unsigned c, const unsigned char *bytes,
                           size_t n, size_t at) {
    if (s->id_escape) {
        if (s->id_escape == 1) {
            if (c != 'u') return syntax(s, at, "Expected identifier Unicode escape");
            s->id_code = 0;
        } else {
            int digit = hex_digit(c);
            if (digit < 0) return syntax(s, at, "Invalid identifier escape");
            s->id_code = s->id_code * 16 + (unsigned)digit;
        }
        if (++s->id_escape == 6) {
            unsigned minimum = s->length == 5 ? 2 : 1;
            if (identifier_kind(s->id_code) < minimum)
                return syntax(s, at, "Invalid escaped identifier character");
            s->id_escape = 0;
        }
    } else if (c == 0x5c) {
        s->id_escape = 1;
    } else if (identifier_kind(c) < (s->length ? 1u : 2u)) {
        return syntax(s, at, "Invalid identifier character");
    }
    return append(s, bytes, n, at);
}

static int wants_value(enum expectation e) {
    return e == ROOT_VALUE || e == ARRAY_FIRST || e == ARRAY_VALUE || e == OBJECT_VALUE;
}
static enum expectation after_value(enum expectation e) {
    if (e == ROOT_VALUE) return ROOT_END;
    return e == OBJECT_VALUE ? OBJECT_END : ARRAY_END;
}

/* Dispatch complete code points outside quoted strings and strict primitives. */
static int dispatch(kjson_parser_t *s, unsigned c, const unsigned char *bytes,
                    size_t n, size_t at) {
    int json5 = s->config.allow_json5;
    switch (s->lex) {
    case COMMENT_SLASH:
        if (c == '/') s->lex = COMMENT_LINE;
        else if (c == '*') s->lex = COMMENT_BLOCK;
        else return syntax(s, at, "Expected a comment");
        return KJSON_OK;
    case COMMENT_LINE:
        if (c == '\r' || c == '\n' || c == 0x2028 || c == 0x2029) s->lex = IDLE;
        return KJSON_OK;
    case COMMENT_STAR:
        if (c == '/') { s->lex = IDLE; return KJSON_OK; }
        /* fall through */
    case COMMENT_BLOCK:
        s->lex = c == '*' ? COMMENT_STAR : COMMENT_BLOCK;
        return KJSON_OK;
    case IDENTIFIER:
        if (s->id_escape || (!whitespace(c, 1) && !separator(c)))
            return identifier_byte(s, c, bytes, n, at);
        if (emit(s, at)) return s->error;
        break;
    case LOOSE_ATOM:
        if (!whitespace(c, 1) && !separator(c)) return append(s, bytes, n, at);
        if (emit(s, at)) return s->error;
        break;
    default: break;
    }

    if (whitespace(c, json5)) return KJSON_OK;
    enum expectation e = s->expect;
    if (c == '/' && json5) { s->lex = COMMENT_SLASH; return KJSON_OK; }
    if (c == ']' || c == '}') {
        int array = c == ']';
        int permitted = array ? (e == ARRAY_FIRST || e == ARRAY_END || (json5 && e == ARRAY_VALUE))
                              : (e == OBJECT_FIRST || e == OBJECT_END || (json5 && e == OBJECT_KEY));
        if (!permitted) return syntax(s, at, "Unexpected closing delimiter");
        s->expect = s->stack[--s->depth];
        void (*handler)(size_t, void *) = array ? s->handlers.on_array_end : s->handlers.on_object_end;
        if (handler) handler(at, s->user);
        return KJSON_OK;
    }
    if (c == ',') {
        if (e == ARRAY_END) s->expect = ARRAY_VALUE;
        else if (e == OBJECT_END) s->expect = OBJECT_KEY;
        else return syntax(s, at, "Unexpected comma");
        return KJSON_OK;
    }
    if (c == ':') {
        if (e != OBJECT_COLON) return syntax(s, at, "Unexpected colon");
        s->expect = OBJECT_VALUE;
        return KJSON_OK;
    }
    int key = e == OBJECT_FIRST || e == OBJECT_KEY;
    if (!key && !wants_value(e)) return syntax(s, at, "Unexpected token");
    if (c == '"' || (json5 && c == '\'')) {
        start_token(s, STRING, key);
        s->cs = !json5 ? lex_en_strict_string : c == '"' ? lex_en_double5 : lex_en_single;
        s->expect = key ? OBJECT_COLON : after_value(e);
    } else if (key) {
        if (!json5) return syntax(s, at, "Expected quoted key");
        start_token(s, IDENTIFIER, 1);
        s->expect = OBJECT_COLON;
        return identifier_byte(s, c, bytes, n, at);
    } else if (c == '{' || c == '[') {
        if (s->depth == s->config.max_depth)
            return fail(s, KJSON_ERROR_MAX_DEPTH_EXCEEDED, at, "Nesting depth exceeded");
        s->stack[s->depth++] = (unsigned char)after_value(e);
        s->expect = c == '{' ? OBJECT_FIRST : ARRAY_FIRST;
        void (*handler)(size_t, void *) = c == '{' ? s->handlers.on_object_start : s->handlers.on_array_start;
        if (handler) handler(at, s->user);
    } else if (json5) {
        start_token(s, LOOSE_ATOM, 0);
        s->expect = after_value(e);
        return append(s, bytes, n, at);
    } else {
        return syntax(s, at, "Expected JSON value");
    }
    return KJSON_OK;
}

/* A delimited integer can be validated and emitted without entering the
   resumable decimal/exponent DFA. An incomplete prefix stays on the DFA path. */
static size_t complete_integer(const unsigned char *p, size_t size) {
    size_t i = *p == '-';
    if (i == size || p[i] < '0' || p[i] > '9') return 0;
    if (p[i++] != '0')
        while (i < size && p[i] >= '0' && p[i] <= '9') ++i;
    if (i == size) return 0;
    switch (p[i]) {
    case ',': case ']': case '}': case ' ': case 9: case 10: case 13: return i;
    default: return 0;
    }
}

static int consume(kjson_parser_t *s, const unsigned char *data, size_t length, int final) {
    if (length > SIZE_MAX - s->offset)
        return fail(s, KJSON_ERROR_MEMORY, s->offset, "Document offset overflow");
    size_t i = 0;
    while (i < length) {
        size_t at = s->offset + i;
        if (s->lex == IDLE && !s->config.allow_json5 && wants_value(s->expect)) {
            unsigned c = data[i];
            if (c == '-' || (c >= '0' && c <= '9') || c == 't' || c == 'f' || c == 'n') {
                if (c <= '9') {
                    size_t n = complete_integer(data + i, length - i);
                    if (n) {
                        s->expect = after_value(s->expect);
                        if (s->handlers.on_value)
                            s->handlers.on_value((const char *)data + i, n, s->user);
                        i += n;
                        continue;
                    }
                }
                start_token(s, STRICT_ATOM, 0);
                s->cs = lex_en_atom;
                s->expect = after_value(s->expect);
            }
        }
        if (s->lex == STRING || s->lex == STRICT_ATOM) {
            int string = s->lex == STRING;
            size_t span = length - i;
            if (string && s->config.max_string_length) {
                size_t budget = s->config.max_string_length - s->length;
                if (span > budget) span = budget + 1;
            }
            int closed = 0;
            size_t used = 0;
#if KJSON_SCAN_MODE
            if (string && (s->cs == lex_en_strict_string || s->cs == lex_en_single ||
                           s->cs == lex_en_double5)) {
                unsigned quote = s->cs == lex_en_single ? 39 : 34;
                used = plain_prefix(data + i, span, quote);
                if (used < span && data[i + used] == quote) {
                    ++used;
                    closed = 1;
                }
            }
#endif
            if (!closed && used < span)
                used += scan_dfa(&s->cs, data + i + used, span - used, &closed);
            size_t payload = used - (size_t)closed;
            if (closed && !s->length) {
                /* The complete payload and delimiter are in this buffer. */
                if (s->token_handler)
                    s->token_handler((const char *)data + i, payload, s->user);
                s->lex = IDLE;
                i += payload + (size_t)string;
                continue;
            }
            if (append(s, data + i, payload, at)) return s->error;
            i += payload;
            if (s->cs == lex_error)
                return syntax(s, s->offset + i, string ? "Invalid string" : "Invalid JSON scalar");
            if (closed) {
                if (emit(s, s->offset + i)) return s->error;
                if (string) ++i;
            }
            continue;
        }
        const unsigned char *bytes = data + i;
        unsigned c = *bytes;
        size_t width = 1;
        if (c >= 128 || s->utf_used) {
            at -= s->utf_used;
            if (wide_char(s, data, length, &i, &c, &bytes, &width)) return s->error;
            if (s->utf_used) break;
        } else {
            ++i;
        }
        if (dispatch(s, c, bytes, width, at)) return s->error;
        /* A split code point lives in the reusable UTF-8 staging buffer. */
        if (bytes == s->utf && spill(s, at)) return s->error;
    }
    s->offset += length;
    if (!final) return spill(s, s->offset);
    if (s->utf_used) return syntax(s, s->offset, "Incomplete UTF-8");
    if (s->lex == LOOSE_ATOM || (s->lex == STRICT_ATOM && s->cs >= lex_first_final) ||
        (s->lex == IDENTIFIER && !s->id_escape)) {
        if (emit(s, s->offset)) return s->error;
    }
    if ((s->lex != IDLE && s->lex != COMMENT_LINE) || s->expect != ROOT_END)
        return syntax(s, s->offset, "Unexpected end of document");
    s->life = FINISHED;
    return KJSON_OK;
}

kjson_parser_t *kjson_parser_create(kjson_config_t *config) {
    kjson_config_t limits = config ? *config : (kjson_config_t){32, 0, 1};
    if (limits.max_depth > SIZE_MAX - sizeof(kjson_parser_t)) return NULL;
    kjson_parser_t *s = malloc(sizeof(*s) + limits.max_depth);
    if (s) {
        *s = (kjson_parser_t){.config = limits};
    }
    return s;
}

void kjson_parser_reset(kjson_parser_t *s) {
    if (s) {
        kjson_config_t limits = s->config;
        if (s->scratch != s->short_token) free(s->scratch);
        *s = (kjson_parser_t){.config = limits};
    }
}

void kjson_parser_destroy(kjson_parser_t *s) {
    if (s && s->scratch != s->short_token) free(s->scratch);
    free(s);
}

int kjson_begin(kjson_parser_t *s, const kjson_event_handlers_t *handlers, void *user_data) {
    if (!s || s->life != READY) return KJSON_STREAM_INVALID_STATE;
    if (handlers) s->handlers = *handlers;
    s->user = user_data;
    s->life = ACTIVE;
    return KJSON_OK;
}

int kjson_feed(kjson_parser_t *s, const char *data, size_t length) {
    if (s && s->life == FAILED) return s->error;
    if (!s || s->life != ACTIVE || (!data && length)) return KJSON_STREAM_INVALID_STATE;
    return consume(s, (const unsigned char *)data, length, 0);
}

int kjson_finish(kjson_parser_t *s) {
    if (s && s->life == FAILED) return s->error;
    if (s && s->life == FINISHED) return KJSON_OK;
    if (!s || s->life != ACTIVE) return KJSON_STREAM_INVALID_STATE;
    return consume(s, NULL, 0, 1);
}

kjson_status_t kjson_parse(kjson_parser_t *s, const char *data, size_t length,
                           kjson_event_handlers_t *handlers, void *user_data) {
    if (!s || !data || kjson_begin(s, handlers, user_data) != KJSON_OK)
        return KJSON_ERROR_INVALID_JSON;
    return consume(s, (const unsigned char *)data, length, 1);
}
