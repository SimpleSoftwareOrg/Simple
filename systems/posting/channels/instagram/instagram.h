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
#include "systems/posting/channels/instagram_answer/instagram_answer.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/shared/posting_content/posting_content.h"
#include "systems/posting/shared/posting_media/posting_media.h"

enum {
    INSTAGRAM_SERVICE = CHANNELS_SERVICE_PHOTO_NET,
    INSTAGRAM_CAPTION_MAX_CHARS = 2200,
    INSTAGRAM_HASHTAG_MAX = 30,
    INSTAGRAM_MENTION_MAX = 20,
    INSTAGRAM_LIST_LIMIT = 10,
    INSTAGRAM_IMAGE_URL_MAX = 2048,
    INSTAGRAM_CAPTION_BYTES_MAX = 8800,
    INSTAGRAM_CALLS_MAX = 4,
    INSTAGRAM_CAROUSEL_SLOTS = 4,
    INSTAGRAM_REQUEST_SCRATCH_BYTES = 45056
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
    INSTAGRAM_REFUSE_STORY_NO_IMAGE = 15, INSTAGRAM_REFUSE_STORY_MANY_IMAGES = 16,
    INSTAGRAM_REFUSE_BAD_USER_ID = 17
} instagram_refuse_reason;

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

_Static_assert(sizeof(instagram_carousel_slot) == 152, "instagram_carousel_slot is 152 bytes");
_Static_assert(sizeof(instagram_carousel_table) == 616, "instagram_carousel_table is 616 bytes");
_Static_assert(sizeof(instagram_calls) == 1024, "instagram_calls is 1024 bytes");
_Static_assert(sizeof(instagram_state) == 1024, "instagram_state is 1024 bytes");

__attribute__((warn_unused_result)) core_str_t instagram_api_host(void);
__attribute__((warn_unused_result)) core_str_t instagram_api_version(void);
__attribute__((warn_unused_result)) core_str_t instagram_secret_access_token(void);
__attribute__((warn_unused_result)) core_str_t instagram_identity_user_id(void);

__attribute__((warn_unused_result)) instagram_limits instagram_limits_from_desc(const editorial_channel_desc *desc);
__attribute__((warn_unused_result)) instagram_caption_stats instagram_measure_caption(core_str_t caption);
__attribute__((warn_unused_result)) instagram_refuse_reason instagram_check_caption(core_str_t caption, const instagram_limits *limits);
__attribute__((warn_unused_result)) bool instagram_form_encode_pair(core_buf_t *out, core_str_t key, core_str_t value, bool first);

typedef struct instagram_request_dest {
    instagram_request_scratch *scratch;
    outcall_request *fixed;
    unsigned char *tail;
    size_t tail_cap;
    uint32_t tail_bytes;
    uint8_t reserved[4];
    const instagram_carousel_table *carousel;
} instagram_request_dest;

__attribute__((warn_unused_result)) uint32_t instagram_refuse_code(instagram_refuse_reason reason);
__attribute__((warn_unused_result)) instagram_refuse_reason instagram_build_request(const posting_content_view *content, const ev_head *head,
                                                                                    const outcall_go *event, instagram_request_dest *dest);

extern const ev_module instagram_module;
extern const ev_module instagram_2_module;

#endif
