#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/run_pull/src/run_pull_glue.h"

void run_pull_table_on_published(run_pull_table *table, const ev_head *head, const run_published *event) {
    (void)head;
    (void)run_pull_claim(table, event);
}

void run_pull_table_on_wanted(run_pull_table *table, const ev_head *head, const run_wanted *event) {
    run_pull_slot *slot;
    (void)head;
    if (!steps_is(event->run_id, STEPS_PULL, STEPS_PULL)) return;
    slot = run_pull_due(table);
    if (slot == NULL) return;
    slot->asking = 1u;
    slot->step_run = steps_run(event->run_id);
}

void run_pull_table_on_seen(run_pull_table *table, const ev_head *head, const run_pull_seen *event) {
    uint32_t index = run_pull_index(table, event->run_id);
    run_pull_slot *slot;
    (void)head;
    if (index >= RUN_PULL_SLOTS) return;
    slot = &table->slots[index];
    slot->seen.total = event->total;
    slot->seen.passed = event->passed;
    slot->seen.failed = event->failed;
    slot->seen.pending = event->pending;
    slot->seen.state = event->state;
    memset(slot->seen.reserved, 0, sizeof slot->seen.reserved);
    slot->has = 1u;
}

void run_pull_table_on_merge(run_pull_table *table, const ev_head *head, const run_pull_merge *event) {
    uint32_t index = run_pull_index(table, event->run_id);
    (void)head;
    if (index < RUN_PULL_SLOTS) table->slots[index].seen.merge = event->merge;
}

void run_pull_table_on_exited(run_pull_table *table, const ev_head *head, const proc_exited *event) {
    (void)head;
    run_pull_table_on_end(table, event->run_id, run_pull_exited_good(event));
}

void run_pull_table_on_killed(run_pull_table *table, const ev_head *head, const proc_killed *event) {
    (void)head;
    run_pull_table_on_end(table, event->run_id, false);
}

void run_pull_table_on_timed_out(run_pull_table *table, const ev_head *head, const proc_timed_out *event) {
    (void)head;
    run_pull_table_on_end(table, event->run_id, false);
}

void run_pull_table_on_unknown(run_pull_table *table, const ev_head *head, const proc_unknown *event) {
    (void)head;
    run_pull_table_on_end(table, event->run_id, false);
}

void run_pull_table_on_start_refused(run_pull_table *table, const ev_head *head, const proc_start_refused *event) {
    (void)head;
    run_pull_table_on_end(table, event->run_id, false);
}

void run_pull_table_on_refused(run_pull_table *table, const ev_head *head, const run_refused *event) {
    (void)head;
    run_pull_table_on_end(table, event->run_id, false);
}

void run_pull_table_on_lost(run_pull_table *table, const ev_head *head, const run_lost *event) {
    (void)head;
    run_pull_table_on_end(table, event->run_id, false);
}

static uint32_t left_after(uint32_t left_s, uint64_t elapsed) {
    uint32_t span;
    if (elapsed >= left_s) return 0u;
    span = elapsed & UINT32_MAX;
    return left_s - span;
}

void run_pull_table_on_tick(run_pull_table *table, const ev_head *head, const clock_tick *event) {
    uint64_t elapsed = (uint64_t)event->missed + 1u;
    (void)head;
    table->wake_s = 0u;
    for (uint32_t index = 0; index < RUN_PULL_SLOTS; index++) {
        run_pull_slot *slot = &table->slots[index];
        if (slot->used == 0u) continue;
        if (slot->fresh_left == 0u) slot->left_s = left_after(slot->left_s, elapsed);
        if (slot->fresh_life == 0u) slot->life_s = left_after(slot->life_s, elapsed);
        slot->fresh_left = 0u;
        slot->fresh_life = 0u;
    }
}

void run_pull_table_on_wake(run_pull_table *table, const ev_head *head, const clock_wake *event) {
    (void)head;
    table->wake_s = clockwake_fold(table->wake_s, event);
}

void run_pull_table_on_boot(run_pull_table *table, const ev_head *head, const ev_started *event) {
    (void)head;
    (void)event;
    table->wake_s = 0u;
    for (uint32_t index = 0; index < RUN_PULL_SLOTS; index++) {
        run_pull_slot *slot = &table->slots[index];
        if (slot->used == 0u) continue;
        if (run_pull_waiting(slot)) run_pull_wait(slot, 1u);
        slot->asking = 0u;
    }
}
