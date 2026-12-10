#include "kjson_stream.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef KJSON_TEST_PTHREAD
#include <pthread.h>
#endif

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); exit(1); } } while (0)

struct trace {
    char log[16384];
    size_t len;
    int errors;
};

static void record(struct trace *t, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(t->log + t->len, sizeof(t->log) - t->len, fmt, ap);
    va_end(ap);
    CHECK(n >= 0 && (size_t)n < sizeof(t->log) - t->len);
    t->len += (size_t)n;
}

static void obj(size_t n, void *ctx) { record(ctx, "{%zu ", n); }
static void endobj(size_t n, void *ctx) { record(ctx, "}%zu ", n); }
static void arr(size_t n, void *ctx) { record(ctx, "[%zu ", n); }
static void endarr(size_t n, void *ctx) { record(ctx, "]%zu ", n); }
static void key(const char *p, size_t n, void *ctx) { record(ctx, "K%zu:%.*s ", n, (int)n, p); }
static void value(const char *p, size_t n, void *ctx) { record(ctx, "V%zu:%.*s ", n, (int)n, p); }
static void error(const char *p, size_t n, void *ctx) {
    struct trace *t = ctx;
    ++t->errors;
    record(t, "!%.*s", (int)n, p);
}
static kjson_event_handlers_t handlers = {obj, endobj, arr, endarr, key, value, error};

static void check_doc(const char *doc, kjson_config_t cfg, int status, const char *expected) {
    size_t len = strlen(doc);
    kjson_parser_t *s = kjson_parser_create(&cfg);
    CHECK(s);
    struct trace one = {0};
    int result = kjson_parse(s, doc, len, &handlers, &one);
    if (result != status || (expected && strcmp(one.log, expected))) {
        fprintf(stderr, "one-shot %s: status %d, trace %s\n", doc, result, one.log);
        exit(1);
    }
    CHECK(one.errors == (status != KJSON_OK));
    /* Move each slice to the same independently reusable, unaligned buffer. */
    char *storage = malloc(len + 2);
    CHECK(storage);
    char *buf = storage + 1;
    for (size_t split = 0; split <= len + 1; ++split) {
        struct trace streamed = {0};
        kjson_parser_reset(s);
        CHECK(kjson_begin(s, &handlers, &streamed) == KJSON_OK);
        CHECK(kjson_feed(s, NULL, 0) == KJSON_OK);
        size_t pos = 0;
        result = KJSON_OK;
        do {
            size_t n = len - pos;
            if (split > len && n > 1) n = 1;
            else if (split && pos == 0 && split < n) n = split;
            memcpy(buf, doc + pos, n);
            result = kjson_feed(s, buf, n);
            memset(buf, '!', n);
            pos += n;
        } while (pos < len && result == KJSON_OK);
        CHECK(kjson_finish(s) == status);
        CHECK(kjson_finish(s) == status);
        if (strcmp(one.log, streamed.log)) {
            fprintf(stderr, "split %zu on %s: %s vs %s\n", split, doc, one.log, streamed.log);
            exit(1);
        }
        CHECK(streamed.errors == one.errors);
    }
    free(storage);
    kjson_parser_destroy(s);
}

static void grammar_tests(void) {
    kjson_config_t strict = {32, 0, 0}, relaxed = {32, 0, 1};
    check_doc("{\"k\":[1,1]}", strict, 0, "{0 K1:k [5 V1:1 V1:1 ]9 }10 ");
    check_doc("[/*empty*/]", relaxed, 0, "[0 ]10 ");
    check_doc("[1,/*end*/]", relaxed, 0, "[0 V1:1 ]10 ");
    check_doc("{π:'x',seq:[0xFF,.5,+Infinity,NaN,Inf,/*end*/],}//done", relaxed, 0,
              "{0 K2:π V1:x K3:seq [12 V4:0xFF V2:.5 V9:+Infinity V3:NaN V3:Inf ]46 }48 ");
    check_doc("{clé:'é\\x21',a:[-2.5e+4,/*c*/],}", relaxed, 0, NULL);
    check_doc("{\\u0061\\u0030:1}", relaxed, 0, "{0 K12:\\u0061\\u0030 V1:1 }15 ");
    check_doc("[\"\\u0061\",-0.50e+2,true,false,null]", strict, 0, NULL);
    check_doc(" \"🦉é中\" ", strict, 0, "V9:🦉é中 ");
    check_doc("{π\xc2\xa0:\xef\xbb\xbf.3\xe2\x80\xa8}", relaxed, 0, NULL);
    check_doc("'a\\\r\nb\\0'", relaxed, 0, NULL);
    check_doc("'x\\\xe2\x80\xa9y'", relaxed, 0, NULL);
    check_doc("[Inf]", relaxed, 0, "[0 V3:Inf ]4 ");
    check_doc("123", strict, 0, "V3:123 ");
    const char *bad[] = {"", "[01]", "[1e+]", "[1,]", "/*c*/0", "\"\\q\"", "{} []",
                         "\"\xed\xa0\x80\"", "\"\xf4\x90\x80\x80\"", "\"\xe2\x82\"",
                         "[falsee]", "\"a\nb\"", "{key:2}", "[+2]", "0."};
    for (size_t i = 0; i < sizeof(bad)/sizeof(*bad); ++i)
        check_doc(bad[i], strict, KJSON_ERROR_INVALID_JSON, NULL);
    check_doc("{\"x\":[0,]}", strict, 1, "{0 K1:x [5 V1:0 !Unexpected closing delimiter at byte 8");
    check_doc("{\"a\":", strict, 1, "{0 K1:a !Unexpected end of document at byte 5");
    check_doc("/*a", relaxed, 1, NULL);
    check_doc("'abc", relaxed, 1, NULL);
    check_doc("'\\01'", relaxed, 1, NULL);
    check_doc("{\\u0030:1}", relaxed, 1, NULL);
    check_doc("{☃:1}", relaxed, 1, NULL);
}

static void limit_tests(void) {
    kjson_config_t cfg = {1, 2, 1};
    check_doc("{ab:'é'}", cfg, 0, NULL);
    check_doc("{abc:1}", cfg, KJSON_ERROR_MAX_STRING_LENGTH_EXCEEDED,
              "{0 !String length limit exceeded at byte 3");
    check_doc("\"\\u0041\"", cfg, KJSON_ERROR_MAX_STRING_LENGTH_EXCEEDED,
              "!String length limit exceeded at byte 3");
    check_doc("{\"abc\":1}", cfg, KJSON_ERROR_MAX_STRING_LENGTH_EXCEEDED,
              "{0 !String length limit exceeded at byte 4");
    check_doc("[{}]", cfg, KJSON_ERROR_MAX_DEPTH_EXCEEDED, "[0 !Nesting depth exceeded at byte 1");
    check_doc("{abπ:1}", cfg, KJSON_ERROR_MAX_STRING_LENGTH_EXCEEDED,
              "{0 !String length limit exceeded at byte 3");
    check_doc("{ab\xe2\x80\xa8:1}", cfg, 0, NULL);
    kjson_parser_t *key_parser = kjson_parser_create(&cfg);
    CHECK(key_parser && !kjson_begin(key_parser, NULL, NULL));
    CHECK(kjson_feed(key_parser, "{ab\xcf", 4) == KJSON_ERROR_MAX_STRING_LENGTH_EXCEEDED);
    kjson_parser_destroy(key_parser);
    cfg.max_depth = 0;
    check_doc("12345", cfg, 0, "V5:12345 ");
    check_doc("[]", cfg, KJSON_ERROR_MAX_DEPTH_EXCEEDED, "!Nesting depth exceeded at byte 0");
    kjson_parser_t *parser = kjson_parser_create(&cfg);
    CHECK(parser && !kjson_begin(parser, NULL, NULL));
    CHECK(kjson_feed(parser, "\"abc", 4) == KJSON_ERROR_MAX_STRING_LENGTH_EXCEEDED);
    kjson_parser_destroy(parser);
}

static void scanner_tests(void) {
    char doc[132];
    const size_t lengths[] = {7, 8, 9, 15, 16, 17, 31, 32, 33, 64, 127};
    for (size_t k = 0; k < sizeof(lengths) / sizeof(*lengths); ++k) {
        size_t n = lengths[k];
        for (int json5 = 0; json5 <= 1; ++json5) {
            char quote = json5 ? 39 : 34;
            doc[0] = doc[n + 1] = quote;
            doc[n + 2] = 0;
            memset(doc + 1, 'x', n);
            kjson_config_t cfg = {1, n, json5};
            check_doc(doc, cfg, KJSON_OK, NULL);
            doc[n / 2] = 92;
            doc[n / 2 + 1] = 'n';
            check_doc(doc, cfg, KJSON_OK, NULL);
            cfg.max_string_length = n - 1;
            check_doc(doc, cfg, KJSON_ERROR_MAX_STRING_LENGTH_EXCEEDED, NULL);
        }
    }
}

static void lifecycle_tests(void) {
    kjson_parser_t *s = kjson_parser_create(NULL);
    CHECK(s && kjson_feed(s, "", 0) == KJSON_STREAM_INVALID_STATE);
    CHECK(kjson_finish(s) == KJSON_STREAM_INVALID_STATE);
    struct trace abandoned = {0}, next = {0};
    CHECK(!kjson_begin(s, &handlers, &abandoned));
    CHECK(kjson_begin(s, NULL, NULL) == KJSON_STREAM_INVALID_STATE);
    CHECK(!kjson_feed(s, "[\"unfinished", 12));
    kjson_parser_reset(s);
    CHECK(!kjson_begin(s, &handlers, &next));
    CHECK(!kjson_feed(s, "[42", 3));
    CHECK(!strcmp(next.log, "[0 "));
    CHECK(!kjson_feed(s, "]", 1));
    CHECK(!strcmp(next.log, "[0 V2:42 ]3 "));
    CHECK(!strcmp(abandoned.log, "[0 "));
    CHECK(!kjson_finish(s) && !kjson_finish(s));
    CHECK(kjson_feed(s, "", 0) == KJSON_STREAM_INVALID_STATE);
    kjson_parser_reset(s);
    CHECK(!kjson_begin(s, &handlers, &next));
    CHECK(kjson_feed(s, "}", 1) == KJSON_ERROR_INVALID_JSON);
    CHECK(kjson_feed(s, "0", 1) == KJSON_ERROR_INVALID_JSON);
    CHECK(kjson_finish(s) == KJSON_ERROR_INVALID_JSON && next.errors == 1);
    kjson_parser_destroy(s);
}

struct spans { const char *borrowed; int count; };

static void check_spans(const char *p, size_t n, void *ctx) {
    struct spans *spans = ctx;
    if (spans->count == 0) CHECK(n == 4 && !memcmp(p, "abcd", n));
    else CHECK(n == 2 && p == spans->borrowed && !memcmp(p, "ef", n));
    ++spans->count;
}

static void ownership_test(void) {
    char buf[16] = "[\"ab";
    struct spans spans = {buf + 5, 0};
    kjson_event_handlers_t h = {.on_value = check_spans};
    kjson_parser_t *s = kjson_parser_create(NULL);
    CHECK(s && !kjson_begin(s, &h, &spans));
    CHECK(!kjson_feed(s, buf, 4));
    strcpy(buf, "cd\",\"ef\"]");
    CHECK(!kjson_feed(s, buf, strlen(buf)) && !kjson_finish(s) && spans.count == 2);
    kjson_parser_destroy(s);
}

#ifdef KJSON_TEST_PTHREAD
static void *worker(void *arg) {
    check_doc(arg, (kjson_config_t){32, 0, 1}, KJSON_OK, NULL);
    return NULL;
}
#endif

int main(void) {
    grammar_tests();
    limit_tests();
    scanner_tests();
    lifecycle_tests();
    ownership_test();
#ifdef KJSON_TEST_PTHREAD
    pthread_t thread;
    CHECK(!pthread_create(&thread, NULL, worker, "{key:'é'}"));
    worker("[1,null,3]");
    CHECK(!pthread_join(thread, NULL));
#endif
    return 0;
}
