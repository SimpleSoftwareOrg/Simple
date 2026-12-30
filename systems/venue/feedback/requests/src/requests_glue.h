#ifndef SYSTEMS_VENUE_FEEDBACK_REQUESTS_SRC_REQUESTS_GLUE_H
#define SYSTEMS_VENUE_FEEDBACK_REQUESTS_SRC_REQUESTS_GLUE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/venue/feedback/requests/requests.h"

enum { REQUESTS_NO_PROBLEM = 0, REQUESTS_MICROSECONDS = 1000000, REQUESTS_STATUS_LAST = FEEDBACK_STATUS_WITHDRAWN };

typedef struct requests_ask {
    const call_request *call;
    const requests_book *book;
    core_str_t first;
    core_str_t second;
    int64_t seconds;
    uint32_t duplicate_of;
    uint8_t command;
    uint8_t split;
} requests_ask;

typedef struct requests_problem {
    uint8_t reason;
    uint8_t field;
} requests_problem;

__attribute__((warn_unused_result)) const requests_book *requests_read_book(const ev_view *view);

__attribute__((warn_unused_result)) unsigned char *requests_emit_opened(ev_out *out, const feedback_opened *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *requests_emit_edited(ev_out *out, const feedback_edited *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *requests_emit_status_set(ev_out *out, const feedback_status_set *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *requests_emit_commented(ev_out *out, const feedback_commented *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool requests_emit_rejected(ev_out *out, const feedback_rejected *event);
__attribute__((warn_unused_result)) unsigned char *requests_emit_answered(ev_out *out, const feedback_answered *event, uint32_t tail_bytes);

void requests_on_open(const ev_view *view, const ev_head *head, const feedback_open *event, ev_out *out);
void requests_on_edit(const ev_view *view, const ev_head *head, const feedback_edit *event, ev_out *out);
void requests_on_set_status(const ev_view *view, const ev_head *head, const feedback_set_status *event, ev_out *out);
void requests_on_comment(const ev_view *view, const ev_head *head, const feedback_comment *event, ev_out *out);

void requests_book_on_opened(requests_book *book, const ev_head *head, const feedback_opened *event, ev_bytes tail);
void requests_book_on_edited(requests_book *book, const ev_head *head, const feedback_edited *event, ev_bytes tail);
void requests_book_on_status_set(requests_book *book, const ev_head *head, const feedback_status_set *event, ev_bytes tail);
void requests_book_on_commented(requests_book *book, const ev_head *head, const feedback_commented *event, ev_bytes tail);
void requests_book_on_rejected(requests_book *book, const ev_head *head, const feedback_rejected *event);

__attribute__((warn_unused_result)) int64_t requests_seconds(int64_t time_us);
__attribute__((warn_unused_result)) uint32_t requests_known(const requests_book *book);
__attribute__((warn_unused_result)) requests_entry *requests_entry_at(requests_book *book, uint32_t request);
__attribute__((warn_unused_result)) bool requests_zero(const void *bytes, size_t count);
__attribute__((warn_unused_result)) bool requests_tail_is(ev_bytes tail, uint32_t first_bytes, uint32_t second_bytes);
void requests_count_unapplied(requests_book *book);
__attribute__((warn_unused_result)) bool requests_call_holds(const call_request *call);
__attribute__((warn_unused_result)) bool requests_split(const ev_view *view, uint32_t first_bytes, uint32_t second_bytes, requests_ask *ask);
__attribute__((warn_unused_result)) uint8_t requests_status_of(const requests_entry *entry);
__attribute__((warn_unused_result)) bool requests_body_fits(const requests_book *book, uint32_t freed, uint32_t added);
__attribute__((warn_unused_result)) bool requests_comment_fits(const requests_book *book, uint32_t added);

void requests_body_store(requests_book *book, requests_entry *entry, const unsigned char *bytes, uint32_t count);
void requests_body_append(requests_book *book, requests_entry *entry, const unsigned char *bytes, uint32_t count);

__attribute__((warn_unused_result)) requests_problem requests_problem_of(uint8_t reason, uint8_t field);
__attribute__((warn_unused_result)) requests_problem requests_text_problem(core_str_t text, uint8_t field);
__attribute__((warn_unused_result)) bool requests_refuse(ev_out *out, const requests_ask *ask, uint32_t subject, const requests_problem *problem);
__attribute__((warn_unused_result)) bool requests_answer(ev_out *out, const requests_ask *ask, const feedback_answered *shape);
__attribute__((warn_unused_result)) bool requests_changed(ev_out *out, const requests_ask *ask, uint32_t request);
void requests_put_tail(unsigned char *tail, const requests_ask *ask);
void requests_start(requests_ask *ask, const ev_view *view, const ev_head *head, const call_request *call);

#endif
