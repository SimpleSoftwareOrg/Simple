#include <string.h>

#include "systems/inbox/sources/reviews_in/src/reviews_in_internal.h"

static uint32_t next_left_after_tick(const reviews_in_poll *poll, const clock_tick *event) {
    uint32_t delta = 0;
    if ((poll->tick_seen & REVIEWS_IN_TICK_SEEN) == 0U) return 0;
    if (event->at_s >= poll->last_tick_s) delta = event->at_s - poll->last_tick_s;
    return delta >= poll->left_s ? 0U : poll->left_s - delta;
}

static bool emit_poll_start(const reviews_in_poll *poll, const clock_tick *event, ev_out *out) {
    uint32_t call = reviews_in_next_call(poll->call);
    int64_t mark_utc = poll->has_mark != 0 ? poll->mark_utc : 0;
    sources_poll_started started = {.offset = mark_utc, .call = call,
                                    .limit = SOURCES_REVIEWS_PAGE_SIZE, .timeout_s = 0};
    reviews_in_arg arg = {.page_index = 1};
    outcall_want want = {.call = call, .service = SOURCES_SERVICE_REVIEWS,
                         .operation = SOURCES_OP_LIST_REVIEWS,
                         .budget_ms = REVIEWS_IN_REQUEST_BUDGET_MS, .attempts_max = 1};
    clock_wake wake = {.after_s = reviews_in_effective_period(poll), .from_s = event->at_s};
    memcpy(want.arg, &arg, sizeof arg);
    if (!reviews_in_emit_poll_started(out, &started)) return false;
    if (!reviews_in_emit_want(out, &want)) return false;
    return reviews_in_emit_wake(out, &wake);
}

void reviews_in_on_clock_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    const reviews_in_poll *poll = reviews_in_read_poll(view);
    uint8_t reason = SOURCES_STOP_NONE;
    uint32_t left_s;
    (void)head;
    if (poll == NULL || event == NULL || out == NULL) return;
    if ((poll->tick_seen & REVIEWS_IN_SWITCHED_OFF) != 0U || reviews_in_stopped(poll, &reason) || poll->in_flight != 0) return;
    if (poll->has_target == 0) return;
    left_s = next_left_after_tick(poll, event);
    if (left_s == 0) {
        (void)emit_poll_start(poll, event, out);
        return;
    }
    clock_wake wake = {.after_s = left_s, .from_s = event->at_s};
    (void)reviews_in_emit_wake(out, &wake);
}

static bool reviews_in_done_skips(const reviews_in_poll *poll, const outcall_done *event) {
    uint8_t reason = SOURCES_STOP_NONE;
    if (poll == NULL || event == NULL || event->service != SOURCES_SERVICE_REVIEWS) return true;
    if ((poll->tick_seen & REVIEWS_IN_SWITCHED_OFF) != 0U || reviews_in_stopped(poll, &reason)) return true;
    return poll->poll_active != 0 &&
           event->outcome != OUTCALL_OUTCOME_LOST && event->outcome != OUTCALL_OUTCOME_UNKNOWN;
}

void reviews_in_on_outcall_done(const ev_view *view, const ev_head *head, const outcall_done *event, ev_out *out) {
    const reviews_in_poll *poll = reviews_in_read_poll(view);
    uint32_t wait_s;
    (void)head;
    if (out == NULL || reviews_in_done_skips(poll, event)) return;
    wait_s = event->outcome == OUTCALL_OUTCOME_LIMITED
                 ? reviews_in_clamp_retry(event->retry_after_s, reviews_in_effective_period(poll))
                 : reviews_in_effective_period(poll);
    clock_wake wake = {.after_s = wait_s, .from_s = 0};
    (void)reviews_in_emit_wake(out, &wake);
}
