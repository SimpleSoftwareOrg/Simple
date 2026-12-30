#include <string.h>

#include "lib/mod/notice/keep/src/keep_glue.h"
#include "lib/mod/notice/keep/src/notice_keep_inner.h"

static uint32_t cause_place(const notice_keep_heard *heard, uint16_t kind, const uint8_t *subject) {
    for (uint32_t place = 0; place < NOTICE_BOOK_ROWS; place++) {
        const notice_keep_cause *cause = &heard->causes[place];
        if (cause->kind == kind && memcmp(cause->subject, subject, sizeof cause->subject) == 0) return place;
    }
    return NOTICE_BOOK_NONE;
}

static uint32_t place_to_give(const notice_keep_heard *heard) {
    uint32_t found = NOTICE_BOOK_NONE;
    for (uint32_t place = 0; place < NOTICE_BOOK_ROWS; place++) {
        const notice_keep_cause *cause = &heard->causes[place];
        if (cause->kind == 0) return place;
        if (cause->open != 0) continue;
        if (found == NOTICE_BOOK_NONE || cause->seq < heard->causes[found].seq) found = place;
    }
    return found;
}

static notice_keep_cause *cause_for(notice_keep_heard *heard, uint16_t kind, const uint8_t *subject) {
    uint32_t place = cause_place(heard, kind, subject);
    notice_keep_cause *cause;
    if (place != NOTICE_BOOK_NONE) return &heard->causes[place];
    place = place_to_give(heard);
    if (place == NOTICE_BOOK_NONE) return NULL;
    cause = &heard->causes[place];
    memset(cause, 0, sizeof *cause);
    cause->kind = kind;
    memcpy(cause->subject, subject, sizeof cause->subject);
    return cause;
}

static uint64_t *source_of(uint64_t *sources, uint8_t system) {
    return &sources[(system - 1u) % NOTICE_SYSTEM_MOST];
}

static uint64_t heard_from(const uint64_t *sources, uint8_t system) {
    return sources[(system - 1u) % NOTICE_SYSTEM_MOST];
}

static void mark_taken(notice_keep_cause *cause, uint8_t system, bool taken) {
    uint32_t bit = 1u << ((system - 1u) % NOTICE_SYSTEM_MOST);
    cause->not_taken = (taken ? cause->not_taken & ~bit : cause->not_taken | bit) & UINT16_MAX;
}

static bool was_taken(const notice_keep_cause *cause, uint8_t system) {
    return (cause->not_taken >> ((system - 1u) % NOTICE_SYSTEM_MOST) & 1u) == 0;
}

uint8_t notice_keep_judge_raise(const notice_keep_heard *heard, const notice_raise *raise) {
    uint32_t place = cause_place(heard, raise->kind, raise->subject);
    const notice_keep_cause *cause = &heard->causes[place % NOTICE_BOOK_ROWS];
    uint64_t raised;
    if (place == NOTICE_BOOK_NONE) return NOTICE_KEEP_HEARD_NEW;
    raised = heard_from(cause->raised, raise->source_system);
    if (raise->source < raised || raise->source < heard_from(cause->ended, raise->source_system)) return NOTICE_KEEP_HEARD_LATE;
    return raise->source == raised && was_taken(cause, raise->source_system) ? NOTICE_KEEP_HEARD_AGAIN : NOTICE_KEEP_HEARD_NEW;
}

uint8_t notice_keep_judge_over(const notice_keep_heard *heard, const notice_over *over) {
    uint32_t place = cause_place(heard, over->kind, over->subject);
    const notice_keep_cause *cause = &heard->causes[place % NOTICE_BOOK_ROWS];
    if (place == NOTICE_BOOK_NONE) return NOTICE_KEEP_HEARD_NEW;
    if (over->source < heard_from(cause->raised, over->source_system)) return NOTICE_KEEP_HEARD_LATE;
    if (cause->last == NOTICE_REQUEST_OVER) return NOTICE_KEEP_HEARD_NEW;
    return over->source <= heard_from(cause->ended, over->source_system) ? NOTICE_KEEP_HEARD_LATE : NOTICE_KEEP_HEARD_NEW;
}

bool notice_keep_ended_past_room(const notice_keep_heard *heard, const notice_over *over) {
    uint32_t place = cause_place(heard, over->kind, over->subject);
    const notice_keep_cause *cause = &heard->causes[place % NOTICE_BOOK_ROWS];
    if (place == NOTICE_BOOK_NONE || cause->last != NOTICE_REQUEST_OVER) return false;
    return cause->seq > heard->requests[NOTICE_KEEP_IN_ONE_STEP - 1].seq;
}

void keep_heard_on_raise(notice_keep_heard *state, const ev_head *head, const notice_raise *event, ev_bytes tail) {
    uint8_t heard = notice_keep_judge_raise(state, event);
    notice_keep_request *request = notice_keep_next_request(state, head);
    notice_keep_cause *cause;
    if (request != NULL) {
        request->raise = *event;
        request->what = NOTICE_REQUEST_RAISE;
        request->heard = heard;
        if (tail.len > 0 && tail.len <= sizeof request->tail) memcpy(request->tail, tail.bytes, tail.len);
    }
    if (heard == NOTICE_KEEP_HEARD_LATE) return;
    cause = cause_for(state, event->kind, event->subject);
    if (cause == NULL) return;
    *source_of(cause->raised, event->source_system) = event->source;
    cause->seq = head->seq;
    if (request != NULL) cause->last = NOTICE_REQUEST_RAISE;
    if (heard == NOTICE_KEEP_HEARD_NEW) mark_taken(cause, event->source_system, request != NULL);
}

void keep_heard_on_over(notice_keep_heard *state, const ev_head *head, const notice_over *event) {
    uint8_t heard = notice_keep_judge_over(state, event);
    uint32_t place = cause_place(state, event->kind, event->subject);
    notice_keep_request *request = notice_keep_next_request(state, head);
    uint64_t *ended;
    if (request != NULL) {
        request->over = *event;
        request->what = NOTICE_REQUEST_OVER;
        request->heard = heard;
    }
    if (place == NOTICE_BOOK_NONE || heard == NOTICE_KEEP_HEARD_LATE) return;
    ended = source_of(state->causes[place].ended, event->source_system);
    if (event->source > *ended) *ended = event->source;
    state->causes[place].seq = head->seq;
    state->causes[place].last = NOTICE_REQUEST_OVER;
}

void keep_heard_on_kept(notice_keep_heard *state, const ev_head *head, const notice_kept *event) {
    notice_keep_cause *cause = cause_for(state, event->raise.kind, event->raise.subject);
    uint64_t *raised;
    notice_keep_settle_with(state, head);
    if (cause == NULL) return;
    raised = source_of(cause->raised, event->raise.source_system);
    if (event->raise.source > *raised) *raised = event->raise.source;
    cause->number = event->number;
    cause->seq = head->seq;
    cause->open = 1;
}

void keep_heard_on_closed(notice_keep_heard *state, const ev_head *head, const notice_closed *event) {
    notice_keep_settle(state, head);
    for (uint32_t place = 0; place < NOTICE_BOOK_ROWS; place++) {
        if (state->causes[place].number == event->number) state->causes[place].open = 0;
    }
}

static void not_taken(notice_keep_heard *heard, const notice_keep_request *request) {
    const notice_raise *raise = &request->raise;
    uint32_t place = cause_place(heard, raise->kind, raise->subject);
    if (request->what != NOTICE_REQUEST_RAISE || request->heard != NOTICE_KEEP_HEARD_NEW || place == NOTICE_BOOK_NONE) return;
    if (heard_from(heard->causes[place].raised, raise->source_system) != raise->source) return;
    mark_taken(&heard->causes[place], raise->source_system, false);
}

void keep_heard_on_refused(notice_keep_heard *state, const ev_head *head, const notice_refused *event) {
    const notice_keep_request *request = notice_keep_request_of(state, head->cause);
    if (event->request == NOTICE_REQUEST_RAISE && request != NULL) not_taken(state, request);
    notice_keep_settle_with(state, head);
}

void keep_heard_on_step_refused(notice_keep_heard *state, const ev_head *head, const ev_step_refused *event) {
    const notice_keep_request *request = notice_keep_request_of(state, head->cause);
    (void)event;
    if (request != NULL) not_taken(state, request);
    notice_keep_settle_all(state);
}
