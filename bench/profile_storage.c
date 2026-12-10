/* Build the parser object with allocator and memcpy substitutions. See results/README.md. */
#include "kjson_stream.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef union { size_t size; long double alignment; void *pointer; } header_t;
static size_t live, peak, copied, allocations;

void *meter_malloc(size_t n) {
    if (n > SIZE_MAX - sizeof(header_t)) return NULL;
    header_t *h = malloc(sizeof(*h) + n);
    if (!h) return NULL;
    h->size = n;
    live += n;
    if (peak < live) peak = live;
    ++allocations;
    return h + 1;
}
void meter_free(void *p) {
    if (!p) return;
    header_t *h = (header_t *)p - 1;
    live -= h->size;
    free(h);
}
void *meter_realloc(void *p, size_t n) {
    if (!p) return meter_malloc(n);
    if (n > SIZE_MAX - sizeof(header_t)) return NULL;
    header_t *h = (header_t *)p - 1;
    size_t old = h->size;
    h = realloc(h, sizeof(*h) + n);
    if (!h) return NULL;
    live = live - old + n;
    if (peak < live) peak = live;
    h->size = n;
    ++allocations;
    return h + 1;
}
void *meter_copy(void *dst, const void *src, size_t n) {
    copied += n;
    return memcpy(dst, src, n);
}

static void count(const char *p, size_t n, void *ctx) {
    (void)p;
    *(size_t *)ctx += n;
}

static int measure(const char *workload, const char *doc, size_t size, size_t expected,
                   const size_t *schedule, size_t slots, const char *label, int subscribed) {
    peak = allocations = copied = 0;
    size_t bytes = 0, pos = 0, feeds = 0;
    kjson_config_t cfg = {32, 0, 0};
    kjson_event_handlers_t h = {.on_key = count, .on_value = count};
    kjson_parser_t *s = kjson_parser_create(&cfg);
    int status = kjson_begin(s, subscribed ? &h : NULL, &bytes);
    while (pos < size && status == KJSON_OK) {
        size_t n = schedule[feeds++ % slots];
        if (n > size - pos) n = size - pos;
        status = kjson_feed(s, doc + pos, n);
        pos += n;
    }
    if (status == KJSON_OK) status = kjson_finish(s);
    kjson_parser_destroy(s);
    printf("%s,%s,%zu,%zu,%zu,%zu,%zu\n", workload, label, size, feeds, allocations, peak, copied);
    return !status && bytes == expected && !live;
}

int main(void) {
    const size_t short_chunk[] = {16}, fixed[] = {64}, variable[] = {7,31,5,113,509,4093};
    const char record[] = "{\"id\":123,\"ok\":true,\"name\":\"alpha\",\"items\":[1,2,null]}";
    puts("workload,schedule,bytes,feeds,allocations,peak_parser_bytes,copied_bytes");
    if (!measure("small-record", record, sizeof record - 1, 31, short_chunk, 1, "16", 1) ||
        !measure("small-record", record, sizeof record - 1, 31, variable, 6, "variable", 1)) return 1;
    for (size_t repeats = 512; repeats <= 8192; repeats *= 4) {
        size_t size = repeats * 515 + 1;
        char *doc = malloc(size);
        if (!doc) return 1;
        doc[0] = '[';
        for (size_t i = 0; i < repeats; ++i) {
            char *p = doc + 1 + i * 515;
            p[0] = '"';
            memset(p + 1, 'a', 512);
            p[513] = '"';
            p[514] = i + 1 == repeats ? ']' : ',';
        }
        int ok = measure("strings", doc, size, repeats * 512, fixed, 1, "64", 1) &&
                 measure("strings", doc, size, repeats * 512, variable, 6, "variable", 1);
        free(doc);
        if (!ok) return 1;
    }
    char number[8192];
    memset(number, '9', sizeof number);
    return !(measure("root-number", number, sizeof number, sizeof number, fixed, 1, "64", 1) &&
             measure("unsubscribed-number", number, sizeof number, 0, fixed, 1, "64", 0));
}
