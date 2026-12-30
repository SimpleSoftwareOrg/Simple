#include <stddef.h>
#include <string.h>

#include "systems/resilience/watch/outside/src/outside_part.h"

static outside_scratch *scratch_of(ev_out *out, const outside_book *book) {
    uint32_t bytes = 0;
    outside_scratch *scratch = ev_scratch(out, &bytes);
    if (book == NULL || scratch == NULL || bytes < sizeof *scratch) return NULL;
    memcpy(&scratch->after, book, sizeof scratch->after);
    return scratch;
}

static uint32_t peak_wait_s(const outside_row *row, int64_t now_us) {
    uint32_t best = 0;
    for (uint32_t index = 0; index < OUTSIDE_PEAKS; index++) {
        const outside_peak *peak = &row->peaks[index];
        uint32_t wait = 0;
        if (peak->taken_us == 0) continue;
        if (!outside_smaller_than_nine_tenths(row->bytes, peak->bytes)) continue;
        wait = outside_seconds_until(now_us, peak->taken_us, OUTSIDE_SMALLER_WINDOW_S);
        if (wait > 0 && (best == 0 || wait < best)) best = wait;
    }
    return best;
}

static bool warned(const outside_row *row, uint32_t slot) {
    return (row->warned_mask & (1u << slot)) != 0;
}

static clockwake_need row_due_need(const outside_book *book, const outside_row *row, int64_t now_us, bool time_known) {
    clockwake_need none = {0, false};
    for (uint32_t slot = 0; slot < OUTSIDE_WARN_SLOTS; slot++) {
        bool is_open = warned(row, slot);
        outside_want want = outside_want_slot(book, row, slot, now_us);
        if (want.active != is_open) return clockwake_data(0, time_known);
    }
    return none;
}

static clockwake_need row_late_need(const outside_book *book, const outside_row *row, int64_t now_us, bool time_known) {
    clockwake_need best = {0, false};
    int64_t copy_ref = row->taken_us > 0 ? row->taken_us : book->first_start_us;
    int64_t rest_ref = row->equal_us > 0 ? row->equal_us : book->first_start_us;
    if (!warned(row, OUTSIDE_SLOT_LATE) && (row->taken_us > 0 || book->started != 0)) {
        uint32_t wait = outside_seconds_until(now_us, copy_ref, row->copy_limit_s);
        best = clockwake_least(best, clockwake_data(wait, time_known));
    }
    if (!warned(row, OUTSIDE_SLOT_RESTORE_LATE) && (row->equal_us > 0 || book->started != 0)) {
        uint32_t wait = outside_seconds_until(now_us, rest_ref, row->restore_limit_s);
        best = clockwake_least(best, clockwake_data(wait, time_known));
    }
    return best;
}

static clockwake_need row_expire_need(const outside_row *row, int64_t now_us, bool time_known) {
    clockwake_need best = {0, false};
    if (warned(row, OUTSIDE_SLOT_SMALLER)) {
        best = clockwake_least(best, clockwake_data(peak_wait_s(row, now_us), time_known));
    }
    if (warned(row, OUTSIDE_SLOT_HISTORY_SHORT) && row->oldest_us > 0) {
        uint32_t wait = outside_seconds_until(now_us, row->oldest_us, row->oldest_limit_s);
        best = clockwake_least(best, clockwake_data(wait, time_known));
    }
    if (warned(row, OUTSIDE_SLOT_HISTORY_SHORT) && row->oldest_moved_us > 0) {
        uint32_t wait = outside_seconds_until(now_us, row->oldest_moved_us, OUTSIDE_OLDEST_QUIET_S);
        best = clockwake_least(best, clockwake_data(wait, time_known));
    }
    return best;
}

static clockwake_need row_timer_need(const outside_book *book, const outside_row *row, int64_t now_us, bool time_known) {
    clockwake_need none = {0, false};
    if (row->configured == 0 || outside_is_open(row)) return none;
    return clockwake_least(row_late_need(book, row, now_us, time_known), row_expire_need(row, now_us, time_known));
}

clockwake_need outside_need(const outside_book *book, int64_t time_us) {
    clockwake_need best = {0, false};
    bool time_known = time_us != INT64_MIN;
    int64_t now_us = time_known ? time_us : -1;
    if (book == NULL) return best;
    for (uint32_t index = 0; index < OUTSIDE_MAX_ROWS; index++) {
        const outside_row *row = &book->rows[index];
        if (row->used == 0) continue;
        best = clockwake_least(best, row_due_need(book, row, now_us, time_known));
        best = clockwake_least(best, row_timer_need(book, row, now_us, time_known));
    }
    return best;
}

void outside_on_outside_seen(const ev_view *view, const ev_head *head, const resilience_outside_seen *event, ev_out *out) {
    const outside_book *book = outside_read_book(view);
    outside_scratch *scratch = scratch_of(out, book);
    outside_row *row;
    outside_budget budget = {OUTSIDE_PER_OUTSIDE_SEEN, OUTSIDE_PER_OUTSIDE_SEEN};
    outside_emit_ctx ctx;
    if (scratch == NULL) return;
    ctx = (outside_emit_ctx){.book = &scratch->after, .head = head, .out = out, .budget = &budget};
    outside_book_on_outside_seen(&scratch->after, head, event);
    row = outside_find_mut(&scratch->after, event->set);
    if (row != NULL && ev_time_known(head)) outside_sync_row(&ctx, row);
    clockwake_after_step(out, RESILIENCE_WATCH_CLOCK_WAKE, outside_need(&scratch->after, head->time_us), book->wake_s);
}

void outside_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    const outside_book *book = outside_read_book(view);
    outside_scratch *scratch = scratch_of(out, book);
    outside_budget budget = {OUTSIDE_PER_TICK, OUTSIDE_PER_TICK};
    outside_emit_ctx ctx;
    if (scratch == NULL) return;
    ctx = (outside_emit_ctx){.book = &scratch->after, .head = head, .out = out, .budget = &budget};
    outside_book_on_clock_tick(&scratch->after, head, event);
    if (ev_time_known(head)) outside_sync_all(&ctx);
    clockwake_after_tick(out, RESILIENCE_WATCH_CLOCK_WAKE, outside_need(&scratch->after, head->time_us), event);
}

void outside_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out) {
    const outside_book *book = outside_read_book(view);
    outside_scratch *scratch = scratch_of(out, book);
    if (scratch == NULL) return;
    outside_book_on_started(&scratch->after, head, event);
    clockwake_after_start(out, RESILIENCE_WATCH_CLOCK_WAKE, outside_need(&scratch->after, head->time_us));
}

static clockwake_need outside_need_view(const ev_view *view, int64_t time_us) {
    return outside_need(outside_read_book(view), time_us);
}

const clockwake_probe outside_clock_probe = {
    .selector = "resilience.outside",
    .wake_offset = offsetof(outside_book, wake_s),
    .need = outside_need_view,
};
