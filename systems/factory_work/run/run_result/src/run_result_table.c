#include <stddef.h>
#include <stdint.h>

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
