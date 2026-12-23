#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/run_clone/run_clone.h"

bool run_clone_has_asked(const run_clone_slot *slot) {
    return slot->asked[0] != '\0';
}

bool run_clone_asked_ok(const run_clone_wanted *want) {
    for (uint32_t index = 0; index < RUN_CLONE_HEX; index++) {
        if (want->base[index] != '\0') return clone_hex_ok(want->base, RUN_CLONE_HEX);
    }
    return true;
}

run_clone_slot run_clone_fresh(const run_clone_wanted *want, uint64_t age) {
    run_clone_slot slot = {.run_id = want->run_id, .task_id = want->task_id, .age = age,
                           .wall_limit_ms = want->wall_limit_ms, .state = RUN_CLONE_SLOT_WORKING};
    memcpy(slot.asked, want->base, RUN_CLONE_HEX);
    return slot;
}

uint32_t run_clone_index(const run_clone_table *table, uint64_t run_id) {
    if (table == NULL) return RUN_CLONE_SLOTS;
    for (uint32_t index = 0; index < RUN_CLONE_SLOTS; index++) {
        const run_clone_slot *slot = &table->slots[index];
        if (slot->state != RUN_CLONE_SLOT_FREE && slot->run_id == run_id) return index;
    }
    return RUN_CLONE_SLOTS;
}

uint32_t run_clone_step_index(const run_clone_table *table, uint64_t step_id) {
    uint32_t index;
    if (!clone_is_step(step_id)) return RUN_CLONE_SLOTS;
    index = run_clone_index(table, clone_target_of(step_id));
    if (index >= RUN_CLONE_SLOTS || table->slots[index].state != RUN_CLONE_SLOT_WORKING) return RUN_CLONE_SLOTS;
    return table->slots[index].step == clone_step_of(step_id) ? index : RUN_CLONE_SLOTS;
}

uint32_t run_clone_room(const run_clone_table *table) {
    uint32_t best = RUN_CLONE_SLOTS;
    if (table == NULL) return RUN_CLONE_SLOTS;
    for (uint32_t index = 0; index < RUN_CLONE_SLOTS; index++) {
        const run_clone_slot *slot = &table->slots[index];
        if (slot->state == RUN_CLONE_SLOT_FREE) return index;
        if (slot->state == RUN_CLONE_SLOT_WORKING) continue;
        if (best == RUN_CLONE_SLOTS || slot->age < table->slots[best].age) best = index;
    }
    return best;
}

uint8_t run_clone_refusal(const run_clone_table *table, const run_clone_wanted *want) {
    if (!clone_run_id_ok(want->run_id) || !run_clone_asked_ok(want)) return RUN_CLONE_WHY_BAD;
    if (run_clone_index(table, want->run_id) < RUN_CLONE_SLOTS) return RUN_CLONE_WHY_TAKEN;
    if (run_clone_room(table) >= RUN_CLONE_SLOTS) return RUN_CLONE_WHY_FULL;
    if (want->run_id <= table->unplaced && run_clone_follow_index(table, want->run_id) >= RUN_CLONE_SLOTS) {
        return RUN_CLONE_WHY_FULL;
    }
    return 0;
}

uint32_t run_clone_follow_index(const run_clone_table *table, uint64_t run_id) {
    if (table == NULL || run_id == 0u) return RUN_CLONE_SLOTS;
    for (uint32_t index = 0; index < RUN_CLONE_SLOTS; index++) {
        if (table->follows[index].run_id == run_id) return index;
    }
    return RUN_CLONE_SLOTS;
}

uint32_t run_clone_follow_room(const run_clone_table *table, uint64_t run_id) {
    uint32_t existing = run_clone_follow_index(table, run_id);
    if (table == NULL || run_id == 0u) return RUN_CLONE_SLOTS;
    if (existing < RUN_CLONE_SLOTS) return existing;
    for (uint32_t index = 0; index < RUN_CLONE_SLOTS; index++) {
        if (table->follows[index].run_id == 0u) return index;
    }
    return RUN_CLONE_SLOTS;
}

static bool base_differs(const run_clone_slot *slot) {
    return run_clone_has_asked(slot) && memcmp(slot->asked, slot->base, RUN_CLONE_HEX) != 0;
}

uint8_t run_clone_verdict(const run_clone_slot *slot, const proc_exited *exited) {
    if (exited->term_kind != PROC_TERM_EXITED || exited->exit_code != 0) {
        return slot->step == CLONE_STEP_APPLY ? RUN_CLONE_WHY_DIFFERENT : RUN_CLONE_WHY_EXIT;
    }
    if (slot->step == CLONE_STEP_BASE && slot->base[0] == '\0') return RUN_CLONE_WHY_OUTPUT;
    if (slot->step == CLONE_STEP_BASE && base_differs(slot)) return RUN_CLONE_WHY_MISMATCH;
    if (slot->step == CLONE_STEP_SIZE && slot->sized == 0u) return RUN_CLONE_WHY_OUTPUT;
    return 0;
}

uint8_t run_clone_diff_verdict(const run_clone_follow *follow) {
    if (follow == NULL) return RUN_CLONE_WHY_DIFFERENT;
    if (follow->pieces > 1u) return RUN_CLONE_WHY_PIECES;
    if (follow->same == 0u) return RUN_CLONE_WHY_DIFFERENT;
    return 0;
}
