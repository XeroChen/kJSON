
#line 1 "src/kjson.rl"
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

#line 79 "src/kjson.c"
static const int lex_start = 1;
static const int lex_first_final = 58;
static const int lex_error = 0;

static const int lex_en_strict_string = 15;
static const int lex_en_single = 28;
static const int lex_en_double5 = 42;
static const int lex_en_single_zero = 56;
static const int lex_en_double_zero = 57;
static const int lex_en_atom = 1;


#line 108 "src/kjson.rl"


static size_t scan_dfa(int *state, const unsigned char *data, size_t pe, int *closed) {
    size_t p = 0;
    int cs = *state;

#line 95 "src/kjson.c"
	{
	if ( p == pe )
		goto _test_eof;
	goto _resume;

_again:
	switch ( cs ) {
		case 1: goto st1;
		case 0: goto st0;
		case 2: goto st2;
		case 58: goto st58;
		case 59: goto st59;
		case 3: goto st3;
		case 60: goto st60;
		case 4: goto st4;
		case 5: goto st5;
		case 61: goto st61;
		case 62: goto st62;
		case 6: goto st6;
		case 7: goto st7;
		case 8: goto st8;
		case 9: goto st9;
		case 63: goto st63;
		case 10: goto st10;
		case 11: goto st11;
		case 12: goto st12;
		case 13: goto st13;
		case 14: goto st14;
		case 15: goto st15;
		case 64: goto st64;
		case 16: goto st16;
		case 17: goto st17;
		case 18: goto st18;
		case 19: goto st19;
		case 20: goto st20;
		case 21: goto st21;
		case 22: goto st22;
		case 23: goto st23;
		case 24: goto st24;
		case 25: goto st25;
		case 26: goto st26;
		case 27: goto st27;
		case 28: goto st28;
		case 65: goto st65;
		case 29: goto st29;
		case 30: goto st30;
		case 31: goto st31;
		case 32: goto st32;
		case 33: goto st33;
		case 34: goto st34;
		case 35: goto st35;
		case 36: goto st36;
		case 37: goto st37;
		case 38: goto st38;
		case 39: goto st39;
		case 40: goto st40;
		case 41: goto st41;
		case 42: goto st42;
		case 66: goto st66;
		case 43: goto st43;
		case 44: goto st44;
		case 45: goto st45;
		case 46: goto st46;
		case 47: goto st47;
		case 48: goto st48;
		case 49: goto st49;
		case 50: goto st50;
		case 51: goto st51;
		case 52: goto st52;
		case 53: goto st53;
		case 54: goto st54;
		case 55: goto st55;
		case 56: goto st56;
		case 67: goto st67;
		case 57: goto st57;
		case 68: goto st68;
	default: break;
	}

	if ( ++p == pe )
		goto _test_eof;
_resume:
	switch ( cs )
	{
st1:
	if ( ++p == pe )
		goto _test_eof1;
case 1:
	switch( ( data[p]) ) {
		case 45u: goto st2;
		case 48u: goto st58;
		case 102u: goto st6;
		case 110u: goto st10;
		case 116u: goto st13;
	}
	if ( 49u <= ( data[p]) && ( data[p]) <= 57u )
		goto st62;
	goto st0;
st0:
cs = 0;
	goto _out;
st2:
	if ( ++p == pe )
		goto _test_eof2;
case 2:
	if ( ( data[p]) == 48u )
		goto st58;
	if ( 49u <= ( data[p]) && ( data[p]) <= 57u )
		goto st62;
	goto st0;
st58:
	if ( ++p == pe )
		goto _test_eof58;
case 58:
	switch( ( data[p]) ) {
		case 13u: goto tr68;
		case 32u: goto tr68;
		case 44u: goto tr68;
		case 46u: goto st3;
		case 69u: goto st4;
		case 93u: goto tr68;
		case 101u: goto st4;
		case 125u: goto tr68;
	}
	if ( 9u <= ( data[p]) && ( data[p]) <= 10u )
		goto tr68;
	goto st0;
tr68:
#line 82 "src/kjson.rl"
	{ *closed = 1; {p++; cs = 59; goto _out;} }
	goto st59;
st59:
	if ( ++p == pe )
		goto _test_eof59;
case 59:
#line 229 "src/kjson.c"
	goto st0;
st3:
	if ( ++p == pe )
		goto _test_eof3;
case 3:
	if ( 48u <= ( data[p]) && ( data[p]) <= 57u )
		goto st60;
	goto st0;
st60:
	if ( ++p == pe )
		goto _test_eof60;
case 60:
	switch( ( data[p]) ) {
		case 13u: goto tr68;
		case 32u: goto tr68;
		case 44u: goto tr68;
		case 69u: goto st4;
		case 93u: goto tr68;
		case 101u: goto st4;
		case 125u: goto tr68;
	}
	if ( ( data[p]) > 10u ) {
		if ( 48u <= ( data[p]) && ( data[p]) <= 57u )
			goto st60;
	} else if ( ( data[p]) >= 9u )
		goto tr68;
	goto st0;
st4:
	if ( ++p == pe )
		goto _test_eof4;
case 4:
	switch( ( data[p]) ) {
		case 43u: goto st5;
		case 45u: goto st5;
	}
	if ( 48u <= ( data[p]) && ( data[p]) <= 57u )
		goto st61;
	goto st0;
st5:
	if ( ++p == pe )
		goto _test_eof5;
case 5:
	if ( 48u <= ( data[p]) && ( data[p]) <= 57u )
		goto st61;
	goto st0;
st61:
	if ( ++p == pe )
		goto _test_eof61;
case 61:
	switch( ( data[p]) ) {
		case 13u: goto tr68;
		case 32u: goto tr68;
		case 44u: goto tr68;
		case 93u: goto tr68;
		case 125u: goto tr68;
	}
	if ( ( data[p]) > 10u ) {
		if ( 48u <= ( data[p]) && ( data[p]) <= 57u )
			goto st61;
	} else if ( ( data[p]) >= 9u )
		goto tr68;
	goto st0;
st62:
	if ( ++p == pe )
		goto _test_eof62;
case 62:
	switch( ( data[p]) ) {
		case 13u: goto tr68;
		case 32u: goto tr68;
		case 44u: goto tr68;
		case 46u: goto st3;
		case 69u: goto st4;
		case 93u: goto tr68;
		case 101u: goto st4;
		case 125u: goto tr68;
	}
	if ( ( data[p]) > 10u ) {
		if ( 48u <= ( data[p]) && ( data[p]) <= 57u )
			goto st62;
	} else if ( ( data[p]) >= 9u )
		goto tr68;
	goto st0;
st6:
	if ( ++p == pe )
		goto _test_eof6;
case 6:
	if ( ( data[p]) == 97u )
		goto st7;
	goto st0;
st7:
	if ( ++p == pe )
		goto _test_eof7;
case 7:
	if ( ( data[p]) == 108u )
		goto st8;
	goto st0;
st8:
	if ( ++p == pe )
		goto _test_eof8;
case 8:
	if ( ( data[p]) == 115u )
		goto st9;
	goto st0;
st9:
	if ( ++p == pe )
		goto _test_eof9;
case 9:
	if ( ( data[p]) == 101u )
		goto st63;
	goto st0;
st63:
	if ( ++p == pe )
		goto _test_eof63;
case 63:
	switch( ( data[p]) ) {
		case 13u: goto tr68;
		case 32u: goto tr68;
		case 44u: goto tr68;
		case 93u: goto tr68;
		case 125u: goto tr68;
	}
	if ( 9u <= ( data[p]) && ( data[p]) <= 10u )
		goto tr68;
	goto st0;
st10:
	if ( ++p == pe )
		goto _test_eof10;
case 10:
	if ( ( data[p]) == 117u )
		goto st11;
	goto st0;
st11:
	if ( ++p == pe )
		goto _test_eof11;
case 11:
	if ( ( data[p]) == 108u )
		goto st12;
	goto st0;
st12:
	if ( ++p == pe )
		goto _test_eof12;
case 12:
	if ( ( data[p]) == 108u )
		goto st63;
	goto st0;
st13:
	if ( ++p == pe )
		goto _test_eof13;
case 13:
	if ( ( data[p]) == 114u )
		goto st14;
	goto st0;
st14:
	if ( ++p == pe )
		goto _test_eof14;
case 14:
	if ( ( data[p]) == 117u )
		goto st9;
	goto st0;
tr17:
	cs = 15;
#line 87 "src/kjson.rl"
	{ if (KJSON_SCAN_MODE && pe - p > 32) { cs = 15; {p++; goto _out;} } }
	goto _again;
st15:
	if ( ++p == pe )
		goto _test_eof15;
case 15:
#line 396 "src/kjson.c"
	switch( ( data[p]) ) {
		case 34u: goto tr18;
		case 92u: goto st16;
		case 224u: goto st22;
		case 237u: goto st24;
		case 240u: goto st25;
		case 244u: goto st27;
	}
	if ( ( data[p]) < 194u ) {
		if ( 32u <= ( data[p]) && ( data[p]) <= 127u )
			goto tr17;
	} else if ( ( data[p]) > 223u ) {
		if ( ( data[p]) > 239u ) {
			if ( 241u <= ( data[p]) && ( data[p]) <= 243u )
				goto st26;
		} else if ( ( data[p]) >= 225u )
			goto st23;
	} else
		goto st21;
	goto st0;
tr18:
#line 82 "src/kjson.rl"
	{ *closed = 1; {p++; cs = 64; goto _out;} }
	goto st64;
st64:
	if ( ++p == pe )
		goto _test_eof64;
case 64:
#line 423 "src/kjson.c"
	goto st0;
st16:
	if ( ++p == pe )
		goto _test_eof16;
case 16:
	switch( ( data[p]) ) {
		case 34u: goto st15;
		case 47u: goto st15;
		case 92u: goto st15;
		case 98u: goto st15;
		case 102u: goto st15;
		case 110u: goto st15;
		case 114u: goto st15;
		case 116u: goto st15;
		case 117u: goto st17;
	}
	goto st0;
st17:
	if ( ++p == pe )
		goto _test_eof17;
case 17:
	if ( ( data[p]) < 65u ) {
		if ( 48u <= ( data[p]) && ( data[p]) <= 57u )
			goto st18;
	} else if ( ( data[p]) > 70u ) {
		if ( 97u <= ( data[p]) && ( data[p]) <= 102u )
			goto st18;
	} else
		goto st18;
	goto st0;
st18:
	if ( ++p == pe )
		goto _test_eof18;
case 18:
	if ( ( data[p]) < 65u ) {
		if ( 48u <= ( data[p]) && ( data[p]) <= 57u )
			goto st19;
	} else if ( ( data[p]) > 70u ) {
		if ( 97u <= ( data[p]) && ( data[p]) <= 102u )
			goto st19;
	} else
		goto st19;
	goto st0;
st19:
	if ( ++p == pe )
		goto _test_eof19;
case 19:
	if ( ( data[p]) < 65u ) {
		if ( 48u <= ( data[p]) && ( data[p]) <= 57u )
			goto st20;
	} else if ( ( data[p]) > 70u ) {
		if ( 97u <= ( data[p]) && ( data[p]) <= 102u )
			goto st20;
	} else
		goto st20;
	goto st0;
st20:
	if ( ++p == pe )
		goto _test_eof20;
case 20:
	if ( ( data[p]) < 65u ) {
		if ( 48u <= ( data[p]) && ( data[p]) <= 57u )
			goto st15;
	} else if ( ( data[p]) > 70u ) {
		if ( 97u <= ( data[p]) && ( data[p]) <= 102u )
			goto st15;
	} else
		goto st15;
	goto st0;
st21:
	if ( ++p == pe )
		goto _test_eof21;
case 21:
	if ( 128u <= ( data[p]) && ( data[p]) <= 191u )
		goto st15;
	goto st0;
st22:
	if ( ++p == pe )
		goto _test_eof22;
case 22:
	if ( 160u <= ( data[p]) && ( data[p]) <= 191u )
		goto st21;
	goto st0;
st23:
	if ( ++p == pe )
		goto _test_eof23;
case 23:
	if ( 128u <= ( data[p]) && ( data[p]) <= 191u )
		goto st21;
	goto st0;
st24:
	if ( ++p == pe )
		goto _test_eof24;
case 24:
	if ( 128u <= ( data[p]) && ( data[p]) <= 159u )
		goto st21;
	goto st0;
st25:
	if ( ++p == pe )
		goto _test_eof25;
case 25:
	if ( 144u <= ( data[p]) && ( data[p]) <= 191u )
		goto st23;
	goto st0;
st26:
	if ( ++p == pe )
		goto _test_eof26;
case 26:
	if ( 128u <= ( data[p]) && ( data[p]) <= 191u )
		goto st23;
	goto st0;
st27:
	if ( ++p == pe )
		goto _test_eof27;
case 27:
	if ( 128u <= ( data[p]) && ( data[p]) <= 143u )
		goto st23;
	goto st0;
tr32:
	cs = 28;
#line 88 "src/kjson.rl"
	{ if (KJSON_SCAN_MODE && pe - p > 32) { cs = 28; {p++; goto _out;} } }
	goto _again;
tr44:
#line 83 "src/kjson.rl"
	{ {goto st56;} }
	goto st28;
st28:
	if ( ++p == pe )
		goto _test_eof28;
case 28:
#line 552 "src/kjson.c"
	switch( ( data[p]) ) {
		case 10u: goto st0;
		case 13u: goto st0;
		case 39u: goto tr33;
		case 92u: goto st29;
		case 224u: goto st32;
		case 237u: goto st34;
		case 240u: goto st35;
		case 244u: goto st37;
	}
	if ( ( data[p]) < 225u ) {
		if ( ( data[p]) > 193u ) {
			if ( 194u <= ( data[p]) && ( data[p]) <= 223u )
				goto st31;
		} else if ( ( data[p]) >= 128u )
			goto st0;
	} else if ( ( data[p]) > 239u ) {
		if ( ( data[p]) > 243u ) {
			if ( 245u <= ( data[p]) )
				goto st0;
		} else if ( ( data[p]) >= 241u )
			goto st36;
	} else
		goto st33;
	goto tr32;
tr33:
#line 82 "src/kjson.rl"
	{ *closed = 1; {p++; cs = 65; goto _out;} }
	goto st65;
st65:
	if ( ++p == pe )
		goto _test_eof65;
case 65:
#line 584 "src/kjson.c"
	goto st0;
st29:
	if ( ++p == pe )
		goto _test_eof29;
case 29:
	switch( ( data[p]) ) {
		case 13u: goto st30;
		case 48u: goto tr44;
		case 117u: goto st38;
		case 120u: goto st40;
		case 224u: goto st32;
		case 237u: goto st34;
		case 240u: goto st35;
		case 244u: goto st37;
	}
	if ( ( data[p]) < 194u ) {
		if ( ( data[p]) > 57u ) {
			if ( 128u <= ( data[p]) && ( data[p]) <= 193u )
				goto st0;
		} else if ( ( data[p]) >= 49u )
			goto st0;
	} else if ( ( data[p]) > 223u ) {
		if ( ( data[p]) < 241u ) {
			if ( 225u <= ( data[p]) && ( data[p]) <= 239u )
				goto st33;
		} else if ( ( data[p]) > 243u ) {
			if ( 245u <= ( data[p]) )
				goto st0;
		} else
			goto st36;
	} else
		goto st31;
	goto st28;
st30:
	if ( ++p == pe )
		goto _test_eof30;
case 30:
	switch( ( data[p]) ) {
		case 10u: goto st28;
		case 13u: goto st0;
		case 39u: goto tr33;
		case 92u: goto st29;
		case 224u: goto st32;
		case 237u: goto st34;
		case 240u: goto st35;
		case 244u: goto st37;
	}
	if ( ( data[p]) < 225u ) {
		if ( ( data[p]) > 193u ) {
			if ( 194u <= ( data[p]) && ( data[p]) <= 223u )
				goto st31;
		} else if ( ( data[p]) >= 128u )
			goto st0;
	} else if ( ( data[p]) > 239u ) {
		if ( ( data[p]) > 243u ) {
			if ( 245u <= ( data[p]) )
				goto st0;
		} else if ( ( data[p]) >= 241u )
			goto st36;
	} else
		goto st33;
	goto tr32;
st31:
	if ( ++p == pe )
		goto _test_eof31;
case 31:
	if ( 128u <= ( data[p]) && ( data[p]) <= 191u )
		goto st28;
	goto st0;
st32:
	if ( ++p == pe )
		goto _test_eof32;
case 32:
	if ( 160u <= ( data[p]) && ( data[p]) <= 191u )
		goto st31;
	goto st0;
st33:
	if ( ++p == pe )
		goto _test_eof33;
case 33:
	if ( 128u <= ( data[p]) && ( data[p]) <= 191u )
		goto st31;
	goto st0;
st34:
	if ( ++p == pe )
		goto _test_eof34;
case 34:
	if ( 128u <= ( data[p]) && ( data[p]) <= 159u )
		goto st31;
	goto st0;
st35:
	if ( ++p == pe )
		goto _test_eof35;
case 35:
	if ( 144u <= ( data[p]) && ( data[p]) <= 191u )
		goto st33;
	goto st0;
st36:
	if ( ++p == pe )
		goto _test_eof36;
case 36:
	if ( 128u <= ( data[p]) && ( data[p]) <= 191u )
		goto st33;
	goto st0;
st37:
	if ( ++p == pe )
		goto _test_eof37;
case 37:
	if ( 128u <= ( data[p]) && ( data[p]) <= 143u )
		goto st33;
	goto st0;
st38:
	if ( ++p == pe )
		goto _test_eof38;
case 38:
	if ( ( data[p]) < 65u ) {
		if ( 48u <= ( data[p]) && ( data[p]) <= 57u )
			goto st39;
	} else if ( ( data[p]) > 70u ) {
		if ( 97u <= ( data[p]) && ( data[p]) <= 102u )
			goto st39;
	} else
		goto st39;
	goto st0;
st39:
	if ( ++p == pe )
		goto _test_eof39;
case 39:
	if ( ( data[p]) < 65u ) {
		if ( 48u <= ( data[p]) && ( data[p]) <= 57u )
			goto st40;
	} else if ( ( data[p]) > 70u ) {
		if ( 97u <= ( data[p]) && ( data[p]) <= 102u )
			goto st40;
	} else
		goto st40;
	goto st0;
st40:
	if ( ++p == pe )
		goto _test_eof40;
case 40:
	if ( ( data[p]) < 65u ) {
		if ( 48u <= ( data[p]) && ( data[p]) <= 57u )
			goto st41;
	} else if ( ( data[p]) > 70u ) {
		if ( 97u <= ( data[p]) && ( data[p]) <= 102u )
			goto st41;
	} else
		goto st41;
	goto st0;
st41:
	if ( ++p == pe )
		goto _test_eof41;
case 41:
	if ( ( data[p]) < 65u ) {
		if ( 48u <= ( data[p]) && ( data[p]) <= 57u )
			goto st28;
	} else if ( ( data[p]) > 70u ) {
		if ( 97u <= ( data[p]) && ( data[p]) <= 102u )
			goto st28;
	} else
		goto st28;
	goto st0;
tr49:
	cs = 42;
#line 89 "src/kjson.rl"
	{ if (KJSON_SCAN_MODE && pe - p > 32) { cs = 42; {p++; goto _out;} } }
	goto _again;
tr61:
#line 84 "src/kjson.rl"
	{ {goto st57;} }
	goto st42;
st42:
	if ( ++p == pe )
		goto _test_eof42;
case 42:
#line 758 "src/kjson.c"
	switch( ( data[p]) ) {
		case 10u: goto st0;
		case 13u: goto st0;
		case 34u: goto tr50;
		case 92u: goto st43;
		case 224u: goto st46;
		case 237u: goto st48;
		case 240u: goto st49;
		case 244u: goto st51;
	}
	if ( ( data[p]) < 225u ) {
		if ( ( data[p]) > 193u ) {
			if ( 194u <= ( data[p]) && ( data[p]) <= 223u )
				goto st45;
		} else if ( ( data[p]) >= 128u )
			goto st0;
	} else if ( ( data[p]) > 239u ) {
		if ( ( data[p]) > 243u ) {
			if ( 245u <= ( data[p]) )
				goto st0;
		} else if ( ( data[p]) >= 241u )
			goto st50;
	} else
		goto st47;
	goto tr49;
tr50:
#line 82 "src/kjson.rl"
	{ *closed = 1; {p++; cs = 66; goto _out;} }
	goto st66;
st66:
	if ( ++p == pe )
		goto _test_eof66;
case 66:
#line 790 "src/kjson.c"
	goto st0;
st43:
	if ( ++p == pe )
		goto _test_eof43;
case 43:
	switch( ( data[p]) ) {
		case 13u: goto st44;
		case 48u: goto tr61;
		case 117u: goto st52;
		case 120u: goto st54;
		case 224u: goto st46;
		case 237u: goto st48;
		case 240u: goto st49;
		case 244u: goto st51;
	}
	if ( ( data[p]) < 194u ) {
		if ( ( data[p]) > 57u ) {
			if ( 128u <= ( data[p]) && ( data[p]) <= 193u )
				goto st0;
		} else if ( ( data[p]) >= 49u )
			goto st0;
	} else if ( ( data[p]) > 223u ) {
		if ( ( data[p]) < 241u ) {
			if ( 225u <= ( data[p]) && ( data[p]) <= 239u )
				goto st47;
		} else if ( ( data[p]) > 243u ) {
			if ( 245u <= ( data[p]) )
				goto st0;
		} else
			goto st50;
	} else
		goto st45;
	goto st42;
st44:
	if ( ++p == pe )
		goto _test_eof44;
case 44:
	switch( ( data[p]) ) {
		case 10u: goto st42;
		case 13u: goto st0;
		case 34u: goto tr50;
		case 92u: goto st43;
		case 224u: goto st46;
		case 237u: goto st48;
		case 240u: goto st49;
		case 244u: goto st51;
	}
	if ( ( data[p]) < 225u ) {
		if ( ( data[p]) > 193u ) {
			if ( 194u <= ( data[p]) && ( data[p]) <= 223u )
				goto st45;
		} else if ( ( data[p]) >= 128u )
			goto st0;
	} else if ( ( data[p]) > 239u ) {
		if ( ( data[p]) > 243u ) {
			if ( 245u <= ( data[p]) )
				goto st0;
		} else if ( ( data[p]) >= 241u )
			goto st50;
	} else
		goto st47;
	goto tr49;
st45:
	if ( ++p == pe )
		goto _test_eof45;
case 45:
	if ( 128u <= ( data[p]) && ( data[p]) <= 191u )
		goto st42;
	goto st0;
st46:
	if ( ++p == pe )
		goto _test_eof46;
case 46:
	if ( 160u <= ( data[p]) && ( data[p]) <= 191u )
		goto st45;
	goto st0;
st47:
	if ( ++p == pe )
		goto _test_eof47;
case 47:
	if ( 128u <= ( data[p]) && ( data[p]) <= 191u )
		goto st45;
	goto st0;
st48:
	if ( ++p == pe )
		goto _test_eof48;
case 48:
	if ( 128u <= ( data[p]) && ( data[p]) <= 159u )
		goto st45;
	goto st0;
st49:
	if ( ++p == pe )
		goto _test_eof49;
case 49:
	if ( 144u <= ( data[p]) && ( data[p]) <= 191u )
		goto st47;
	goto st0;
st50:
	if ( ++p == pe )
		goto _test_eof50;
case 50:
	if ( 128u <= ( data[p]) && ( data[p]) <= 191u )
		goto st47;
	goto st0;
st51:
	if ( ++p == pe )
		goto _test_eof51;
case 51:
	if ( 128u <= ( data[p]) && ( data[p]) <= 143u )
		goto st47;
	goto st0;
st52:
	if ( ++p == pe )
		goto _test_eof52;
case 52:
	if ( ( data[p]) < 65u ) {
		if ( 48u <= ( data[p]) && ( data[p]) <= 57u )
			goto st53;
	} else if ( ( data[p]) > 70u ) {
		if ( 97u <= ( data[p]) && ( data[p]) <= 102u )
			goto st53;
	} else
		goto st53;
	goto st0;
st53:
	if ( ++p == pe )
		goto _test_eof53;
case 53:
	if ( ( data[p]) < 65u ) {
		if ( 48u <= ( data[p]) && ( data[p]) <= 57u )
			goto st54;
	} else if ( ( data[p]) > 70u ) {
		if ( 97u <= ( data[p]) && ( data[p]) <= 102u )
			goto st54;
	} else
		goto st54;
	goto st0;
st54:
	if ( ++p == pe )
		goto _test_eof54;
case 54:
	if ( ( data[p]) < 65u ) {
		if ( 48u <= ( data[p]) && ( data[p]) <= 57u )
			goto st55;
	} else if ( ( data[p]) > 70u ) {
		if ( 97u <= ( data[p]) && ( data[p]) <= 102u )
			goto st55;
	} else
		goto st55;
	goto st0;
st55:
	if ( ++p == pe )
		goto _test_eof55;
case 55:
	if ( ( data[p]) < 65u ) {
		if ( 48u <= ( data[p]) && ( data[p]) <= 57u )
			goto st42;
	} else if ( ( data[p]) > 70u ) {
		if ( 97u <= ( data[p]) && ( data[p]) <= 102u )
			goto st42;
	} else
		goto st42;
	goto st0;
st56:
	if ( ++p == pe )
		goto _test_eof56;
case 56:
	if ( 48u <= ( data[p]) && ( data[p]) <= 57u )
		goto st0;
	goto tr66;
tr66:
#line 103 "src/kjson.rl"
	{ p--; {goto st28;} }
	goto st67;
st67:
	if ( ++p == pe )
		goto _test_eof67;
case 67:
#line 967 "src/kjson.c"
	goto st0;
st57:
	if ( ++p == pe )
		goto _test_eof57;
case 57:
	if ( 48u <= ( data[p]) && ( data[p]) <= 57u )
		goto st0;
	goto tr67;
tr67:
#line 104 "src/kjson.rl"
	{ p--; {goto st42;} }
	goto st68;
st68:
	if ( ++p == pe )
		goto _test_eof68;
case 68:
#line 982 "src/kjson.c"
	goto st0;
	}
	_test_eof1: cs = 1; goto _test_eof;
	_test_eof2: cs = 2; goto _test_eof;
	_test_eof58: cs = 58; goto _test_eof;
	_test_eof59: cs = 59; goto _test_eof;
	_test_eof3: cs = 3; goto _test_eof;
	_test_eof60: cs = 60; goto _test_eof;
	_test_eof4: cs = 4; goto _test_eof;
	_test_eof5: cs = 5; goto _test_eof;
	_test_eof61: cs = 61; goto _test_eof;
	_test_eof62: cs = 62; goto _test_eof;
	_test_eof6: cs = 6; goto _test_eof;
	_test_eof7: cs = 7; goto _test_eof;
	_test_eof8: cs = 8; goto _test_eof;
	_test_eof9: cs = 9; goto _test_eof;
	_test_eof63: cs = 63; goto _test_eof;
	_test_eof10: cs = 10; goto _test_eof;
	_test_eof11: cs = 11; goto _test_eof;
	_test_eof12: cs = 12; goto _test_eof;
	_test_eof13: cs = 13; goto _test_eof;
	_test_eof14: cs = 14; goto _test_eof;
	_test_eof15: cs = 15; goto _test_eof;
	_test_eof64: cs = 64; goto _test_eof;
	_test_eof16: cs = 16; goto _test_eof;
	_test_eof17: cs = 17; goto _test_eof;
	_test_eof18: cs = 18; goto _test_eof;
	_test_eof19: cs = 19; goto _test_eof;
	_test_eof20: cs = 20; goto _test_eof;
	_test_eof21: cs = 21; goto _test_eof;
	_test_eof22: cs = 22; goto _test_eof;
	_test_eof23: cs = 23; goto _test_eof;
	_test_eof24: cs = 24; goto _test_eof;
	_test_eof25: cs = 25; goto _test_eof;
	_test_eof26: cs = 26; goto _test_eof;
	_test_eof27: cs = 27; goto _test_eof;
	_test_eof28: cs = 28; goto _test_eof;
	_test_eof65: cs = 65; goto _test_eof;
	_test_eof29: cs = 29; goto _test_eof;
	_test_eof30: cs = 30; goto _test_eof;
	_test_eof31: cs = 31; goto _test_eof;
	_test_eof32: cs = 32; goto _test_eof;
	_test_eof33: cs = 33; goto _test_eof;
	_test_eof34: cs = 34; goto _test_eof;
	_test_eof35: cs = 35; goto _test_eof;
	_test_eof36: cs = 36; goto _test_eof;
	_test_eof37: cs = 37; goto _test_eof;
	_test_eof38: cs = 38; goto _test_eof;
	_test_eof39: cs = 39; goto _test_eof;
	_test_eof40: cs = 40; goto _test_eof;
	_test_eof41: cs = 41; goto _test_eof;
	_test_eof42: cs = 42; goto _test_eof;
	_test_eof66: cs = 66; goto _test_eof;
	_test_eof43: cs = 43; goto _test_eof;
	_test_eof44: cs = 44; goto _test_eof;
	_test_eof45: cs = 45; goto _test_eof;
	_test_eof46: cs = 46; goto _test_eof;
	_test_eof47: cs = 47; goto _test_eof;
	_test_eof48: cs = 48; goto _test_eof;
	_test_eof49: cs = 49; goto _test_eof;
	_test_eof50: cs = 50; goto _test_eof;
	_test_eof51: cs = 51; goto _test_eof;
	_test_eof52: cs = 52; goto _test_eof;
	_test_eof53: cs = 53; goto _test_eof;
	_test_eof54: cs = 54; goto _test_eof;
	_test_eof55: cs = 55; goto _test_eof;
	_test_eof56: cs = 56; goto _test_eof;
	_test_eof67: cs = 67; goto _test_eof;
	_test_eof57: cs = 57; goto _test_eof;
	_test_eof68: cs = 68; goto _test_eof;

	_test_eof: {}
	_out: {}
	}

#line 114 "src/kjson.rl"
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
