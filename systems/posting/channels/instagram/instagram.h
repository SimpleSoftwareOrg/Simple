#ifndef SYSTEMS_POSTING_CHANNELS_INSTAGRAM_INSTAGRAM_H
#define SYSTEMS_POSTING_CHANNELS_INSTAGRAM_INSTAGRAM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/shared/posting_content/posting_content.h"
#include "systems/posting/shared/posting_media/posting_media.h"

enum {
    INSTAGRAM_SERVICE = CHANNELS_SERVICE_PHOTO_NET,
    INSTAGRAM_CAPTION_MAX_CHARS = 2200,
    INSTAGRAM_HASHTAG_MAX = 30,
    INSTAGRAM_MENTION_MAX = 20,
    INSTAGRAM_LIST_LIMIT = 10,
    INSTAGRAM_CHECK_PREFIX_BYTES = 64,
    INSTAGRAM_IMAGE_URL_MAX = 2048,
    INSTAGRAM_CAPTION_BYTES_MAX = 8800,
    INSTAGRAM_PERMALINK_MAX = 512,
    INSTAGRAM_MEDIA_ID_MAX = CHANNELS_DONE_REMOTE_ID_MAX,
    INSTAGRAM_CONTAINER_ID_MAX = CHANNELS_CALL_REF_MAX,
    INSTAGRAM_CALLS_MAX = 4,
    INSTAGRAM_CAROUSEL_MAX = POSTING_MEDIA_CAROUSEL_MAX,
    INSTAGRAM_CAROUSEL_SLOTS = 4,
    INSTAGRAM_QUOTA_REF_BYTES = 5,
    INSTAGRAM_REQUEST_SCRATCH_BYTES = 45056,
    INSTAGRAM_PARSE_SCRATCH_BYTES = 20480
};

enum {
    INSTAGRAM_HTTP_OK_MIN = 200,
    INSTAGRAM_HTTP_OK_MAX = 299,
    INSTAGRAM_HTTP_UNAUTHORIZED = 401,
    INSTAGRAM_HTTP_FORBIDDEN = 403,
    INSTAGRAM_HTTP_TOO_MANY = 429,
    INSTAGRAM_HTTP_SERVER_MIN = 500,
    INSTAGRAM_HTTP_SERVER_MAX = 599
};

enum {
    INSTAGRAM_DRIVER_ANSWERED = 0,
    INSTAGRAM_DRIVER_UNREACHABLE = 1,
    INSTAGRAM_DRIVER_TLS = 2,
    INSTAGRAM_DRIVER_TIMEOUT = 3,
    INSTAGRAM_DRIVER_TOO_LARGE = 4,
    INSTAGRAM_DRIVER_BAD_ANSWER = 5,
    INSTAGRAM_DRIVER_NO_SECRET = 6,
    INSTAGRAM_DRIVER_BUSY = 7,
    INSTAGRAM_DRIVER_NO_ROOM = 8,
    INSTAGRAM_DRIVER_AGAIN = 9
};

typedef enum instagram_refuse_reason {
    INSTAGRAM_REFUSE_NONE = 0,
    INSTAGRAM_REFUSE_BAD_SERVICE = 1,
    INSTAGRAM_REFUSE_UNSUPPORTED_OP = 2,
    INSTAGRAM_REFUSE_NO_IMAGE = 3,
    INSTAGRAM_REFUSE_BAD_IMAGE_URL = 4,
    INSTAGRAM_REFUSE_BAD_UTF8 = 5,
    INSTAGRAM_REFUSE_CAPTION_TOO_LONG = 6,
    INSTAGRAM_REFUSE_TOO_MANY_HASHTAGS = 7,
    INSTAGRAM_REFUSE_TOO_MANY_MENTIONS = 8,
    INSTAGRAM_REFUSE_BAD_CONTAINER_ID = 9,
    INSTAGRAM_REFUSE_BODY_TOO_LONG = 10,
    INSTAGRAM_REFUSE_BAD_CONTENT = 11,
    INSTAGRAM_REFUSE_BAD_CHECK_PREFIX = 12,
    INSTAGRAM_REFUSE_BAD_CAROUSEL = 13,
    INSTAGRAM_REFUSE_TOO_MANY_IMAGES = 14,
    INSTAGRAM_REFUSE_STORY_NO_IMAGE = 15, INSTAGRAM_REFUSE_STORY_MANY_IMAGES = 16
} instagram_refuse_reason;

typedef enum instagram_container_state {
    INSTAGRAM_STATUS_UNKNOWN = 0,
    INSTAGRAM_STATUS_IN_PROGRESS = 1,
    INSTAGRAM_STATUS_FINISHED = 2,
    INSTAGRAM_STATUS_ERROR = 3,
    INSTAGRAM_STATUS_EXPIRED = 4,
    INSTAGRAM_STATUS_PUBLISHED = 5
} instagram_container_state;

typedef struct instagram_limits {
    uint32_t caption_max_chars;
    uint32_t hashtag_max;
    uint32_t mention_max;
} instagram_limits;

typedef struct instagram_caption_stats {
    uint32_t codepoints;
    uint32_t hashtags;
    uint32_t mentions;
    bool valid_utf8;
    uint8_t reserved[3];
} instagram_caption_stats;

typedef struct instagram_call_record {
    uint64_t go_seq;
    int64_t start_utc;
    uint8_t pub_id[CHANNELS_ID_BYTES];
    uint32_t call;
    uint32_t retry_after_s;
    uint16_t operation;
    uint8_t step;
    uint8_t answered;
    uint8_t channel;
    uint8_t ref_bytes;
    char ref[INSTAGRAM_CONTAINER_ID_MAX];
    uint8_t reserved[3];
} instagram_call_record;

typedef struct instagram_check_target {
    int64_t start_utc;
    uint8_t prefix_bytes;
    uint8_t has_target;
    uint8_t reserved[6];
    char prefix[INSTAGRAM_CHECK_PREFIX_BYTES];
} instagram_check_target;

typedef struct instagram_carousel_slot {
    uint8_t pub_id[CHANNELS_ID_BYTES];
    uint8_t total;
    uint8_t used;
    uint8_t id_lens[INSTAGRAM_CAROUSEL_MAX];
    uint8_t reserved[2];
    char ids[INSTAGRAM_CAROUSEL_MAX][INSTAGRAM_CONTAINER_ID_MAX + 1];
} instagram_carousel_slot;

typedef struct instagram_carousel_table {
    instagram_carousel_slot slots[INSTAGRAM_CAROUSEL_SLOTS];
    uint8_t next_slot;
    uint8_t reserved[7];
} instagram_carousel_table;

typedef struct instagram_calls {
    instagram_call_record rows[INSTAGRAM_CALLS_MAX];
    instagram_check_target target;
    uint8_t next_slot;
    uint8_t reserved[7];
    instagram_carousel_table carousel;
} instagram_calls;

typedef struct instagram_state {
    instagram_calls calls;
} instagram_state;

typedef struct instagram_request_scratch {
    _Alignas(16) unsigned char bytes[INSTAGRAM_REQUEST_SCRATCH_BYTES];
} instagram_request_scratch;

typedef struct instagram_parse_scratch {
    _Alignas(16) unsigned char bytes[INSTAGRAM_PARSE_SCRATCH_BYTES];
} instagram_parse_scratch;

typedef struct instagram_parse_outcome {
    outcall_result result;
    instagram_container_state container_state;
    uint32_t error_subcode;
    uint16_t permalink_bytes;
    uint8_t refusal_bytes;
    uint8_t reserved[5];
    char permalink[INSTAGRAM_PERMALINK_MAX];
    char refusal_text[CHANNELS_REFUSAL_TEXT_MAX];
} instagram_parse_outcome;

_Static_assert(sizeof(instagram_call_record) == 80, "instagram_call_record is 80 bytes");
_Static_assert(sizeof(instagram_check_target) == 80, "instagram_check_target is 80 bytes");
_Static_assert(sizeof(instagram_carousel_slot) == 152, "instagram_carousel_slot is 152 bytes");
_Static_assert(sizeof(instagram_carousel_table) == 616, "instagram_carousel_table is 616 bytes");
_Static_assert(sizeof(instagram_calls) == 1024, "instagram_calls is 1024 bytes");
_Static_assert(sizeof(instagram_state) == 1024, "instagram_state is 1024 bytes");

core_str_t instagram_api_host(void);
core_str_t instagram_api_version(void);
core_str_t instagram_secret_access_token(void);
core_str_t instagram_identity_user_id(void);

instagram_limits instagram_limits_from_desc(const editorial_channel_desc *desc);
instagram_caption_stats instagram_measure_caption(core_str_t caption);
instagram_refuse_reason instagram_check_caption(core_str_t caption, const instagram_limits *limits);
bool instagram_container_id_valid(core_str_t value, size_t max_bytes);
bool instagram_form_encode_pair(core_buf_t *out, core_str_t key, core_str_t value, bool first);
bool instagram_parse_iso_utc(core_str_t text, int64_t *utc_out);

typedef struct instagram_request_dest {
    instagram_request_scratch *scratch;
    outcall_request *fixed;
    unsigned char *tail;
    size_t tail_cap;
    uint32_t tail_bytes;
    uint8_t reserved[4];
    const instagram_carousel_table *carousel;
} instagram_request_dest;

typedef struct instagram_parse_input {
    const instagram_call_record *record;
    const instagram_check_target *target;
    const outcall_answered *event;
    instagram_parse_scratch *scratch;
    uint8_t media_count;
    uint8_t reserved[7];
    core_str_t body;
} instagram_parse_input;

uint32_t instagram_refuse_code(instagram_refuse_reason reason);
instagram_refuse_reason instagram_build_request(const posting_content_view *content, const ev_head *head,
                                                const outcall_go *event, instagram_request_dest *dest);

void instagram_parse_answer(const instagram_parse_input *input, instagram_parse_outcome *outcome);

extern const ev_module instagram_module;
extern const ev_module instagram_2_module;

#endif
