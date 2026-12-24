#ifndef ML_JSON_STREAM_H
#define ML_JSON_STREAM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Bounded, allocation-free JSON SAX parser. The parser retains only lexical
 * state and at most ML_JSON_STREAM_STRING_MAX bytes of the current string. */
#ifndef ML_JSON_STREAM_DEPTH_MAX
#define ML_JSON_STREAM_DEPTH_MAX 32u
#endif
#ifndef ML_JSON_STREAM_STRING_MAX
#define ML_JSON_STREAM_STRING_MAX 4096u
#endif
#ifndef ML_JSON_STREAM_KEY_MAX
#define ML_JSON_STREAM_KEY_MAX 128u
#endif
#ifndef ML_JSON_STREAM_MESSAGE_MAX
#define ML_JSON_STREAM_MESSAGE_MAX (256u * 1024u)
#endif

typedef enum {
    ML_JSON_EV_OBJECT_BEGIN, ML_JSON_EV_OBJECT_END,
    ML_JSON_EV_ARRAY_BEGIN, ML_JSON_EV_ARRAY_END,
    ML_JSON_EV_STRING, ML_JSON_EV_NUMBER,
    ML_JSON_EV_TRUE, ML_JSON_EV_FALSE, ML_JSON_EV_NULL
} ml_json_event_type_t;

typedef struct {
    ml_json_event_type_t type;
    unsigned depth;
    const char *key;       /* object member key, NULL for array values */
    const char *text;      /* decoded string/key or exact number text */
    size_t text_len;
    bool is_key;
    bool truncated;        /* true if oversized string/key was truncated */
} ml_json_event_t;

typedef bool (*ml_json_event_fn)(void *ctx, const ml_json_event_t *event);

typedef enum {
    ML_JSON_STREAM_OK = 0,
    ML_JSON_STREAM_INVALID = -1,
    ML_JSON_STREAM_LIMIT = -2,
    ML_JSON_STREAM_CANCELLED = -3,
    ML_JSON_STREAM_INCOMPLETE = -4
} ml_json_stream_result_t;

typedef struct ml_json_stream ml_json_stream_t;

ml_json_stream_t *ml_json_stream_create(ml_json_event_fn fn, void *ctx);
void ml_json_stream_reset(ml_json_stream_t *p);
void ml_json_stream_destroy(ml_json_stream_t *p);
/* When enabled, oversized strings/keys are safely skipped/truncated instead of
 * returning ML_JSON_STREAM_LIMIT, keeping parsing synchronized on huge maps. */
void ml_json_stream_set_truncate_long(ml_json_stream_t *p, bool enable);
ml_json_stream_result_t ml_json_stream_feed(ml_json_stream_t *p,
                                             const void *bytes, size_t len,
                                             bool final);
size_t ml_json_stream_bytes_seen(const ml_json_stream_t *p);
size_t ml_json_stream_workspace_bytes(void);

#endif
