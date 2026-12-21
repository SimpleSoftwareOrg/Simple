#ifndef SYSTEMS_INBOX_SOURCES_REVIEWS_IN_SRC_REVIEWS_IN_INTERNAL_H
#define SYSTEMS_INBOX_SOURCES_REVIEWS_IN_SRC_REVIEWS_IN_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/cred/cred.h"
#include "lib/fmt/jpull/jpull.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/inbox/sources/reviews_in/reviews_in.h"

enum {
    REVIEWS_IN_JSON_DEPTH = 16,
    REVIEWS_IN_PATH_BYTES = 2048,
    REVIEWS_IN_AUTH_BYTES = 256,
    REVIEWS_IN_BODY_BYTES = 512,
    REVIEWS_IN_CAPTURE_BYTES = 256,
    REVIEWS_IN_TAIL_BYTES = 4096,
    REVIEWS_IN_PREIMAGE_BYTES = 384,
    REVIEWS_IN_DEFAULT_PERIOD_S = SOURCES_REVIEWS_PERIOD_DEFAULT_S,
    REVIEWS_IN_DEFAULT_COLD_DAYS = SOURCES_REVIEWS_COLD_DEFAULT_DAYS,
    REVIEWS_IN_TOKEN_LIFE_MAX_S = 86400,
    REVIEWS_IN_ERROR_TEXT_MAX = 64,
    REVIEWS_IN_REVIEW_ID_MAX = 256,
    REVIEWS_IN_NAME_MAX_BYTES = 360,
    REVIEWS_IN_SEGMENT_MAX_BYTES = 128,
    REVIEWS_IN_TARGET_PREFIX_MAX = 96
};

enum {
    REVIEWS_IN_ITEM_OK = 0,
    REVIEWS_IN_ITEM_NO_TEXT = 1,
    REVIEWS_IN_ITEM_OLD = 2,
    REVIEWS_IN_ITEM_BAD = 3
};

typedef struct reviews_in_stamp {
    int64_t utc;
    uint32_t nanos;
    uint32_t reserved;
} reviews_in_stamp;

typedef struct reviews_in_reader {
    jpull_t pull;
    jpull_tok_t tok;
    char text[REVIEWS_IN_TEXT_SCRATCH];
} reviews_in_reader;

typedef struct reviews_in_item {
    uint8_t ext_id_hash[SOURCES_HASH_BYTES];
    uint8_t thread_key_hash[SOURCES_HASH_BYTES];
    uint8_t sender_hash[SOURCES_HASH_BYTES];
    uint8_t text_hash[SOURCES_HASH_BYTES];
    uint8_t recipient_hash[SOURCES_HASH_BYTES];
    char review_id[REVIEWS_IN_REVIEW_ID_MAX];
    char name_id[REVIEWS_IN_SEGMENT_MAX_BYTES];
    reviews_in_stamp created;
    reviews_in_stamp updated;
    uint32_t text_offset;
    uint32_t text_raw_bytes;
    uint32_t text_bytes;
    uint16_t review_id_len;
    uint16_t name_id_len;
    uint16_t recipient_bytes;
    uint8_t stars;
    uint8_t has_reply;
    uint8_t has_review_id;
    uint8_t has_name;
    uint8_t has_name_id;
    uint8_t has_recipient;
    uint8_t has_created;
    uint8_t has_updated;
    uint8_t has_stars;
    uint8_t has_comment;
} reviews_in_item;

typedef struct reviews_in_parse_sum {
    reviews_in_stamp newest;
    uint32_t error_code;
    uint32_t total_count;
    uint16_t token_bytes;
    uint16_t average_milli;
    uint16_t reviews;
    uint16_t accepted;
    uint16_t dropped;
    uint16_t no_text;
    uint8_t has_newest;
    uint8_t has_rating;
    uint8_t has_total;
    uint8_t has_next_token;
    uint8_t hit_cutoff;
    uint8_t has_reviews;
    uint8_t has_error;
    uint8_t reserved;
} reviews_in_parse_sum;

typedef struct reviews_in_request_work {
    core_buf_t path;
    core_buf_t auth;
    core_buf_t body;
    core_buf_t capture;
    cred_writer writer;
    char path_room[REVIEWS_IN_PATH_BYTES];
    char auth_room[REVIEWS_IN_AUTH_BYTES];
    char body_room[REVIEWS_IN_BODY_BYTES];
    char capture_room[REVIEWS_IN_CAPTURE_BYTES];
    unsigned char tail_room[REVIEWS_IN_TAIL_BYTES];
} reviews_in_request_work;

typedef struct reviews_in_parse_work {
    reviews_in_reader reader;
    reviews_in_item item;
    reviews_in_parse_sum sum;
    reviews_in_stamp cutoff;
    sources_message_ready ready[SOURCES_REVIEWS_PAGE_SIZE];
    sources_text_span span[SOURCES_REVIEWS_PAGE_SIZE];
    sources_review_seen seen[SOURCES_REVIEWS_PAGE_SIZE];
    sources_recipient_blob recipient[SOURCES_REVIEWS_PAGE_SIZE];
    uint8_t has_recipient[SOURCES_REVIEWS_PAGE_SIZE];
    char token_enc[SOURCES_REVIEWS_TOKEN_BYTES_MAX];
    char key_room[32];
    jpull_tok_t key_tok;
    uint8_t blob_hash[SOURCES_HASH_BYTES];
    char target_account[SOURCES_REVIEWS_TARGET_MAX_BYTES];
    char target_location[SOURCES_REVIEWS_TARGET_MAX_BYTES];
    uint8_t target_account_bytes;
    uint8_t target_location_bytes;
    uint8_t has_target;
    int64_t now_utc;
    uint64_t go_seq;
    uint32_t call;
    uint32_t event_retry_s;
    uint32_t captured;
    uint16_t status;
    uint8_t page_index;
    uint8_t in_blob;
    uint8_t exchanged;
    uint8_t outcome;
    uint8_t has_base_mark;
    uint8_t refreshed;
} reviews_in_parse_work;

_Static_assert(sizeof(reviews_in_request_work) <= REVIEWS_IN_SCRATCH_BYTES, "request work fits scratch");
_Static_assert(sizeof(reviews_in_parse_work) <= REVIEWS_IN_SCRATCH_BYTES, "parse work fits scratch");

bool reviews_in_all_zero(const uint8_t *bytes, size_t count);
uint32_t reviews_in_effective_period(const reviews_in_poll *poll);
uint16_t reviews_in_effective_cold_days(const reviews_in_poll *poll);
uint32_t reviews_in_next_call(uint32_t current_call);
uint32_t reviews_in_clamp_retry(uint32_t retry_s, uint32_t fallback_s);
uint16_t reviews_in_sat_add(uint16_t left, uint16_t right);
int32_t reviews_in_stamp_cmp(const reviews_in_stamp *left, const reviews_in_stamp *right);

bool reviews_in_ext_hash(core_str_t review_id, const reviews_in_stamp *updated,
                         uint8_t out_hash[SOURCES_HASH_BYTES]);
bool reviews_in_text_hash(core_str_t text, uint8_t out_hash[SOURCES_HASH_BYTES]);

bool reviews_in_parse_rfc3339(core_str_t text, reviews_in_stamp *out_stamp);
bool reviews_in_parse_rating(core_str_t text, uint16_t *out_milli);

bool reviews_in_reader_open(reviews_in_reader *reader, core_str_t body);
jpull_kind_t reviews_in_next_tok(reviews_in_reader *reader);
bool reviews_in_skip_value(reviews_in_reader *reader, jpull_kind_t first);
bool reviews_in_read_u64(const reviews_in_reader *reader, jpull_kind_t kind, uint64_t most, uint64_t *out_value);
bool reviews_in_read_str(const reviews_in_reader *reader, jpull_kind_t kind, core_str_t *out_text);
bool reviews_in_save_key(const reviews_in_reader *reader, char room[32], jpull_tok_t *out_key);
bool reviews_in_key_is(const jpull_tok_t *tok, const char *name);
uint32_t reviews_in_raw_str_len(core_str_t body, uint64_t start_offset);

uint8_t reviews_in_parse_item(reviews_in_parse_work *work, core_str_t body, reviews_in_item *item);
bool reviews_in_parse_reviews_array(reviews_in_parse_work *work, core_str_t body);
bool reviews_in_parse_error_obj(reviews_in_parse_work *work);
bool reviews_in_parse_root_scalar(reviews_in_parse_work *work, const jpull_tok_t *key, jpull_kind_t kind);
bool reviews_in_parse_handle_root_key(reviews_in_parse_work *work, const jpull_tok_t *key, core_str_t body);
bool reviews_in_parse_envelope(reviews_in_parse_work *work, core_str_t body);
void reviews_in_poll_on_target(void *state, const ev_head *head, const sources_reviews_target *event);
uint16_t reviews_in_effective_status(const reviews_in_parse_work *work);
void reviews_in_finish_refresh(const reviews_in_poll *poll, const reviews_in_parse_work *work, ev_out *out);
void reviews_in_finish_driver_error(const reviews_in_poll *poll, const reviews_in_parse_work *work, ev_out *out);
void reviews_in_finish_list(const reviews_in_poll *poll, const reviews_in_parse_work *work, ev_out *out);

void reviews_in_on_clock_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void reviews_in_on_outcall_go(const ev_view *view, const ev_head *head, const outcall_go *event, ev_out *out);
void reviews_in_on_outcall_answered(const ev_view *view, const ev_head *head,
                                    const outcall_answered *event, ev_out *out);
void reviews_in_on_outcall_done(const ev_view *view, const ev_head *head, const outcall_done *event, ev_out *out);

void reviews_in_poll_on_settings(void *state, const ev_head *head, const sources_reviews_settings *event);
void reviews_in_poll_on_enabled_set(void *state, const ev_head *head, const sources_source_enabled_set *event);
void reviews_in_poll_on_stopped(void *state, const ev_head *head, const sources_reviews_stopped *event);
void reviews_in_poll_on_summary(void *state, const ev_head *head, const sources_reviews_summary *event);
void reviews_in_poll_on_page(void *state, const ev_head *head, const sources_reviews_page *event, ev_bytes tail);
void reviews_in_poll_on_mark(void *state, const ev_head *head, const sources_reviews_mark *event);
void reviews_in_poll_on_clock_tick(void *state, const ev_head *head, const clock_tick *event);
void reviews_in_poll_on_clock_wake(void *state, const ev_head *head, const clock_wake *event);
void reviews_in_poll_on_outcall_want(void *state, const ev_head *head, const outcall_want *event);
void reviews_in_poll_on_outcall_go(void *state, const ev_head *head, const outcall_go *event);
void reviews_in_poll_on_outcall_result(void *state, const ev_head *head, const outcall_result *event);
void reviews_in_poll_on_outcall_done(void *state, const ev_head *head, const outcall_done *event);

const reviews_in_poll *reviews_in_read_poll(const ev_view *view);
bool reviews_in_emit_poll_started(ev_out *out, const sources_poll_started *event);
bool reviews_in_emit_poll_ended(ev_out *out, const sources_poll_ended *event);
bool reviews_in_emit_stopped(ev_out *out, const sources_reviews_stopped *event);
bool reviews_in_emit_summary(ev_out *out, const sources_reviews_summary *event);
unsigned char *reviews_in_emit_page(ev_out *out, const sources_reviews_page *event, uint32_t tail_bytes);
bool reviews_in_emit_mark(ev_out *out, const sources_reviews_mark *event);
bool reviews_in_emit_review_seen(ev_out *out, const sources_review_seen *event);
bool reviews_in_emit_recipient_blob_long(ev_out *out, const sources_recipient_blob *event);
bool reviews_in_emit_text_span(ev_out *out, const sources_text_span *event);
bool reviews_in_emit_message_ready(ev_out *out, const sources_message_ready *event);
bool reviews_in_emit_want(ev_out *out, const outcall_want *event);
bool reviews_in_emit_result(ev_out *out, const outcall_result *event);
unsigned char *reviews_in_emit_request(ev_out *out, const outcall_request *event, uint32_t tail_bytes);
bool reviews_in_emit_wake(ev_out *out, const clock_wake *event);

#endif
