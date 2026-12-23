#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/run_result/src/run_result_glue.h"
#include "systems/factory_work/run/steps/steps.h"

static void drop(run_result_table *table, uint64_t run_id) {
    uint32_t index = run_result_index(table, run_id);
    if (index < RUN_RESULT_SLOTS) memset(&table->slots[index], 0, sizeof table->slots[index]);
}

static void hold(run_result_slot *slot) {
    slot->state = RUN_RESULT_SLOT_HELD;
    slot->left_s = RUN_RESULT_RETRY_S;
    slot->fresh = 1;
}

static void queue(run_result_slot *slot) {
    hold(slot);
    slot->state = RUN_RESULT_SLOT_QUEUED;
}

static void unplaced(run_result_table *table, uint64_t step_id) {
    uint32_t index = run_result_unplaced_index(table, step_id);
    if (index >= RUN_RESULT_SLOTS) return;
    table->slots[index].redo = steps_field(step_id);
    table->slots[index].left_s = RUN_RESULT_RETRY_S;
    table->slots[index].fresh = 1;
}

static void try_ended(run_result_table *table, uint64_t step_id) {
    for (uint32_t index = 0; index < RUN_RESULT_SLOTS; index++) {
        run_result_slot *slot = &table->slots[index];
        if (slot->state != RUN_RESULT_SLOT_REMOVING || slot->clear_id != step_id) continue;
        if (slot->reported != 0u) hold(slot);
    }
}

static uint32_t plus(uint32_t sum, uint32_t more) {
    return more > UINT32_MAX - sum ? UINT32_MAX : sum + more;
}

void run_result_table_on_ended(run_result_table *table, const ev_head *head, const run_agent_ended *event) {
    uint32_t place = run_result_free_slot(table);
    (void)head;
    if (steps_id(event->run_id, STEPS_HARVEST) == 0u) return;
    if (run_result_index(table, event->run_id) < RUN_RESULT_SLOTS || place >= RUN_RESULT_SLOTS) return;
    if (run_result_task_held(table, event->task_id)) return;
    table->slots[place] = (run_result_slot){.run_id = event->run_id, .task_id = event->task_id,
                                             .state = RUN_RESULT_SLOT_REMOVING};
}

void run_result_table_on_stored(run_result_table *table, const ev_head *head, const proc_output_stored *event) {
    uint32_t index = run_result_step_index(table, event->run_id, RUN_RESULT_SLOT_WAITING);
    uint32_t stream = event->stream == PROC_STREAM_STDOUT ? RUN_RESULT_OUT : RUN_RESULT_ERR;
    run_result_slot *slot;
    (void)head;
    if (index >= RUN_RESULT_SLOTS) return;
    if (event->stream != PROC_STREAM_STDOUT && event->stream != PROC_STREAM_STDERR) return;
    slot = &table->slots[index];
    slot->bytes[stream] = plus(slot->bytes[stream], event->length);
    slot->chunks[stream] = plus(slot->chunks[stream], 1u);
    if (event->index == 0u) memcpy(slot->hash[stream], event->hash, RUN_RESULT_HASH);
}

static bool scan_step(uint64_t step) {
    return steps_is(step, STEPS_SCAN, STEPS_SCAN) || steps_is(step, STEPS_SCAN_AGAIN, STEPS_SCAN_AGAIN);
}

static void harvest_anew(run_result_slot *slot) {
    run_result_slot next = {.run_id = slot->run_id, .task_id = slot->task_id, .state = RUN_RESULT_SLOT_WAITING,
                            .again = slot->again | RUN_RESULT_AGAIN_HARVEST};
    *slot = next;
}

static void take_removal(run_result_table *table, const run_wanted *event) {
    for (uint32_t index = 0; index < RUN_RESULT_SLOTS; index++) {
        run_result_slot *slot = &table->slots[index];
        if (slot->state == RUN_RESULT_SLOT_FREE || slot->task_id != event->task_id) continue;
        if (slot->state == RUN_RESULT_SLOT_WAITING) slot->harvest_left = 1;
        slot->clear_id = event->run_id;
        slot->state = RUN_RESULT_SLOT_REMOVING;
        slot->redo = 0;
    }
}

void run_result_table_on_wanted(run_result_table *table, const ev_head *head, const run_wanted *event) {
    uint32_t index = run_result_index(table, steps_run(event->run_id));
    (void)head;
    if (steps_is(event->run_id, STEPS_AGENT_CLEAR, STEPS_AGENT_CLEAR_AGAIN)) {
        take_removal(table, event);
        return;
    }
    if (index >= RUN_RESULT_SLOTS) return;
    if (table->slots[index].redo == steps_field(event->run_id)) table->slots[index].redo = 0;
    if (steps_is(event->run_id, STEPS_HARVEST, STEPS_HARVEST)) table->slots[index].state = RUN_RESULT_SLOT_WAITING;
    if (steps_is(event->run_id, STEPS_HARVEST_CLEAR, STEPS_HARVEST_CLEAR)) harvest_anew(&table->slots[index]);
    if (steps_is(event->run_id, STEPS_SCAN_AGAIN, STEPS_SCAN_AGAIN)) table->slots[index].again |= RUN_RESULT_AGAIN_SCAN;
    if (scan_step(event->run_id)) table->slots[index].state = RUN_RESULT_SLOT_SCANNING;
}

void run_result_table_on_check(run_result_table *table, const ev_head *head, const run_patch_check *event) {
    uint32_t index = run_result_index(table, event->run_id);
    (void)head;
    if (index < RUN_RESULT_SLOTS) table->slots[index].state = RUN_RESULT_SLOT_CHECKING;
}

void run_result_table_on_ready(run_result_table *table, const ev_head *head, const run_patch_ready *event) {
    (void)head;
    drop(table, event->run_id);
}

void run_result_table_on_failed(run_result_table *table, const ev_head *head, const run_patch_failed *event) {
    (void)head;
    uint32_t index = run_result_index(table, event->run_id);
    if (event->reason == RUN_RESULT_WHY_FULL || event->reason == RUN_RESULT_WHY_BAD) return;
    if (event->reason != RUN_RESULT_WHY_CONTAINER) drop(table, event->run_id);
    else if (index < RUN_RESULT_SLOTS) {
        table->slots[index].reported = 1;
        hold(&table->slots[index]);
    }
}

void run_result_table_on_refused(run_result_table *table, const ev_head *head, const run_refused *event) {
    (void)head;
    try_ended(table, event->run_id);
    if (event->reason != RUN_REFUSED_AT_CAPACITY) return;
    unplaced(table, event->run_id);
    for (uint32_t index = 0; index < RUN_RESULT_SLOTS; index++) {
        run_result_slot *slot = &table->slots[index];
        if (slot->state == RUN_RESULT_SLOT_REMOVING && slot->clear_id == event->run_id) queue(slot);
    }
}

void run_result_table_on_exited(run_result_table *table, const ev_head *head, const proc_exited *event) {
    (void)head;
    if (event->term_kind == PROC_TERM_EXITED && event->exit_code == 0) return;
    try_ended(table, event->run_id);
}

void run_result_table_on_killed(run_result_table *table, const ev_head *head, const proc_killed *event) {
    (void)head;
    try_ended(table, event->run_id);
}

void run_result_table_on_timed_out(run_result_table *table, const ev_head *head, const proc_timed_out *event) {
    (void)head;
    try_ended(table, event->run_id);
}

void run_result_table_on_unknown(run_result_table *table, const ev_head *head, const proc_unknown *event) {
    (void)head;
    try_ended(table, event->run_id);
}

void run_result_table_on_start_refused(run_result_table *table, const ev_head *head, const proc_start_refused *event) {
    (void)head;
    try_ended(table, event->run_id);
}

void run_result_table_on_lost(run_result_table *table, const ev_head *head, const run_lost *event) {
    (void)head;
    if (event->reason != RUN_LOST_RESTARTED) try_ended(table, event->run_id);
}

void run_result_table_on_tick(run_result_table *table, const ev_head *head, const clock_tick *event) {
    (void)head;
    table->wake_s = 0;
    for (uint32_t index = 0; index < RUN_RESULT_SLOTS; index++) {
        run_result_slot *slot = &table->slots[index];
        if (!run_result_waits(slot)) continue;
        slot->left_s = run_result_left_after(slot, event);
        slot->fresh = 0;
    }
}

void run_result_table_on_wake(run_result_table *table, const ev_head *head, const clock_wake *event) {
    (void)head;
    table->wake_s = clockwake_fold(table->wake_s, event);
}

void run_result_table_on_boot(run_result_table *table, const ev_head *head, const ev_started *event) {
    (void)head;
    (void)event;
    table->wake_s = 0;
}
