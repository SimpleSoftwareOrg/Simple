#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/run_keep/src/run_keep_internal.h"

static uint32_t bump(uint32_t count) {
    return count < UINT32_MAX ? count + 1u : count;
}

static void stray(run_table *table) {
    table->strays = bump(table->strays);
}

static void move_to(run_table *table, run_slot *slot, uint8_t state) {
    uint8_t was = slot->state;
    if (was != RUN_STATE_FREE && was < RUN_STATE_COUNT && table->counts[was] > 0u) table->counts[was]--;
    slot->state = state;
    if (state != RUN_STATE_FREE && state < RUN_STATE_COUNT) table->counts[state] = bump(table->counts[state]);
}

static run_slot *room_of(run_table *table) {
    run_slot *oldest = NULL;
    for (uint32_t index = 0; index < RUN_KEEP_SLOTS; index++) {
        run_slot *slot = &table->slots[index];
        if (slot->state == RUN_STATE_FREE) return slot;
        if (run_keep_live(slot->state) || slot->unreported != 0u) continue;
        if (oldest == NULL || slot->request_seq < oldest->request_seq) oldest = slot;
    }
    return oldest;
}

static void count_from(run_slot *slot, uint32_t left_s) {
    slot->left_s = left_s;
    slot->fresh = 1;
}

void run_keep_table_on_start(run_table *table, const ev_head *head, const proc_start_wanted *event) {
    run_slot *slot = run_keep_slot(table, event->run_id) != NULL ? NULL : room_of(table);
    if (slot == NULL) {
        table->dropped = bump(table->dropped);
        return;
    }
    move_to(table, slot, RUN_STATE_FREE);
    memset(slot, 0, sizeof *slot);
    slot->run_id = event->run_id;
    slot->task_id = event->corr_id;
    slot->request_seq = head->seq;
    slot->starts = event->starts;
    count_from(slot, run_keep_deadline_s(event->wall_limit_ms));
    move_to(table, slot, RUN_STATE_REQUESTED);
}

void run_keep_table_on_refused(run_table *table, const ev_head *head, const run_refused *event) {
    (void)head;
    (void)event;
    table->refused = bump(table->refused);
}

void run_keep_table_on_lost(run_table *table, const ev_head *head, const run_lost *event) {
    run_slot *slot = run_keep_slot(table, event->run_id);
    (void)head;
    if (slot == NULL || (!run_keep_live(slot->state) && slot->unreported == 0u)) {
        stray(table);
        return;
    }
    slot->left_s = 0;
    slot->unreported = 0;
    move_to(table, slot, RUN_STATE_UNKNOWN);
}

void run_keep_table_on_kill(run_table *table, const ev_head *head, const proc_kill_wanted *event) {
    run_slot *slot = run_keep_slot(table, event->run_id);
    if (slot == NULL || !run_keep_live(slot->state)) {
        stray(table);
        return;
    }
    slot->killing = 1;
    slot->kill_seq = head->seq;
    count_from(slot, RUN_KEEP_MARGIN_S);
}

void run_keep_table_on_started(run_table *table, const ev_head *head, const proc_started *event) {
    run_slot *slot = run_keep_slot(table, event->run_id);
    (void)head;
    if (slot == NULL || slot->state != RUN_STATE_REQUESTED) {
        stray(table);
        return;
    }
    move_to(table, slot, RUN_STATE_STARTED);
}

void run_keep_table_on_output(run_table *table, const ev_head *head, const proc_output_stored *event) {
    run_slot *slot = run_keep_slot(table, event->run_id);
    (void)head;
    if (slot == NULL || event->stream < PROC_STREAM_STDOUT || event->stream > PROC_STREAM_STDERR) {
        stray(table);
        return;
    }
    slot->chunks[event->stream - 1u] = bump(slot->chunks[event->stream - 1u]);
    slot->last_index[event->stream - 1u] = event->index;
}

static void end_run(run_table *table, uint64_t run_id, uint8_t state, bool from_requested) {
    run_slot *slot = run_keep_slot(table, run_id);
    bool open = slot != NULL && (from_requested ? slot->state == RUN_STATE_REQUESTED : run_keep_live(slot->state));
    if (!open) {
        if (slot != NULL) slot->unreported = 0;
        stray(table);
        return;
    }
    slot->left_s = 0;
    move_to(table, slot, state);
}

void run_keep_table_on_exited(run_table *table, const ev_head *head, const proc_exited *event) {
    (void)head;
    end_run(table, event->run_id, RUN_STATE_EXITED, false);
}

void run_keep_table_on_killed(run_table *table, const ev_head *head, const proc_killed *event) {
    (void)head;
    end_run(table, event->run_id, RUN_STATE_KILLED, false);
}

void run_keep_table_on_timed_out(run_table *table, const ev_head *head, const proc_timed_out *event) {
    (void)head;
    end_run(table, event->run_id, RUN_STATE_TIMED_OUT, false);
}

void run_keep_table_on_unknown(run_table *table, const ev_head *head, const proc_unknown *event) {
    (void)head;
    end_run(table, event->run_id, RUN_STATE_UNKNOWN, false);
}

void run_keep_table_on_start_refused(run_table *table, const ev_head *head, const proc_start_refused *event) {
    (void)head;
    end_run(table, event->run_id, RUN_STATE_REFUSED, true);
}

void run_keep_table_on_tick(run_table *table, const ev_head *head, const clock_tick *event) {
    (void)head;
    table->wake_s = 0;
    for (uint32_t index = 0; index < RUN_KEEP_SLOTS; index++) {
        run_slot *slot = &table->slots[index];
        if (!run_keep_live(slot->state)) continue;
        if (slot->fresh == 0u) slot->left_s = run_keep_left_after(slot->left_s, event);
        slot->fresh = 0;
    }
}

void run_keep_table_on_wake(run_table *table, const ev_head *head, const clock_wake *event) {
    (void)head;
    table->wake_s = clockwake_fold(table->wake_s, event);
}

static void orphan(run_table *table, run_slot *slot) {
    if (!run_keep_live(slot->state)) return;
    slot->left_s = 0;
    slot->unreported = 1;
    move_to(table, slot, RUN_STATE_UNKNOWN);
}

void run_keep_table_on_boot(run_table *table, const ev_head *head, const ev_started *event) {
    (void)head;
    for (uint32_t index = 0; index < RUN_KEEP_SLOTS; index++) orphan(table, &table->slots[index]);
    table->starts = event->starts;
    table->wake_s = 0;
}
