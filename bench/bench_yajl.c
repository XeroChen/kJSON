#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <yajl/yajl_parse.h>
#include <yajl/yajl_version.h>
#include "kjson_stream.h"

enum { MIB = 1024 * 1024, SAMPLE_BYTES = 8 * MIB, ROUNDS = 8 };

typedef struct {
    size_t boundaries, keys, values;
} counts_t;

static void k_boundary(size_t offset, void *ctx) {
    (void)offset;
    ((counts_t *)ctx)->boundaries++;
}

static void k_key(const char *data, size_t length, void *ctx) {
    (void)data;
    (void)length;
    ((counts_t *)ctx)->keys++;
}

static void k_value(const char *data, size_t length, void *ctx) {
    (void)data;
    (void)length;
    ((counts_t *)ctx)->values++;
}

static int y_boundary(void *ctx) {
    ((counts_t *)ctx)->boundaries++;
    return 1;
}

static int y_key(void *ctx, const unsigned char *data, size_t length) {
    k_key((const char *)data, length, ctx);
    return 1;
}

static int y_string(void *ctx, const unsigned char *data, size_t length) {
    k_value((const char *)data, length, ctx);
    return 1;
}

static int y_number(void *ctx, const char *data, size_t length) {
    k_value(data, length, ctx);
    return 1;
}

static int y_null(void *ctx) {
    ((counts_t *)ctx)->values++;
    return 1;
}

static int y_bool(void *ctx, int value) {
    (void)value;
    return y_null(ctx);
}

typedef struct {
    size_t *ends;
    size_t count;
    int whole;
} chunks_t;

static const kjson_config_t strict_config = {32, 0, 0};
static kjson_event_handlers_t k_handlers = {
    .on_object_start = k_boundary, .on_object_end = k_boundary,
    .on_array_start = k_boundary, .on_array_end = k_boundary,
    .on_key = k_key, .on_value = k_value
};
static const yajl_callbacks y_handlers = {
    .yajl_start_map = y_boundary, .yajl_end_map = y_boundary,
    .yajl_start_array = y_boundary, .yajl_end_array = y_boundary,
    .yajl_map_key = y_key, .yajl_string = y_string, .yajl_number = y_number,
    .yajl_null = y_null, .yajl_boolean = y_bool
};

static int parse_kjson(const char *doc, const chunks_t *chunks, counts_t *counts,
                       counts_t *first) {
    kjson_config_t cfg = strict_config;
    kjson_parser_t *parser = kjson_parser_create(&cfg);
    if (!parser) return 0;
    int status;
    if (chunks->whole) {
        status = kjson_parse(parser, doc, chunks->ends[0], &k_handlers, counts);
    } else {
        status = kjson_begin(parser, &k_handlers, counts);
        size_t pos = 0;
        for (size_t i = 0; i < chunks->count && status == KJSON_OK; ++i) {
            status = kjson_feed(parser, doc + pos, chunks->ends[i] - pos);
            pos = chunks->ends[i];
            if (first && i == 0) *first = *counts;
        }
        if (status == KJSON_OK) status = kjson_finish(parser);
    }
    kjson_parser_destroy(parser);
    return status == KJSON_OK;
}

static int parse_yajl(const char *doc, const chunks_t *chunks, counts_t *counts,
                      counts_t *first) {
    yajl_handle parser = yajl_alloc(&y_handlers, NULL, counts);
    if (!parser) return 0;
    yajl_status status = yajl_status_ok;
    size_t pos = 0;
    for (size_t i = 0; i < chunks->count && status == yajl_status_ok; ++i) {
        status = yajl_parse(parser, (const unsigned char *)doc + pos, chunks->ends[i] - pos);
        pos = chunks->ends[i];
        if (first && i == 0) *first = *counts;
    }
    if (status == yajl_status_ok) status = yajl_complete_parse(parser);
    yajl_free(parser);
    return status == yajl_status_ok;
}

typedef int (*parse_fn)(const char *, const chunks_t *, counts_t *, counts_t *);
static const parse_fn parsers[] = {parse_kjson, parse_yajl};

static int check_delivery(void) {
    size_t ends[] = {3, 5};
    chunks_t chunks = {ends, 2, 0};
    for (size_t i = 0; i < 2; ++i) {
        counts_t counts = {0}, first = {0};
        if (!parsers[i]("[1,2]", &chunks, &counts, &first) ||
            first.values != 1 || first.boundaries != 1 || counts.values != 2 ||
            counts.boundaries != 2) return 0;
    }
    return 1;
}

static double now(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) {
        perror("clock_gettime");
        exit(EXIT_FAILURE);
    }
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

static int compare_double(const void *left, const void *right) {
    double a = *(const double *)left, b = *(const double *)right;
    return (a > b) - (a < b);
}

static double median(double samples[ROUNDS]) {
    qsort(samples, ROUNDS, sizeof(*samples), compare_double);
    return (samples[(ROUNDS - 1) / 2] + samples[ROUNDS / 2]) / 2;
}

static const char *filter_workload, *filter_schedule;
static int matched;
static int run_pair(const char *name, const char *schedule, const char *doc,
                    size_t length, const chunks_t *chunks, counts_t expected) {
    const char *parser_names[] = {"kJSON", "YAJL"};
    double rates[2][ROUNDS];
    size_t iterations = (SAMPLE_BYTES + length - 1) / length;

    /* Round zero warms both parsers. Alternate which parser runs first. */
    for (size_t round = 0; round <= ROUNDS; round++) {
        size_t documents = round == 0 ? (iterations + 7) / 8 : iterations;
        for (size_t slot = 0; slot < 2; slot++) {
            size_t which = (round + slot) % 2;
            counts_t counts = {0};
            double start = now();
            for (size_t i = 0; i < documents; i++) {
                if (!parsers[which](doc, chunks, &counts, NULL)) {
                    fprintf(stderr, "%s failed to parse %s\n", parser_names[which], name);
                    return 0;
                }
            }
            double elapsed = now() - start;
            if (counts.boundaries != documents * expected.boundaries ||
                counts.keys != documents * expected.keys ||
                counts.values != documents * expected.values) {
                fprintf(stderr, "%s reported unexpected event counts for %s\n",
                        parser_names[which], name);
                return 0;
            }
            if (round > 0) rates[which][round - 1] = (double)length * documents / MIB / elapsed;
        }
    }
    double kjson = median(rates[0]), yajl = median(rates[1]);
    printf("%s,%s,%zu,%zu,%zu,%.17g,%.17g,%.17g\n", name, schedule, length,
           chunks->count, iterations, kjson, yajl, kjson / yajl);
    fflush(stdout);
    return 1;
}

static int benchmark(const char *name, const char *doc, size_t length, counts_t expected) {
    if (filter_workload && strcmp(filter_workload, name) && strcmp(filter_workload, "all"))
        return 1;
    static const size_t variable[] = {7, 31, 5, 113, 509, 4093};
    const char *names[] = {"16", "64", "1024", "16384", "variable", "whole"};
    size_t sizes[] = {16, 64, 1024, 16384, 0, length};
    for (size_t row = 0; row < 6; ++row) {
        if (filter_schedule && strcmp(filter_schedule, names[row])) continue;
        if (row == 5 && !filter_schedule) continue;
        if (row < 4 && ((length < 64) != (row == 0))) continue;
        chunks_t chunks = {.ends = malloc(length * sizeof(size_t)), .whole = row == 5};
        if (!chunks.ends) return 0;
        size_t pos = 0;
        while (pos < length) {
            size_t n = sizes[row] ? sizes[row] : variable[chunks.count % 6];
            pos += n < length - pos ? n : length - pos;
            chunks.ends[chunks.count++] = pos;
        }
        ++matched;
        int ok = run_pair(name, names[row], doc, length, &chunks, expected);
        free(chunks.ends);
        if (!ok) return 0;
    }
    return 1;
}

/* Wrap copies of a comma-separated group in one roughly 256 KiB array. */
static int benchmark_array(const char *name, const char *group, counts_t per_group) {
    size_t group_length = strlen(group);
    size_t copies = (MIB / 4) / (group_length + 1);
    size_t length = 1 + copies * (group_length + 1);
    char *doc = malloc(length + 1);
    if (!doc) {
        perror("malloc");
        return 0;
    }
    char *p = doc;
    *p++ = '[';
    for (size_t i = 0; i < copies; i++) {
        memcpy(p, group, group_length);
        p += group_length;
        *p++ = i + 1 == copies ? ']' : ',';
    }
    *p = '\0';
    counts_t expected = {2 + copies * per_group.boundaries,
                         copies * per_group.keys, copies * per_group.values};
    int ok = benchmark(name, doc, length, expected);
    free(doc);
    return ok;
}

/* Diagnostics use the same callbacks and workloads, outside the primary matrix. */
static int reuse_record(const char *record, size_t length, counts_t expected) {
    size_t documents = (SAMPLE_BYTES + length - 1) / length;
    double rates[ROUNDS];
    kjson_config_t cfg = strict_config;
    kjson_parser_t *s = kjson_parser_create(&cfg);
    if (!s) return 0;
    for (size_t round = 0; round <= ROUNDS; ++round) {
        counts_t counts = {0};
        double start = now();
        for (size_t i = 0; i < documents; ++i) {
            kjson_parser_reset(s);
            if (kjson_parse(s, record, length, &k_handlers, &counts) != KJSON_OK) {
                kjson_parser_destroy(s);
                return 0;
            }
        }
        double elapsed = now() - start;
        if (counts.keys != expected.keys * documents || counts.values != expected.values * documents ||
            counts.boundaries != expected.boundaries * documents) {
            kjson_parser_destroy(s);
            return 0;
        }
        if (round) rates[round - 1] = (double)length * documents / MIB / elapsed;
    }
    kjson_parser_destroy(s);
    puts("workload,schedule,docs_per_round,kjson_mib_s");
    printf("small-record,reset-whole,%zu,%.17g\n", documents, median(rates));
    return 1;
}

static int string_sweep(const char *len_arg, const char *stride_arg) {
    char *end;
    size_t length = strtoul(len_arg, &end, 10);
    if (*end || length < 1 || length > 65536) return 0;
    size_t stride = strtoul(stride_arg, &end, 10);
    if (!*stride_arg || *end || stride == 1 || stride > 65536) return 0;
    char *group = malloc(length + 3);
    if (!group) return 0;
    group[0] = '"';
    memset(group + 1, 'a', length);
    if (stride)
        for (size_t i = 0; i + 1 < length; i += stride) {
            group[i + 1] = 92;
            group[i + 2] = 'n';
        }
    group[length + 1] = '"';
    group[length + 2] = 0;
    int ok = benchmark_array("string-sweep", group, (counts_t){.values = 1});
    free(group);
    return ok;
}

int main(int argc, char **argv) {
    if (!check_delivery()) return EXIT_FAILURE;
    filter_workload = argc > 1 ? argv[1] : NULL;
    filter_schedule = argc > 2 ? argv[2] : NULL;
    static const char record[] =
        "{\"id\":123,\"ok\":true,\"name\":\"alpha\",\"items\":[1,2,null]}";
    const counts_t record_events = {.boundaries = 4, .keys = 4, .values = 6};
    char long_string[515];
    long_string[0] = '"';
    memset(long_string + 1, 'a', 512);
    strcpy(long_string + 513, "\"");

    if (argc == 2 && !strcmp(argv[1], "--reuse"))
        return reuse_record(record, sizeof(record) - 1, record_events) ? EXIT_SUCCESS : EXIT_FAILURE;
    int sweep = argc == 5 && !strcmp(argv[1], "--strings");
    if (argc > 3 && !sweep) return EXIT_FAILURE;
    int version = yajl_version();
    fprintf(stderr, "YAJL %d.%d.%d | %d rounds | fresh parsers | MiB/s\n",
            version / 10000, version / 100 % 100, version % 100, ROUNDS);
    puts("workload,schedule,bytes_per_doc,feeds,docs_per_round,kjson_mib_s,yajl_mib_s,ratio");
    if (sweep) {
        filter_workload = NULL;
        filter_schedule = argv[4];
        return string_sweep(argv[2], argv[3]) && matched ? EXIT_SUCCESS : EXIT_FAILURE;
    }
    if (!benchmark("small-record", record, sizeof(record) - 1, record_events) ||
        !benchmark_array("mixed-records", record, record_events) ||
        !benchmark_array("numbers", "-42,0,3.14159,6.02e23,987654321,1e-9", (counts_t){.values = 6}) ||
        !benchmark_array("plain-strings", long_string, (counts_t){.values = 1}) ||
        !benchmark_array("escaped-strings", "\"line\\nquote\\\"slash\\\\symbol\\u03bb\"", (counts_t){.values = 1})) {
        return EXIT_FAILURE;
    }
    return matched ? EXIT_SUCCESS : EXIT_FAILURE;
}
