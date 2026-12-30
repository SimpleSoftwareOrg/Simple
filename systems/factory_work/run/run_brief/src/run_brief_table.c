#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "systems/factory_work/run/run_brief/run_brief.h"

run_brief_slot run_brief_fresh(const run_brief_wanted *want, uint64_t age) {
    run_brief_slot slot = {.run_id = want->run_id, .task_id = want->task_id, .age = age,
                           .wall_limit_ms = want->wall_limit_ms, .issue = want->issue,
                           .state = RUN_BRIEF_SLOT_WORKING, .step = BRIEF_STEP_ISSUE};
    return slot;
}

uint32_t run_brief_index(const run_brief_table *table, uint64_t run_id) {
    if (table == NULL) return RUN_BRIEF_SLOTS;
    for (uint32_t index = 0; index < RUN_BRIEF_SLOTS; index++) {
        const run_brief_slot *slot = &table->slots[index];
        if (slot->state != RUN_BRIEF_SLOT_FREE && slot->run_id == run_id) return index;
    }
    return RUN_BRIEF_SLOTS;
}

uint32_t run_brief_step_index(const run_brief_table *table, uint64_t step_id) {
    uint32_t index;
    if (!brief_is_step(step_id)) return RUN_BRIEF_SLOTS;
    index = run_brief_index(table, brief_target_of(step_id));
    if (index >= RUN_BRIEF_SLOTS || table->slots[index].state != RUN_BRIEF_SLOT_WORKING) return RUN_BRIEF_SLOTS;
    return table->slots[index].step == brief_step_of(step_id) ? index : RUN_BRIEF_SLOTS;
}

uint32_t run_brief_free_slot(const run_brief_table *table) {
    uint32_t best = RUN_BRIEF_SLOTS;
    if (table == NULL) return RUN_BRIEF_SLOTS;
    for (uint32_t index = 0; index < RUN_BRIEF_SLOTS; index++) {
        const run_brief_slot *slot = &table->slots[index];
        if (slot->state == RUN_BRIEF_SLOT_FREE) return index;
        if (slot->state == RUN_BRIEF_SLOT_WORKING) continue;
        if (best == RUN_BRIEF_SLOTS || slot->age < table->slots[best].age) best = index;
    }
    return best;
}

static uint32_t note_index(const run_brief_table *table, uint64_t run_id) {
    if (table == NULL) return RUN_BRIEF_NOTES;
    for (uint32_t index = 0; index < RUN_BRIEF_NOTES; index++) {
        if (table->notes[index].run_id == run_id) return index;
    }
    return RUN_BRIEF_NOTES;
}

const run_brief_note *run_brief_note_of(const run_brief_table *table, uint64_t run_id) {
    uint32_t index = run_id == 0u ? RUN_BRIEF_NOTES : note_index(table, run_id);
    return index < RUN_BRIEF_NOTES ? &table->notes[index] : NULL;
}

uint32_t run_brief_note_room(const run_brief_table *table, uint64_t run_id) {
    uint32_t index = note_index(table, run_id);
    if (run_id == 0u) return RUN_BRIEF_NOTES;
    return index < RUN_BRIEF_NOTES ? index : note_index(table, 0u);
}

uint8_t run_brief_next(const run_brief_slot *slot) {
    bool noted = (slot->has & RUN_BRIEF_HAS_NOTE) != 0u;
    if (slot->step == BRIEF_STEP_ISSUE) return noted ? BRIEF_STEP_RULES : BRIEF_STEP_HEAD;
    if (slot->step == BRIEF_STEP_STORE) return noted ? BRIEF_STEP_SCAN : BRIEF_STEP_PUT;
    if (slot->step == BRIEF_STEP_SCAN || slot->step == BRIEF_STEP_PUT) return BRIEF_STEP_PUT;
    return core_at_most_u8(slot->step + 1u, BRIEF_STEPS);
}

uint8_t run_brief_refusal(const run_brief_table *table, const run_brief_wanted *want) {
    if (!brief_run_id_ok(want->run_id) || want->issue == 0u) return RUN_BRIEF_WHY_BAD;
    if (run_brief_index(table, want->run_id) < RUN_BRIEF_SLOTS) return RUN_BRIEF_WHY_TAKEN;
    if (run_brief_free_slot(table) >= RUN_BRIEF_SLOTS) return RUN_BRIEF_WHY_FULL;
    if (want->run_id <= table->unplaced && run_brief_note_of(table, want->run_id) == NULL) return RUN_BRIEF_WHY_FULL;
    return 0;
}

static bool output_short(const run_brief_slot *slot, const proc_exited *exited, uint8_t flag) {
    return exited->stdout_chunks != 1u || exited->output_truncated != 0u || (slot->has & flag) == 0u;
}

static uint8_t scan_verdict(const proc_exited *exited) {
    if (exited->term_kind != PROC_TERM_EXITED) return RUN_BRIEF_WHY_UNCHECKED;
    if (exited->exit_code == 0) return 0;
    return exited->exit_code == RUN_BRIEF_SCAN_FOUND ? RUN_BRIEF_WHY_SECRET : RUN_BRIEF_WHY_UNCHECKED;
}

static uint8_t bad_exit(const run_brief_slot *slot, const proc_exited *exited) {
    bool no_file = exited->term_kind == PROC_TERM_EXITED && exited->exit_code == RUN_BRIEF_GIT_NO_FILE;
    return no_file && slot->step == BRIEF_STEP_RULES ? RUN_BRIEF_WHY_RULES : RUN_BRIEF_WHY_EXIT;
}

uint8_t run_brief_verdict(const run_brief_slot *slot, const proc_exited *exited) {
    if (slot->step == BRIEF_STEP_SCAN) return scan_verdict(exited);
    if (exited->term_kind != PROC_TERM_EXITED || exited->exit_code != 0) return bad_exit(slot, exited);
    if (slot->step == BRIEF_STEP_ISSUE && output_short(slot, exited, RUN_BRIEF_HAS_CARD)) return RUN_BRIEF_WHY_OUTPUT;
    if (slot->step == BRIEF_STEP_RULES && output_short(slot, exited, RUN_BRIEF_HAS_RULES)) return RUN_BRIEF_WHY_OUTPUT;
    if (slot->step == BRIEF_STEP_HEAD && slot->base[0] == '\0') return RUN_BRIEF_WHY_OUTPUT;
    return 0;
}
