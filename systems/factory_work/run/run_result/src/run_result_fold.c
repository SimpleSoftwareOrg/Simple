#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/run_result/src/run_result_glue.h"
#include "systems/factory_work/run/steps/steps.h"

static void drop(run_result_table *table, uint64_t run_id) {
    uint32_t index = run_result_index(table, run_id);
    if (index < RUN_RESULT_SLOTS) memset(&table->slots[index], 0, sizeof table->slots[index]);
}

static uint32_t plus(uint32_t sum, uint32_t more) {
    return more > UINT32_MAX - sum ? UINT32_MAX : sum + more;
}

void run_result_table_on_ended(run_result_table *table, const ev_head *head, const run_agent_ended *event) {
    uint32_t place = run_result_free_slot(table);
    (void)head;
    if (steps_id(event->run_id, STEPS_HARVEST) == 0u) return;
    if (run_result_index(table, event->run_id) < RUN_RESULT_SLOTS || place >= RUN_RESULT_SLOTS) return;
    table->slots[place] = (run_result_slot){.run_id = event->run_id, .task_id = event->task_id,
                                             .state = RUN_RESULT_SLOT_WAITING};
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

void run_result_table_on_wanted(run_result_table *table, const ev_head *head, const run_wanted *event) {
    uint32_t index = run_result_index(table, steps_run(event->run_id));
    (void)head;
    if (!steps_is(event->run_id, STEPS_SCAN, STEPS_SCAN) || index >= RUN_RESULT_SLOTS) return;
    table->slots[index].state = RUN_RESULT_SLOT_SCANNING;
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
    if (event->reason == RUN_RESULT_WHY_FULL || event->reason == RUN_RESULT_WHY_BAD) return;
    drop(table, event->run_id);
}
