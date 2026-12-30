#ifndef SYSTEMS_POSTING_SHARED_POSTING_MEDIA_POSTING_MEDIA_H
#define SYSTEMS_POSTING_SHARED_POSTING_MEDIA_POSTING_MEDIA_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum {
    POSTING_MEDIA_REMOTE_ID_MAX = 36,
    POSTING_MEDIA_BUSY_WAIT_S = 5,
    POSTING_MEDIA_CHANNELS_MAX = 16,
    POSTING_MEDIA_HTTP_STATUS_MAX = 599,
    POSTING_MEDIA_CALL_REF_MAX = 31,
    POSTING_MEDIA_DONE_FLAG_EXCHANGED = 1,
    POSTING_MEDIA_DONE_FLAG_NOT_SENT = 2,
    POSTING_MEDIA_DONE_FLAG_CAPTURED = 4,
    POSTING_MEDIA_STEP_CONTAINER = 1,
    POSTING_MEDIA_OP_EDIT = 2,
    POSTING_MEDIA_OP_DELETE = 3,
    POSTING_MEDIA_OP_CHECK = 4,
    POSTING_MEDIA_OP_TOKEN_REFRESH = 5,
    POSTING_MEDIA_RESULT_LIVE = 1,
    POSTING_MEDIA_RESULT_RETRY = 2,
    POSTING_MEDIA_RESULT_RATE_LIMITED = 3,
    POSTING_MEDIA_RESULT_QUEUE_BUSY = 4,
    POSTING_MEDIA_RESULT_CONTENT_REFUSED = 5,
    POSTING_MEDIA_RESULT_AUTH_REFUSED = 6,
    POSTING_MEDIA_RESULT_UNKNOWN = 7,
    POSTING_MEDIA_RESULT_CONTAINER_READY = 8,
    POSTING_MEDIA_RESULT_REFRESHED = 9,
    POSTING_MEDIA_CHECK_PRESENT = 1,
    POSTING_MEDIA_CHECK_UNSURE = 3,
    POSTING_MEDIA_CHECK_MAX = 4,
    POSTING_MEDIA_UNKNOWN_RESTART = 1,
    POSTING_MEDIA_UNKNOWN_LOST = 2,
    POSTING_MEDIA_UNKNOWN_TIMEOUT = 3,
    POSTING_MEDIA_UNKNOWN_BAD_ANSWER = 4,
    POSTING_MEDIA_CAROUSEL_MIN = 2,
    POSTING_MEDIA_CAROUSEL_MAX = 4,
    POSTING_MEDIA_CONTAINER_ID_MAX = 31,
    POSTING_MEDIA_QUOTA_WINDOW_S = 86400,
    POSTING_MEDIA_QUOTA_READ_S = 3600,
    POSTING_MEDIA_WAIT_MAX_S = 3600,
    POSTING_MEDIA_LIMITED_WAIT_MIN_S = 360,
    POSTING_MEDIA_RETRY_WAIT_S = 60,
    POSTING_MEDIA_WINDOW_CAP = 128,
    POSTING_MEDIA_OUTCOME_OK = 0,
    POSTING_MEDIA_OUTCOME_REFUSED = 1,
    POSTING_MEDIA_OUTCOME_UNREACHABLE = 2,
    POSTING_MEDIA_OUTCOME_TIMEOUT = 3,
    POSTING_MEDIA_OUTCOME_BAD_ANSWER = 4,
    POSTING_MEDIA_OUTCOME_TOO_LARGE = 5,
    POSTING_MEDIA_OUTCOME_UNAUTHORIZED = 6,
    POSTING_MEDIA_OUTCOME_LIMITED = 7,
    POSTING_MEDIA_OUTCOME_NOT_CONFIGURED = 8,
    POSTING_MEDIA_OUTCOME_UNKNOWN = 9,
    POSTING_MEDIA_OUTCOME_LOST = 10,
    POSTING_MEDIA_OUTCOME_KEY_LOCKED = 11,
    POSTING_MEDIA_OUTCOME_KEY_AWAY = 12
};

typedef struct posting_media_window {
    const int64_t *live_utc;
    uint8_t head;
    uint8_t count;
    uint8_t reserved[6];
} posting_media_window;

typedef struct posting_media_quota_verdict {
    uint32_t used;
    uint32_t total;
    bool valid;
    bool has_error;
    bool malformed;
    uint8_t reserved;
} posting_media_quota_verdict;

typedef struct posting_media_quota_reading {
    uint32_t used;
    uint32_t total;
} posting_media_quota_reading;

typedef struct posting_media_carousel_item {
    char container_id[POSTING_MEDIA_CONTAINER_ID_MAX + 1];
    uint8_t id_len;
    uint8_t slot;
    uint8_t total;
    uint8_t reserved;
} posting_media_carousel_item;

typedef struct posting_media_carousel_state {
    uint8_t total;
    uint8_t done;
    uint8_t id_lens[POSTING_MEDIA_CAROUSEL_MAX];
    uint8_t reserved[2];
    char ids[POSTING_MEDIA_CAROUSEL_MAX][POSTING_MEDIA_CONTAINER_ID_MAX + 1];
} posting_media_carousel_state;

typedef struct posting_media_quota_state {
    int64_t read_utc;
    uint32_t used;
    uint32_t total;
    uint32_t call;
    uint8_t set;
    uint8_t live_head;
    uint8_t live_count;
    uint8_t reserved;
    int64_t live_utc[POSTING_MEDIA_WINDOW_CAP];
} posting_media_quota_state;

typedef enum posting_media_quota_action {
    POSTING_MEDIA_QUOTA_OK = 0,
    POSTING_MEDIA_QUOTA_RATE_LIMIT = 1,
    POSTING_MEDIA_QUOTA_AUTH = 2,
    POSTING_MEDIA_QUOTA_RETRY = 3
} posting_media_quota_action;

typedef struct posting_media_quota_decision {
    uint32_t wait_s;
    uint8_t action;
    uint8_t alert;
    uint8_t retryable;
    uint8_t reserved;
} posting_media_quota_decision;

typedef struct posting_media_done_input {
    uint32_t retry_after_s;
    uint32_t expires_in_s;
    uint16_t operation;
    uint16_t http_status;
    uint8_t step;
    uint8_t attempts;
    uint8_t outcome;
    uint8_t flags;
    uint8_t check_verdict;
    uint8_t remote_id_bytes;
    uint8_t two_step;
    uint8_t retry_count;
    char remote_id[POSTING_MEDIA_REMOTE_ID_MAX];
    uint8_t reserved[4];
} posting_media_done_input;

typedef struct posting_media_done_output {
    uint8_t result;
    uint8_t reason;
    uint8_t retryable;
    uint8_t verdict;
    uint8_t remote_bytes;
    uint8_t media_count;
    uint8_t reserved[2];
    uint16_t http_status;
    uint16_t pad;
    uint32_t wait_s;
    char remote_id[POSTING_MEDIA_REMOTE_ID_MAX];
} posting_media_done_output;

_Static_assert(sizeof(posting_media_done_input) == 60, "a done input is 60 bytes");
_Static_assert(sizeof(posting_media_done_output) == 52, "a done output is 52 bytes");
_Static_assert(sizeof(posting_media_carousel_item) == 36, "a carousel item is 36 bytes");
_Static_assert(sizeof(posting_media_carousel_state) == 136, "carousel state is 136 bytes");
_Static_assert(sizeof(posting_media_quota_state) == 1048, "quota state is 1048 bytes");

typedef struct posting_media_carousel_ready {
    const unsigned char *tail;
    size_t tail_len;
    uint16_t container_id_bytes;
    uint8_t channel;
    uint8_t slot;
    uint8_t total;
    uint8_t reserved;
} posting_media_carousel_ready;

_Static_assert(sizeof(posting_media_carousel_ready) == 24, "a carousel ready is 24 bytes");
__attribute__((warn_unused_result)) bool posting_media_carousel_add(posting_media_carousel_state *state, const posting_media_carousel_item *item);
__attribute__((warn_unused_result)) bool posting_media_carousel_ready_add(posting_media_carousel_state *state,
                                                                          const posting_media_carousel_ready *ready);
__attribute__((warn_unused_result)) bool posting_media_item_digit(unsigned char digit, uint8_t *index_out);
__attribute__((warn_unused_result)) uint8_t posting_media_to_u8(size_t value);
__attribute__((warn_unused_result)) uint16_t posting_media_to_u16(size_t value);
__attribute__((warn_unused_result)) uint32_t posting_media_to_u32(size_t value);
__attribute__((warn_unused_result)) bool posting_media_parse_u32(core_str_t text, uint32_t *val_dest);
void posting_media_done_classify(const posting_media_done_input *input, posting_media_done_output *output);
__attribute__((warn_unused_result)) bool posting_media_container_id(const char *text, uint8_t len);
__attribute__((warn_unused_result)) bool posting_media_id_zero(const uint8_t *value, size_t len);
__attribute__((warn_unused_result)) uint32_t posting_media_quota_wait(uint32_t used, uint32_t total, int64_t now_utc,
                                                                      const posting_media_window *window);
void posting_media_quota_decide(uint8_t outcome, uint32_t retry_after_s, posting_media_quota_decision *dest);
__attribute__((warn_unused_result)) bool posting_media_parse_quota(core_str_t body, unsigned char *tok_room, size_t tok_cap,
                                                                   posting_media_quota_verdict *dest);
__attribute__((warn_unused_result)) bool posting_media_parse_iso_utc(core_str_t text, int64_t *utc_dest);
__attribute__((warn_unused_result)) bool posting_media_quota_needs_read(const posting_media_quota_state *quota, int64_t now_utc);
__attribute__((warn_unused_result)) uint32_t posting_media_quota_hold(const posting_media_quota_state *quota, int64_t now_utc);
__attribute__((warn_unused_result)) uint32_t posting_media_quota_set_reading(posting_media_quota_state *quota, int64_t now_utc,
                                                                             const posting_media_quota_reading *reading);
void posting_media_quota_clear(posting_media_quota_state *quota);
void posting_media_quota_record_live(posting_media_quota_state *quota, int64_t now_utc, bool count_used);
__attribute__((warn_unused_result)) uint32_t posting_media_backoff_s(uint32_t base_s, uint32_t cap_s, uint8_t count);
__attribute__((warn_unused_result)) uint32_t posting_media_left_after(uint32_t left_s, uint8_t fresh, uint64_t step_s);
__attribute__((warn_unused_result)) uint32_t posting_media_clamp_wait(uint32_t wait_s);
__attribute__((warn_unused_result)) int64_t posting_media_time_utc(int64_t time_us);

#endif
