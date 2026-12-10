#include <stdio.h>
#include "kjson.h"

#define TYPE(t) printf(#t " %zu %zu\n", sizeof(t), _Alignof(t))
#define FIELD(t, f) printf(#t "." #f " %zu\n", offsetof(t, f))
int main(void) {
    TYPE(kjson_parser_t *);
    TYPE(kjson_config_t);
    FIELD(kjson_config_t, max_depth);
    FIELD(kjson_config_t, max_string_length);
    FIELD(kjson_config_t, allow_json5);
    TYPE(kjson_event_handlers_t);
    FIELD(kjson_event_handlers_t, on_object_start);
    FIELD(kjson_event_handlers_t, on_object_end);
    FIELD(kjson_event_handlers_t, on_array_start);
    FIELD(kjson_event_handlers_t, on_array_end);
    FIELD(kjson_event_handlers_t, on_key);
    FIELD(kjson_event_handlers_t, on_value);
    FIELD(kjson_event_handlers_t, on_error);
    TYPE(kjson_status_t);
    printf("statuses %d %d %d %d %d %d\n", KJSON_OK, KJSON_ERROR_INVALID_JSON,
           KJSON_ERROR_MEMORY, KJSON_ERROR_MAX_DEPTH_EXCEEDED,
           KJSON_ERROR_MAX_STRING_LENGTH_EXCEEDED, KJSON_ERROR_USER_ABORT);
    return 0;
}
