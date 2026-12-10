#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <setjmp.h>
#include <cmocka.h>
#include "kjson.h"
#include <string.h>

static void test_create_destroy(void **state) {
    (void) state; /* unused */
    kjson_parser_t* parser = kjson_parser_create(NULL);
    assert_non_null(parser);
    kjson_parser_destroy(parser);
}

static void test_parse_empty_object(void **state) {
    (void) state; /* unused */
    kjson_parser_t* parser = kjson_parser_create(NULL);
    kjson_event_handlers_t handlers = {0};
    const char* json = "{}";
    kjson_status_t status = kjson_parse(parser, json, 2, &handlers, NULL);
    assert_int_equal(status, KJSON_OK);
    kjson_parser_destroy(parser);
}

static void check_long_token(const char *data, size_t length, void *ctx) {
    assert_int_equal(length, 1025);
    assert_true(data[0] == 'a' && data[length - 1] == 'a');
    ++*(unsigned *)ctx;
}

static void test_unlimited_default(void **state) {
    (void)state;
    char doc[2057];
    memcpy(doc, "{\"", 2);
    memset(doc + 2, 'a', 1025);
    memcpy(doc + 1027, "\":\"", 3);
    memset(doc + 1030, 'a', 1025);
    memcpy(doc + 2055, "\"}", 2);
    kjson_config_t config = {32, 0, 1};
    kjson_event_handlers_t handlers = {.on_key = check_long_token, .on_value = check_long_token};
    for (int explicit_config = 0; explicit_config < 2; ++explicit_config) {
        kjson_parser_t *parser = kjson_parser_create(explicit_config ? &config : NULL);
        assert_non_null(parser);
        for (int run = 0; run < 2; ++run) {
            unsigned count = 0;
            assert_int_equal(kjson_parse(parser, doc, sizeof(doc), &handlers, &count), KJSON_OK);
            assert_int_equal(count, 2);
            kjson_parser_reset(parser);
        }
        kjson_parser_destroy(parser);
    }
}

static void check_span(const char *bytes, size_t length, void *ctx) {
    const char ***next = ctx;
    assert_ptr_equal(bytes, **next);
    assert_true(length > 0);
    ++*next;
}

static void test_borrowed_spans(void **state) {
    (void)state;
    const char doc[] = "{\"k\":\"a\\n\"}";
    const char number[] = "-1.5";
    const char *expected[] = {doc + 2, doc + 6, number};
    const char **next = expected;
    kjson_event_handlers_t h = {.on_key = check_span, .on_value = check_span};
    kjson_parser_t *p = kjson_parser_create(NULL);
    assert_non_null(p);
    assert_int_equal(kjson_parse(p, doc, sizeof(doc)-1, &h, &next), KJSON_OK);
    kjson_parser_reset(p);
    assert_int_equal(kjson_parse(p, number, sizeof(number)-1, &h, &next), KJSON_OK);
    assert_ptr_equal(next, expected + 3);
    kjson_parser_destroy(p);
}

int main(void) {
    const struct CMUnitTest tests[] = {
        cmocka_unit_test(test_create_destroy),
        cmocka_unit_test(test_unlimited_default),
        cmocka_unit_test(test_borrowed_spans),
        cmocka_unit_test(test_parse_empty_object),
    };
    return cmocka_run_group_tests(tests, NULL, NULL);
}
