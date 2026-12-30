#ifndef SYSTEMS_POSTING_CHANNELS_INSTAGRAM_ANSWER_INSTAGRAM_ANSWER_H
#define SYSTEMS_POSTING_CHANNELS_INSTAGRAM_ANSWER_INSTAGRAM_ANSWER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/channels/chan_whose/chan_whose.h"
#include "systems/posting/shared/posting_content/posting_content.h"
#include "systems/posting/shared/posting_media/posting_media.h"

enum {
    INSTAGRAM_PERMALINK_MAX = 512,
    INSTAGRAM_MEDIA_ID_MAX = CHANNELS_DONE_REMOTE_ID_MAX,
    INSTAGRAM_CONTAINER_ID_MAX = CHANNELS_CALL_REF_MAX,
    INSTAGRAM_CHECK_PREFIX_BYTES = 64,
    INSTAGRAM_CAROUSEL_MAX = POSTING_MEDIA_CAROUSEL_MAX,
    INSTAGRAM_QUOTA_REF_BYTES = 5,
    INSTAGRAM_PARSE_SCRATCH_BYTES = 20480,
    INSTAGRAM_PARSE_TOK_CAP = 9000,
    INSTAGRAM_PARSE_DEPTH_MAX = 16,
    INSTAGRAM_GRAPH_CODE_PERM_FIRST = 200,
    INSTAGRAM_GRAPH_CODE_PERM_LAST = 299,
    INSTAGRAM_GRAPH_CODE_RATE_4 = 4,
    INSTAGRAM_GRAPH_CODE_RATE_17 = 17,
    INSTAGRAM_GRAPH_CODE_RATE_32 = 32,
    INSTAGRAM_GRAPH_CODE_RATE_613 = 613,
    INSTAGRAM_GRAPH_CODE_RATE_9 = 9,
    INSTAGRAM_GRAPH_SUBCODE_DAY_LIMIT = 2207042,
    INSTAGRAM_GRAPH_CODE_AUTH = 190,
    INSTAGRAM_GRAPH_CODE_PERM_10 = 10,
    INSTAGRAM_GRAPH_CODE_CONTENT_100 = 100,
    INSTAGRAM_GRAPH_CODE_CONTENT_36003 = 36003,
    INSTAGRAM_GRAPH_CODE_NOT_READY = 9007,
    INSTAGRAM_GRAPH_SUBCODE_NOT_READY = 2207027,
    INSTAGRAM_GRAPH_CODE_TEMP_1 = 1,
    INSTAGRAM_GRAPH_CODE_TEMP_2 = 2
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
    INSTAGRAM_DRIVER_AGAIN = 9,
    INSTAGRAM_DRIVER_KEY_LOCKED = 12,
    INSTAGRAM_DRIVER_KEY_AWAY = 13
};

typedef enum instagram_container_state {
    INSTAGRAM_STATUS_UNKNOWN = 0,
    INSTAGRAM_STATUS_IN_PROGRESS = 1,
    INSTAGRAM_STATUS_FINISHED = 2,
    INSTAGRAM_STATUS_ERROR = 3,
    INSTAGRAM_STATUS_EXPIRED = 4,
    INSTAGRAM_STATUS_PUBLISHED = 5
} instagram_container_state;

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
    uint8_t by_name;
    uint8_t reserved[5];
    char prefix[INSTAGRAM_CHECK_PREFIX_BYTES];
} instagram_check_target;

typedef struct instagram_graph_error {
    uint32_t code;
    uint32_t subcode;
    bool has_error;
    bool valid_object;
    bool has_code;
    bool has_subcode;
    bool malformed;
    uint8_t msg_bytes;
    uint8_t reserved[2];
    char message[CHANNELS_REFUSAL_TEXT_MAX];
} instagram_graph_error;

typedef struct instagram_list_verdict {
    uint8_t verdict;
    uint8_t remote_bytes;
    uint16_t permalink_bytes;
    bool malformed;
    uint8_t reserved[3];
    char remote_id[INSTAGRAM_MEDIA_ID_MAX];
    char permalink[INSTAGRAM_PERMALINK_MAX];
} instagram_list_verdict;

typedef struct instagram_list_item {
    int64_t utc;
    uint16_t permalink_bytes;
    uint8_t id_bytes;
    uint8_t has_id;
    uint8_t has_caption;
    uint8_t has_time;
    uint8_t caption_match;
    uint8_t bad_field;
    char remote_id[INSTAGRAM_MEDIA_ID_MAX];
    char permalink[INSTAGRAM_PERMALINK_MAX];
} instagram_list_item;

typedef struct instagram_list_walk {
    const instagram_check_target *target;
    instagram_list_verdict *dest;
    instagram_list_item item;
    uint32_t depth;
    uint8_t in_data;
    uint8_t in_item;
    uint8_t seen_data;
    uint8_t has_error;
    uint8_t had_unsure;
    uint8_t found;
    uint8_t expect;
    uint8_t reserved;
    chan_whose_look look;
    uint32_t rows;
} instagram_list_walk;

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

typedef struct instagram_parse_work {
    unsigned char tok_room[INSTAGRAM_PARSE_TOK_CAP];
    instagram_list_walk list_walk;
    instagram_list_verdict list_verdict;
    instagram_parse_outcome outcome;
    posting_content_view view_room;
    chan_whose_look look;
} instagram_parse_work;

typedef struct instagram_status_verdict {
    instagram_container_state state;
    uint8_t id_bytes;
    bool has_error;
    bool malformed;
    uint8_t reserved;
    char remote_id[INSTAGRAM_MEDIA_ID_MAX];
} instagram_status_verdict;

typedef struct instagram_parse_input {
    const instagram_call_record *record;
    const instagram_check_target *target;
    const outcall_answered *event;
    instagram_parse_scratch *scratch;
    uint8_t media_count;
    uint8_t is_moved;
    uint8_t reserved[6];
    core_str_t body;
} instagram_parse_input;

_Static_assert(sizeof(instagram_call_record) == 80, "instagram_call_record is 80 bytes");
_Static_assert(sizeof(instagram_check_target) == 80, "instagram_check_target is 80 bytes");
_Static_assert(sizeof(instagram_parse_work) <= sizeof(instagram_parse_scratch), "parse work fits scratch");

__attribute__((warn_unused_result)) bool instagram_container_id_valid(core_str_t value, size_t max_bytes);
__attribute__((warn_unused_result)) bool instagram_parse_iso_utc(core_str_t text, int64_t *utc_out);
__attribute__((warn_unused_result)) bool instagram_call_is_quota(const instagram_call_record *record);
__attribute__((warn_unused_result)) bool instagram_parse_graph_error(core_str_t body, instagram_parse_work *work, instagram_graph_error *dest);
void instagram_classify_graph_error(const instagram_call_record *record, const instagram_graph_error *err,
                                    uint16_t http_status, instagram_parse_outcome *outcome);
void instagram_parse_list_body(core_str_t body, const instagram_check_target *target,
                               instagram_parse_work *work, instagram_list_verdict *dest);
__attribute__((warn_unused_result)) bool instagram_parse_status_body(core_str_t body, instagram_parse_work *work, instagram_status_verdict *dest);
__attribute__((warn_unused_result)) bool instagram_parse_id_body(core_str_t body, size_t max_bytes, instagram_parse_work *work,
                                                                 instagram_status_verdict *dest);
void instagram_parse_answer(const instagram_parse_input *input, instagram_parse_outcome *outcome);

#endif
