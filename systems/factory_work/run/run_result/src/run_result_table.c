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

uint32_t run_result_step_index(const run_result_table *table, uint64_t step_id, uint8_t state) {
    uint8_t field = state == RUN_RESULT_SLOT_SCANNING ? STEPS_SCAN : STEPS_HARVEST;
    uint32_t index;
    if (!steps_is(step_id, field, field)) return RUN_RESULT_SLOTS;
    index = run_result_index(table, steps_run(step_id));
    if (index >= RUN_RESULT_SLOTS || table->slots[index].state != state) return RUN_RESULT_SLOTS;
    return index;
}

uint32_t run_result_free_slot(const run_result_table *table) {
    if (table == NULL) return RUN_RESULT_SLOTS;
    for (uint32_t index = 0; index < RUN_RESULT_SLOTS; index++) {
        if (table->slots[index].state == RUN_RESULT_SLOT_FREE) return index;
    }
    return RUN_RESULT_SLOTS;
}
