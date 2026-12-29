#ifndef SYSTEMS_INBOX_SOURCES_REVIEWS_IN_SRC_REVIEWS_IN_INTERNAL_H
#define SYSTEMS_INBOX_SOURCES_REVIEWS_IN_SRC_REVIEWS_IN_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/cred/cred.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/inbox/sources/reviews_answer/reviews_answer.h"
#include "systems/inbox/sources/reviews_in/reviews_in.h"
#include "systems/inbox/sources/reviews_shared/reviews_shared_token.h"

enum {
    REVIEWS_IN_PATH_BYTES = 2048,
    REVIEWS_IN_AUTH_BYTES = 256,
    REVIEWS_IN_DEFAULT_PERIOD_S = SOURCES_REVIEWS_PERIOD_DEFAULT_S,
    REVIEWS_IN_DEFAULT_COLD_DAYS = SOURCES_REVIEWS_COLD_DEFAULT_DAYS
};

typedef struct reviews_in_request_work {
    core_buf_t path;
    core_buf_t auth;
    cred_writer writer;
    reviews_shared_token token;
    char path_room[REVIEWS_IN_PATH_BYTES];
    char auth_room[REVIEWS_IN_AUTH_BYTES];
} reviews_in_request_work;

typedef struct reviews_in_parse_work {
    reviews_answer_work answer;
    sources_message_ready ready[SOURCES_REVIEWS_PAGE_SIZE];
    sources_text_span span[SOURCES_REVIEWS_PAGE_SIZE];
    sources_review_seen seen[SOURCES_REVIEWS_PAGE_SIZE];
    sources_recipient_blob recipient[SOURCES_REVIEWS_PAGE_SIZE];
    uint8_t has_recipient[SOURCES_REVIEWS_PAGE_SIZE];
    uint8_t blob_hash[SOURCES_HASH_BYTES];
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

__attribute__((warn_unused_result)) bool reviews_in_all_zero(const uint8_t *bytes, size_t count);
__attribute__((warn_unused_result)) uint32_t reviews_in_effective_period(const reviews_in_poll *poll);
__attribute__((warn_unused_result)) uint16_t reviews_in_effective_cold_days(const reviews_in_poll *poll);
__attribute__((warn_unused_result)) uint32_t reviews_in_next_call(uint32_t current_call);
__attribute__((warn_unused_result)) uint32_t reviews_in_clamp_retry(uint32_t retry_s, uint32_t fallback_s);

void reviews_in_poll_on_target(void *state, const ev_head *head, const sources_reviews_target *event);
__attribute__((warn_unused_result)) uint16_t reviews_in_effective_status(const reviews_in_parse_work *work);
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

__attribute__((warn_unused_result)) const reviews_in_poll *reviews_in_read_poll(const ev_view *view);
__attribute__((warn_unused_result)) bool reviews_in_emit_poll_started(ev_out *out, const sources_poll_started *event);
__attribute__((warn_unused_result)) bool reviews_in_emit_poll_ended(ev_out *out, const sources_poll_ended *event);
__attribute__((warn_unused_result)) bool reviews_in_emit_stopped(ev_out *out, const sources_reviews_stopped *event);
__attribute__((warn_unused_result)) bool reviews_in_emit_summary(ev_out *out, const sources_reviews_summary *event);
__attribute__((warn_unused_result)) unsigned char *reviews_in_emit_page(ev_out *out, const sources_reviews_page *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool reviews_in_emit_mark(ev_out *out, const sources_reviews_mark *event);
__attribute__((warn_unused_result)) bool reviews_in_emit_review_seen(ev_out *out, const sources_review_seen *event);
__attribute__((warn_unused_result)) bool reviews_in_emit_recipient_blob_long(ev_out *out, const sources_recipient_blob *event);
__attribute__((warn_unused_result)) bool reviews_in_emit_text_span(ev_out *out, const sources_text_span *event);
__attribute__((warn_unused_result)) bool reviews_in_emit_message_ready(ev_out *out, const sources_message_ready *event);
__attribute__((warn_unused_result)) bool reviews_in_emit_want(ev_out *out, const outcall_want *event);
__attribute__((warn_unused_result)) bool reviews_in_emit_result(ev_out *out, const outcall_result *event);
__attribute__((warn_unused_result)) unsigned char *reviews_in_emit_request(ev_out *out, const outcall_request *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool reviews_in_emit_wake(ev_out *out, const clock_wake *event);

#endif
