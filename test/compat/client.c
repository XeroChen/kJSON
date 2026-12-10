#include "kjson.h"
#include <stdio.h>
#include <stdlib.h>

static void boundary(size_t offset, void *ctx) {
    fprintf(ctx, "@%zu\n", offset);
}

static void token(const char *bytes, size_t length, void *ctx) {
    fprintf(ctx, "%zu ", length);
    fwrite(bytes, 1, length, ctx);
    fputc('\n', ctx);
}

int main(void) {
    kjson_event_handlers_t handlers = {
        .on_object_start = boundary, .on_object_end = boundary,
        .on_array_start = boundary, .on_array_end = boundary,
        .on_key = token, .on_value = token
    };
    const char first[] = "{\"x\":[\"a\\n\",2]}";
    kjson_parser_t *parser = kjson_parser_create(NULL);
    if (!parser) return EXIT_FAILURE;
    kjson_status_t result = kjson_parse(parser, first, sizeof(first)-1, &handlers, stdout);
    kjson_parser_reset(parser);
    if (result == KJSON_OK) result = kjson_parse(parser, "10", 2, &handlers, stdout);
    kjson_parser_destroy(parser);
    return result == KJSON_OK ? EXIT_SUCCESS : EXIT_FAILURE;
}
