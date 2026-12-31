#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/narrow.h"
#include "systems/factory_work/run/run_result/run_result.h"
#include "systems/factory_work/run/steps/steps.h"

uint32_t run_result_index(const run_result_table *table, uint64_t run_id) {
    if (table == NULL) return RUN_RESULT_SLOTS;
    for (uint32_t index = 0; index < RUN_RESULT_SLOTS; index++) {
        const run_result_slot *slot = &table->slots[index];
        if (slot->state != RUN_RESULT_SLOT_FREE && slot->run_id == run_id) return index;
    }
    return RUN_RESULT_SLOTS;
}

static uint8_t step_field(uint8_t state, uint8_t again) {
    if (state == RUN_RESULT_SLOT_SCANNING) {
        return (again & RUN_RESULT_AGAIN_SCAN) != 0u ? STEPS_SCAN_AGAIN : STEPS_SCAN;
    }
    return (again & RUN_RESULT_AGAIN_HARVEST) != 0u ? STEPS_HARVEST_AGAIN : STEPS_HARVEST;
}

uint32_t run_result_step_index(const run_result_table *table, uint64_t step_id, uint8_t state) {
    uint32_t index = run_result_index(table, steps_run(step_id));
    uint8_t field;
    if (index >= RUN_RESULT_SLOTS || table->slots[index].state != state) return RUN_RESULT_SLOTS;
    field = step_field(state, table->slots[index].again);
    return steps_is(step_id, field, field) ? index : RUN_RESULT_SLOTS;
}

uint32_t run_result_free_slot(const run_result_table *table) {
    if (table == NULL) return RUN_RESULT_SLOTS;
    for (uint32_t index = 0; index < RUN_RESULT_SLOTS; index++) {
        if (table->slots[index].state == RUN_RESULT_SLOT_FREE) return index;
    }
    return RUN_RESULT_SLOTS;
}

bool run_result_task_held(const run_result_table *table, uint64_t task_id) {
    for (uint32_t index = 0; index < RUN_RESULT_SLOTS; index++) {
        const run_result_slot *slot = &table->slots[index];
        if (slot->state != RUN_RESULT_SLOT_FREE && slot->task_id == task_id) return true;
    }
    return false;
}

uint32_t run_result_unplaced_index(const run_result_table *table, uint64_t step_id) {
    uint32_t index = run_result_index(table, steps_run(step_id));
    if (steps_is(step_id, STEPS_HARVEST_CLEAR, STEPS_HARVEST_CLEAR)) {
        return index < RUN_RESULT_SLOTS && table->slots[index].state == RUN_RESULT_SLOT_WAITING ? index : RUN_RESULT_SLOTS;
    }
    index = run_result_step_index(table, step_id, RUN_RESULT_SLOT_WAITING);
    return index < RUN_RESULT_SLOTS ? index : run_result_step_index(table, step_id, RUN_RESULT_SLOT_SCANNING);
}

bool run_result_waits(const run_result_slot *slot) {
    return slot->state == RUN_RESULT_SLOT_HELD || slot->state == RUN_RESULT_SLOT_QUEUED || slot->redo != 0u;
}

uint8_t run_result_left_after(const run_result_slot *slot, const clock_tick *tick) {
    if (slot->fresh != 0u) return slot->left_s;
    if (tick->missed >= slot->left_s) return 0;
    return core_at_most_u8(slot->left_s - tick->missed - 1u, slot->left_s);
}

clockwake_need run_result_need(const run_result_table *table) {
    clockwake_need need = {.seconds = 0, .data_time = false};
    if (table == NULL) return need;
    for (uint32_t index = 0; index < RUN_RESULT_SLOTS; index++) {
        const run_result_slot *slot = &table->slots[index];
        clockwake_need left = {.seconds = slot->fresh != 0u ? 1u : slot->left_s, .data_time = false};
        if (run_result_waits(slot)) need = clockwake_least(need, left);
    }
    return need;
}
