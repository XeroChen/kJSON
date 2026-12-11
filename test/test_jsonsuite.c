#include "kjson_stream.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Hash the ordered callback trace so it can be compared across feed boundaries.
   Tags distinguish event types, and lengths delimit raw spans, including NULs. */
static void record(void *ctx, char tag, size_t n, const char *span) {
    uint64_t hash = *(uint64_t *)ctx;
    const uint64_t prime = UINT64_C(1099511628211);
    hash = (hash ^ (unsigned char)tag) * prime;
    for (size_t i = 0, length = n; i < sizeof(n); ++i, length >>= 8)
        hash = (hash ^ (length & 255)) * prime;
    if (span) {
        for (size_t i = 0; i < n; ++i)
            hash = (hash ^ (unsigned char)span[i]) * prime;
    }
    *(uint64_t *)ctx = hash;
}

static void object(size_t n, void *ctx) { record(ctx, '{', n, NULL); }
static void end_object(size_t n, void *ctx) { record(ctx, '}', n, NULL); }
static void array(size_t n, void *ctx) { record(ctx, '[', n, NULL); }
static void end_array(size_t n, void *ctx) { record(ctx, ']', n, NULL); }
static void key(const char *s, size_t n, void *ctx) { record(ctx, 'K', n, s); }
static void value(const char *s, size_t n, void *ctx) { record(ctx, 'V', n, s); }
static void error(const char *s, size_t n, void *ctx) { record(ctx, '!', n, s); }

static kjson_event_handlers_t handlers = {
    .on_object_start = object, .on_object_end = end_object,
    .on_array_start = array, .on_array_end = end_array,
    .on_key = key, .on_value = value, .on_error = error
};

static int stream(kjson_parser_t *parser, const char *doc, size_t len,
                  int bytewise, uint64_t *trace) {
    static const size_t chunks[] = {7, 31, 5, 113, 509, 4093};
    char buffer[4093];
    int status = kjson_begin(parser, &handlers, trace);
    for (size_t pos = 0, part = 0; status == KJSON_OK && pos < len; ++part) {
        size_t n = bytewise ? 1 : chunks[part % (sizeof(chunks) / sizeof(chunks[0]))];
        if (n > len - pos) n = len - pos;
        memcpy(buffer, doc + pos, n);
        status = kjson_feed(parser, buffer, n);
        memset(buffer, 0, n); /* The caller may reuse each buffer immediately. */
        pos += n;
    }
    return status == KJSON_OK ? kjson_finish(parser) : status;
}

static int check_mode(kjson_config_t *config, const char *expected,
                      const char *doc, size_t len) {
    kjson_parser_t *parser = kjson_parser_create(config);
    if (!parser) return 0;
    const char *mode = config ? "strict JSON" : "default JSON5";
    const uint64_t seed = UINT64_C(14695981039346656037);
    uint64_t reference = seed;
    int status = kjson_parse(parser, doc, len, &handlers, &reference);
    int ok = status == KJSON_OK || status == KJSON_ERROR_INVALID_JSON ||
             status == KJSON_ERROR_MAX_DEPTH_EXCEEDED;
    if (!strcmp(expected, "accept") && status != KJSON_OK) ok = 0;
    if (config && !strcmp(expected, "reject") && status == KJSON_OK) ok = 0;
    if (!ok) fprintf(stderr, "%s: unexpected one-shot status %d\n", mode, status);

    for (int bytewise = 0; ok && bytewise <= 1; ++bytewise) {
        kjson_parser_reset(parser);
        uint64_t trace = seed;
        int result = stream(parser, doc, len, bytewise, &trace);
        if (result != status || trace != reference) {
            fprintf(stderr, "%s, %s chunks: status %d (one-shot %d), callback trace %s\n",
                    mode, bytewise ? "one-byte" : "variable", result, status,
                    trace == reference ? "matched" : "differed");
            ok = 0;
        }
    }
    kjson_parser_destroy(parser);
    return ok;
}

int main(int argc, char **argv) {
    if (argc != 3) return EXIT_FAILURE;
    FILE *input = fopen(argv[2], "rb");
    if (!input) { perror(argv[2]); return EXIT_FAILURE; }
    long size = fseek(input, 0, SEEK_END) == 0 ? ftell(input) : -1;
    if (size < 0 || fseek(input, 0, SEEK_SET) != 0) {
        perror(argv[2]);
        fclose(input);
        return EXIT_FAILURE;
    }
    size_t length = (size_t)size;
    char *doc = malloc(length ? length : 1);
    int ok = doc && fread(doc, 1, length, input) == length;
    fclose(input);
    if (ok) {
        kjson_config_t strict = {.max_depth = 32, .allow_json5 = 0};
        ok = check_mode(&strict, argv[1], doc, length) && check_mode(NULL, argv[1], doc, length);
    }
    if (!ok) fprintf(stderr, "Failed fixture: %s\n", argv[2]);
    free(doc);
    return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}
