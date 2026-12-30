#include <string.h>

#include "systems/resilience/watch/outside/src/outside_part.h"

static const uint8_t slot_bits[OUTSIDE_WARN_SLOTS] = {1u, 2u, 4u, 8u, 16u, 32u};
static const uint8_t slot_clear[OUTSIDE_WARN_SLOTS] = {254u, 253u, 251u, 247u, 239u, 223u};

static void reset_open_row(outside_row *row) {
    row->seen = 1;
    row->outcome = RESILIENCE_OUTSIDE_OPEN;
    row->taken_us = 0;
    row->bytes = 0;
    row->oldest_us = 0;
    row->restored_us = 0;
    row->equal_us = 0;
    row->equal = RESILIENCE_RESTORE_NEVER;
    row->failed_since_us = 0;
    row->differs_since_us = 0;
    row->smaller_since_us = 0;
    row->oldest_moved_us = 0;
    row->history_since_us = 0;
    row->told_taken_us = 0;
    row->told_restored_us = 0;
    row->history_bad = 0;
    memset(row->peaks, 0, sizeof row->peaks);
}

static void clear_history(outside_row *row) {
    row->history_bad = 0;
    row->history_since_us = 0;
    row->oldest_moved_us = 0;
}

static void mark_history_bad(outside_row *row, int64_t head_us) {
    row->history_bad = 1;
    if (row->history_since_us == 0) row->history_since_us = head_us;
    row->oldest_moved_us = head_us;
}

static bool history_ok_now(const outside_row *row, int64_t now_us, int64_t oldest_us, int64_t prev_oldest) {
    if (outside_elapsed_at_least(now_us, oldest_us, row->oldest_limit_s)) return true;
    return prev_oldest > 0 && oldest_us < prev_oldest;
}

static void fold_history_present(outside_row *row, int64_t head_us, int64_t now_us, int64_t oldest_us) {
    int64_t prev_oldest = row->oldest_us;
    if (history_ok_now(row, now_us, oldest_us, prev_oldest)) {
        clear_history(row);
        return;
    }
    if (prev_oldest > 0 && oldest_us > prev_oldest) mark_history_bad(row, head_us);
}

static void fold_history(outside_row *row, const ev_head *head, const resilience_outside_seen *event, int64_t prev_oldest) {
    int64_t now_us = ev_time_known(head) ? head->time_us : -1;
    int64_t head_us = ev_time_known(head) && head->time_us > 0 ? head->time_us : 0;
    (void)prev_oldest;
    if (row->oldest_limit_s == 0) return;
    if (event->outcome == RESILIENCE_OUTSIDE_OK && event->oldest_us == 0) {
        mark_history_bad(row, head_us);
        return;
    }
    if (event->oldest_us > 0) fold_history_present(row, head_us, now_us, event->oldest_us);
}

static void fold_copy(outside_row *row, const ev_head *head, const resilience_outside_seen *event) {
    int64_t prev_oldest = row->oldest_us;
    int64_t now_us = ev_time_known(head) ? head->time_us : -1;
    uint64_t peak = 0;
    if (event->taken_us > 0) {
        outside_peak_prune(row, now_us);
        outside_peak_put(row, event->bytes, event->taken_us);
        peak = outside_peak_max(row, now_us);
        if (outside_smaller_than_nine_tenths(event->bytes, peak)) {
            if (row->smaller_since_us == 0) row->smaller_since_us = event->taken_us;
        } else {
            row->smaller_since_us = 0;
        }
        row->taken_us = event->taken_us;
        row->bytes = event->bytes;
    }
    fold_history(row, head, event, prev_oldest);
    if (event->oldest_us > 0 || event->outcome == RESILIENCE_OUTSIDE_OK) row->oldest_us = event->oldest_us;
}

static void fold_restore_differs(outside_row *row, int64_t restored_us, int64_t head_us) {
    if (row->differs_since_us != 0) return;
    row->differs_since_us = restored_us > 0 ? restored_us : head_us;
}

static void fold_restore(outside_row *row, const ev_head *head, const resilience_outside_seen *event) {
    int64_t head_us = ev_time_known(head) && head->time_us > 0 ? head->time_us : 0;
    if (event->equal == RESILIENCE_RESTORE_NEVER && event->restored_us == 0) return;
    row->restored_us = event->restored_us;
    row->equal = event->equal;
    if (event->equal == RESILIENCE_RESTORE_EQUAL && event->restored_us > 0) {
        row->equal_us = event->restored_us;
        row->differs_since_us = 0;
    } else if (event->equal == RESILIENCE_RESTORE_DIFFERS) {
        fold_restore_differs(row, event->restored_us, head_us);
    }
}

static int64_t time_kept(int64_t told_us, int64_t told_before_us, int64_t kept_us, int64_t head_us) {
    int64_t time_us = told_us == told_before_us ? kept_us : told_us;
    return head_us > 0 && time_us > head_us ? head_us : time_us;
}

static resilience_outside_seen keep_times(outside_row *row, const resilience_outside_seen *event, int64_t head_us) {
    resilience_outside_seen kept = *event;
    if (event->taken_us > 0) {
        kept.taken_us = time_kept(event->taken_us, row->told_taken_us, row->taken_us, head_us);
        row->told_taken_us = event->taken_us;
    }
    if (event->restored_us > 0) {
        kept.restored_us = time_kept(event->restored_us, row->told_restored_us, row->restored_us, head_us);
        row->told_restored_us = event->restored_us;
    }
    return kept;
}

void outside_book_on_outside_seen(outside_book *book, const ev_head *head, const resilience_outside_seen *event) {
    outside_row *row = outside_find_mut(book, event->set);
    int64_t head_us = ev_time_known(head) && head->time_us > 0 ? head->time_us : 0;
    resilience_outside_seen kept;
    if (row == NULL || row->configured == 0) return;
    if (event->outcome == RESILIENCE_OUTSIDE_OPEN) {
        reset_open_row(row);
        return;
    }
    row->seen = 1;
    row->outcome = event->outcome;
    if (event->outcome == RESILIENCE_OUTSIDE_FAILED) {
        if (row->failed_since_us == 0) row->failed_since_us = head_us;
    } else if (event->outcome == RESILIENCE_OUTSIDE_OK) {
        row->failed_since_us = 0;
    }
    kept = keep_times(row, event, head_us);
    fold_copy(row, head, &kept);
    fold_restore(row, head, &kept);
}

void outside_book_on_warned(outside_book *book, const ev_head *head, const resilience_warned *event) {
    int32_t slot = outside_what_to_slot(event->what);
    outside_row *row;
    (void)head;
    if (slot < 0) return;
    row = outside_alloc_row(book, event->set);
    if (row == NULL) return;
    row->warned_mask |= slot_bits[slot];
    row->warned_since[slot] = event->since_us;
}

void outside_book_on_over(outside_book *book, const ev_head *head, const resilience_over *event) {
    int32_t slot = outside_what_to_slot(event->what);
    outside_row *row;
    (void)head;
    if (slot < 0) return;
    row = outside_find_mut(book, event->set);
    if (row == NULL) return;
    if ((row->warned_mask & slot_bits[slot]) == 0) return;
    if (event->since_us != row->warned_since[slot]) return;
    row->warned_mask &= slot_clear[slot];
    row->warned_since[slot] = 0;
    if (slot == OUTSIDE_SLOT_HISTORY_SHORT) clear_history(row);
    if (row->configured == 0 && row->warned_mask == 0) memset(row, 0, sizeof *row);
}

void outside_book_on_started(outside_book *book, const ev_head *head, const ev_started *event) {
    (void)event;
    book->wake_s = 0;
    if (book->started == 0 && ev_time_known(head)) {
        book->started = 1;
        book->first_start_us = head->time_us;
    }
}

static void tick_expire_row(outside_row *row, int64_t now_us) {
    uint64_t peak = 0;
    outside_peak_prune(row, now_us);
    peak = outside_peak_max(row, now_us);
    if (!outside_smaller_than_nine_tenths(row->bytes, peak)) row->smaller_since_us = 0;
    if (row->history_bad != 0 && row->oldest_us > 0 && outside_elapsed_at_least(now_us, row->oldest_us, row->oldest_limit_s)) {
        clear_history(row);
    }
}

void outside_book_on_clock_tick(outside_book *book, const ev_head *head, const clock_tick *event) {
    int64_t now_us = ev_time_known(head) ? head->time_us : -1;
    (void)event;
    book->wake_s = 0;
    if (now_us < 0) return;
    for (uint32_t index = 0; index < OUTSIDE_MAX_ROWS; index++) {
        outside_row *row = &book->rows[index];
        if (row->used != 0 && row->configured != 0) tick_expire_row(row, now_us);
    }
}

void outside_book_on_clock_wake(outside_book *book, const ev_head *head, const clock_wake *event) {
    (void)head;
    book->wake_s = clockwake_fold(book->wake_s, event);
}
