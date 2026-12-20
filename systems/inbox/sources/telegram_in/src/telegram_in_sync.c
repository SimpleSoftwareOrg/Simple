#include <string.h>

#include "systems/inbox/sources/telegram_in/src/telegram_in_internal.h"

static uint32_t next_left_after_tick(const telegram_in_poll *poll, const clock_tick *event) {
    uint32_t delta = 0;
    if (poll->tick_seen == 0) return 0;
    if (event->at_s >= poll->last_tick_s) delta = event->at_s - poll->last_tick_s;
    return delta >= poll->left_s ? 0U : poll->left_s - delta;
}

static bool emit_poll_start(const telegram_in_poll *poll, const clock_tick *event, ev_out *out) {
    uint32_t call = telegram_in_next_call(poll->call);
    int64_t offset = telegram_in_offset(poll);
    uint8_t limit = telegram_in_effective_limit(poll);
    uint8_t timeout_s = telegram_in_effective_timeout(poll);
    sources_poll_started started = {.offset = offset, .call = call, .limit = limit, .timeout_s = timeout_s};
    telegram_in_arg arg = {.offset = offset, .limit = limit, .timeout_s = timeout_s};
    outcall_want want = {.call = call, .service = SOURCES_SERVICE_TELEGRAM, .operation = SOURCES_OP_GET_UPDATES,
                         .budget_ms = TELEGRAM_IN_REQUEST_BUDGET_MS, .attempts_max = 1};
    clock_wake wake = {.after_s = telegram_in_effective_period(poll), .from_s = event->at_s};
    memcpy(want.arg, &arg, sizeof arg);
    if (!telegram_in_emit_poll_started(out, &started)) return false;
    if (!telegram_in_emit_want(out, &want)) return false;
    return telegram_in_emit_wake(out, &wake);
}

void telegram_in_on_clock_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    const telegram_in_poll *poll = telegram_in_read_poll(view);
    uint8_t reason = SOURCES_STOP_NONE;
    uint32_t left_s;
    (void)head;
    if (poll == NULL || event == NULL || out == NULL) return;
    if (poll->disabled != 0 || telegram_in_stopped(poll, &reason) || poll->in_flight != 0) return;
    left_s = next_left_after_tick(poll, event);
    if (left_s == 0) {
        (void)emit_poll_start(poll, event, out);
        return;
    }
    clock_wake wake = {.after_s = left_s, .from_s = event->at_s};
    (void)telegram_in_emit_wake(out, &wake);
}

void telegram_in_on_outcall_done(const ev_view *view, const ev_head *head, const outcall_done *event, ev_out *out) {
    const telegram_in_poll *poll = telegram_in_read_poll(view);
    uint8_t reason = SOURCES_STOP_NONE;
    uint32_t wait_s;
    (void)head;
    if (poll == NULL || event == NULL || out == NULL) return;
    if (event->service != SOURCES_SERVICE_TELEGRAM) return;
    if (poll->disabled != 0 || telegram_in_stopped(poll, &reason)) return;
    wait_s = event->outcome == OUTCALL_OUTCOME_LIMITED
                 ? telegram_in_clamp_retry(event->retry_after_s, telegram_in_effective_period(poll))
                 : telegram_in_effective_period(poll);
    clock_wake wake = {.after_s = wait_s, .from_s = 0};
    (void)telegram_in_emit_wake(out, &wake);
}
