#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/clock/catalog/clockwake.h"
#include "systems/posting/editorial/schedule/src/schedule_internal.h"

bool schedule_entry_waiting(const schedule_entry *entry) {
    if (entry == NULL) return false;
    if (entry->state != EDITORIAL_POST_SCHEDULED_STATE) return false;
    return entry->fired != SCHEDULE_FIRED && entry->missed == 0;
}

static void note_candidate(schedule_slot_scan *scan, int64_t due_utc, int64_t now_utc, bool has_now) {
    scan->scheduled_count += 1u;
    if (!scan->has_earliest || due_utc < scan->earliest_utc) {
        scan->earliest_utc = due_utc;
        scan->has_earliest = true;
    }
    if (has_now && due_utc <= now_utc) {
        scan->more_waiting = true;
    }
}

void schedule_scan_state(const schedule_state *state, int64_t now_utc, bool has_now, schedule_slot_scan *scan) {
    uint32_t count = schedule_safe_post_count(state);
    memset(scan, 0, sizeof *scan);
    for (uint32_t slot = 0; slot < count; slot++) {
        if (schedule_entry_waiting(&state->entries[slot])) {
            note_candidate(scan, state->entries[slot].due_utc, now_utc, has_now);
        }
    }
}

void schedule_build_wake(const schedule_slot_scan *scan, int64_t now_utc, bool has_now, schedule_wake *wake) {
    memset(wake, 0, sizeof *wake);
    if (!scan->has_earliest) return;
    wake->active = 1u;
    wake->due_utc = scan->earliest_utc;
    if (!has_now) return;
    if (scan->more_waiting || scan->earliest_utc <= now_utc) {
        wake->immediate = 1u;
        wake->after_s = 1u;
        return;
    }
    wake->after_s = schedule_clamp_wait(schedule_utc_diff(scan->earliest_utc, now_utc));
}

void schedule_mark_replaces(const schedule_wake *previous, schedule_wake *next) {
    if (previous == NULL || next == NULL || previous->active == 0 || next->active == 0) {
        return;
    }
    if (previous->due_utc != next->due_utc || previous->immediate != next->immediate) {
        next->replaces = 1u;
    }
}

void schedule_recompute_wake(schedule_state *state, int64_t now_utc, bool has_now, uint32_t from_s) {
    schedule_slot_scan scan;
    schedule_wake next;
    schedule_wake previous;
    if (state == NULL) return;
    previous = state->wake;
    schedule_scan_state(state, now_utc, has_now, &scan);
    schedule_build_wake(&scan, now_utc, has_now, &next);
    next.from_s = next.active != 0 ? from_s : 0u;
    schedule_mark_replaces(&previous, &next);
    state->earliest_due_utc = scan.has_earliest ? scan.earliest_utc : 0;
    state->has_due = scan.has_earliest ? 1u : 0u;
    state->more_waiting = scan.more_waiting ? 1u : 0u;
    state->scheduled_count = scan.scheduled_count;
    state->wake = next;
}

void schedule_fold_wake(schedule_state *state, const clock_wake *wake) {
    if (state == NULL || wake == NULL) return;
    state->wake_s = clockwake_fold(state->wake_s, wake);
    state->wake_s_pending = state->wake_s > 0 ? 1u : 0u;
}
