#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/narrow.h"
#include "systems/factory_work/run/run_discard/run_discard.h"

const char *const run_discard_programs[RUN_DISCARD_STEPS] = {"rm-run", "rm-cache", "rm-brief", "rm-publish"};

uint32_t run_discard_free_slot(const run_discard_table *table) {
    if (table == NULL) return RUN_DISCARD_SLOTS;
    for (uint32_t index = 0; index < RUN_DISCARD_SLOTS; index++) {
        if (table->slots[index].state == RUN_DISCARD_FREE) return index;
    }
    return RUN_DISCARD_SLOTS;
}

static bool waits_for(const run_discard_slot *slot, uint64_t step_id) {
    if (slot->state != RUN_DISCARD_WORKING || slot->step >= RUN_DISCARD_STEPS) return false;
    return steps_id(slot->seq, core_at_most_u8(STEPS_DISCARD_FIRST + slot->step, STEPS_DISCARD_LAST)) == step_id;
}

uint32_t run_discard_step_index(const run_discard_table *table, uint64_t step_id) {
    if (table == NULL || !steps_is(step_id, STEPS_DISCARD_FIRST, STEPS_DISCARD_LAST)) return RUN_DISCARD_SLOTS;
    for (uint32_t index = 0; index < RUN_DISCARD_SLOTS; index++) {
        if (waits_for(&table->slots[index], step_id)) return index;
    }
    return RUN_DISCARD_SLOTS;
}

uint8_t run_discard_refusal(const run_discard_table *table, uint64_t run_id) {
    if (steps_id(run_id, STEPS_DISCARD_FIRST) == 0u) return RUN_WHY_BAD;
    if (table == NULL) return RUN_WHY_FULL;
    for (uint32_t index = 0; index < RUN_DISCARD_SLOTS; index++) {
        const run_discard_slot *slot = &table->slots[index];
        if (slot->state == RUN_DISCARD_WORKING && slot->run_id == run_id) return RUN_WHY_TAKEN;
    }
    return run_discard_free_slot(table) < RUN_DISCARD_SLOTS ? 0u : RUN_WHY_FULL;
}

uint8_t run_discard_verdict(const proc_exited *exited) {
    return exited->term_kind == PROC_TERM_EXITED && exited->exit_code == 0 ? 0u : RUN_WHY_EXIT;
}

run_discard_slot run_discard_after(const run_discard_slot *slot, uint8_t why) {
    run_discard_slot next = *slot;
    if (next.reason == 0u) next.reason = why;
    next.step++;
    return next;
}
