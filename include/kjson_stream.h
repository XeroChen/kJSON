#ifndef KJSON_STREAM_H
#define KJSON_STREAM_H
#include "kjson.h"

#ifdef __cplusplus
extern "C" {
#endif

enum { KJSON_STREAM_INVALID_STATE = -1 };

/* Each operation returns a kjson_status_t value or KJSON_STREAM_INVALID_STATE.
   Begin copies the callbacks. Keep user_data alive through finish or reset.
   Feed borrows data until return; token pointers are valid during callbacks. */
int kjson_begin(kjson_parser_t *parser, const kjson_event_handlers_t *handlers, void *user_data);
int kjson_feed(kjson_parser_t *parser, const char *data, size_t length);
int kjson_finish(kjson_parser_t *parser);

#ifdef __cplusplus
}
#endif
#endif
