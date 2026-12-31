#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "systems/factory_work/run/clone/clone.h"
#include "systems/factory_work/run/run_publish/run_publish.h"

run_publish_slot run_publish_fresh(const run_publish_wanted *want, uint64_t seq) {
    run_publish_slot slot = {.run_id = want->run_id, .seq = seq, .issue = want->issue,
                             .state = RUN_PUBLISH_SLOT_WORKING, .step = PUBLISH_STEP_MESSAGE};
    memcpy(slot.base, want->base, sizeof slot.base);
    memcpy(slot.patch, want->patch, sizeof slot.patch);
    return slot;
}

uint32_t run_publish_index(const run_publish_table *table, uint64_t run_id) {
    if (table == NULL) return RUN_PUBLISH_SLOTS;
    for (uint32_t index = 0; index < RUN_PUBLISH_SLOTS; index++) {
        const run_publish_slot *slot = &table->slots[index];
        if (slot->state == RUN_PUBLISH_SLOT_WORKING && slot->run_id == run_id) return index;
    }
    return RUN_PUBLISH_SLOTS;
}

bool run_publish_stores(uint8_t step) {
    return step == PUBLISH_STEP_MESSAGE || step == PUBLISH_STEP_REQUEST;
}

bool run_publish_compares(uint8_t step) {
    return step == PUBLISH_STEP_DIFF || step == PUBLISH_STEP_THERE;
}

bool run_publish_proves(uint8_t step) {
    return run_publish_compares(step) || step == PUBLISH_STEP_FETCHED;
}

static uint32_t index_of(const run_publish_table *table, uint64_t step_id) {
    if (table == NULL || !steps_is(step_id, STEPS_PUBLISH_FIRST, STEPS_PUBLISH_LAST)) return RUN_PUBLISH_SLOTS;
    for (uint32_t index = 0; index < RUN_PUBLISH_SLOTS; index++) {
        const run_publish_slot *slot = &table->slots[index];
        if (slot->state == RUN_PUBLISH_SLOT_WORKING && slot->seq == steps_run(step_id)) return index;
    }
    return RUN_PUBLISH_SLOTS;
}

uint32_t run_publish_asked_index(const run_publish_table *table, uint64_t step_id) {
    uint32_t index = index_of(table, step_id);
    if (index >= RUN_PUBLISH_SLOTS || run_publish_stores(table->slots[index].step)) return RUN_PUBLISH_SLOTS;
    return run_publish_stores(core_at_most_u8(steps_field(step_id) - STEPS_PUBLISH_FIRST, RUN_PUBLISH_LAST_STEP)) ? RUN_PUBLISH_SLOTS : index;
}

uint32_t run_publish_step_index(const run_publish_table *table, uint64_t step_id) {
    uint32_t index = index_of(table, step_id);
    if (index >= RUN_PUBLISH_SLOTS || run_publish_stores(table->slots[index].step)) return RUN_PUBLISH_SLOTS;
    return table->slots[index].step + STEPS_PUBLISH_FIRST == steps_field(step_id) ? index : RUN_PUBLISH_SLOTS;
}

uint32_t run_publish_store_index(const run_publish_table *table, uint64_t step_id) {
    uint32_t index = index_of(table, step_id);
    if (index >= RUN_PUBLISH_SLOTS || !run_publish_stores(table->slots[index].step)) return RUN_PUBLISH_SLOTS;
    return run_publish_stores(core_at_most_u8(steps_field(step_id) - STEPS_PUBLISH_FIRST, RUN_PUBLISH_LAST_STEP)) ? index : RUN_PUBLISH_SLOTS;
}

uint32_t run_publish_free_slot(const run_publish_table *table) {
    uint32_t best = RUN_PUBLISH_SLOTS;
    if (table == NULL) return RUN_PUBLISH_SLOTS;
    for (uint32_t index = 0; index < RUN_PUBLISH_SLOTS; index++) {
        const run_publish_slot *slot = &table->slots[index];
        if (slot->state == RUN_PUBLISH_SLOT_FREE) return index;
        if (slot->state == RUN_PUBLISH_SLOT_WORKING) continue;
        if (best == RUN_PUBLISH_SLOTS || slot->age < table->slots[best].age) best = index;
    }
    return best;
}

static bool want_ok(const run_publish_wanted *want) {
    if (steps_id(want->run_id, STEPS_PUBLISH_FIRST) == 0u || want->issue == 0u) return false;
    return want->patch_bytes != 0u && clone_hex_ok(want->base, sizeof want->base);
}

uint8_t run_publish_refusal(const run_publish_table *table, const run_publish_wanted *want) {
    if (!want_ok(want)) return RUN_WHY_BAD;
    if (run_publish_index(table, want->run_id) < RUN_PUBLISH_SLOTS) return RUN_WHY_TAKEN;
    if (run_publish_free_slot(table) >= RUN_PUBLISH_SLOTS) return RUN_WHY_FULL;
    return 0;
}

static bool reads_output(uint8_t step) {
    return step == PUBLISH_STEP_REF || step == PUBLISH_STEP_HEAD || step == PUBLISH_STEP_FIND || step == PUBLISH_STEP_MAKE;
}

static bool answer_ok(const run_publish_slot *slot) {
    if ((slot->has & RUN_PUBLISH_HAS_FOUND) == 0u) return false;
    return slot->step != PUBLISH_STEP_MAKE || slot->pull != 0u;
}

static uint8_t same_verdict(const run_publish_slot *slot, const proc_exited *exited) {
    if (exited->output_truncated != 0u) return RUN_WHY_OUTPUT;
    if (exited->stdout_chunks > 1u) return RUN_WHY_PIECES;
    if (exited->stdout_chunks == 1u && (slot->has & RUN_PUBLISH_HAS_FOUND) != 0u) return 0;
    return slot->step == PUBLISH_STEP_FETCHED ? RUN_WHY_BRANCH : RUN_WHY_DIFFERENT;
}

static uint8_t scan_verdict(const proc_exited *exited) {
    if (exited->term_kind != PROC_TERM_EXITED) return RUN_WHY_UNCHECKED;
    if (exited->exit_code == RUN_PUBLISH_SCAN_FOUND) return RUN_WHY_SECRET;
    return exited->exit_code == 0 ? 0u : RUN_WHY_UNCHECKED;
}

static uint8_t git_verdict(const run_publish_slot *slot, const proc_exited *exited) {
    if (exited->term_kind != PROC_TERM_EXITED || exited->exit_code != 0) return RUN_WHY_EXIT;
    if (run_publish_proves(slot->step)) return same_verdict(slot, exited);
    if (!reads_output(slot->step)) return 0;
    if (exited->output_truncated != 0u) return RUN_WHY_OUTPUT;
    if (slot->step == PUBLISH_STEP_REF && exited->stdout_chunks == 0u) return 0;
    return exited->stdout_chunks == 1u && answer_ok(slot) ? 0u : RUN_WHY_OUTPUT;
}

uint8_t run_publish_verdict(const run_publish_slot *slot, const proc_exited *exited) {
    return slot->step == PUBLISH_STEP_SCAN ? scan_verdict(exited) : git_verdict(slot, exited);
}

static uint8_t step_after(uint8_t step) {
    if (step == PUBLISH_STEP_HEAD) return PUBLISH_STEP_DIFF;
    if (step == PUBLISH_STEP_DIFF) return PUBLISH_STEP_PUSH;
    if (step == PUBLISH_STEP_MAKE || step > PUBLISH_STEP_SCAN) return RUN_PUBLISH_ENDED;
    return core_at_most_u8(step + 1u, PUBLISH_STEP_SCAN);
}

uint8_t run_publish_next(const run_publish_slot *slot) {
    if (slot->step == PUBLISH_STEP_SCAN) return PUBLISH_STEP_REF;
    if (slot->step == PUBLISH_STEP_COPY && slot->head[0] != 0) return PUBLISH_STEP_FETCH;
    if (slot->step == PUBLISH_STEP_THERE) return PUBLISH_STEP_FIND;
    if (slot->step == PUBLISH_STEP_FIND && slot->pull != 0u) return RUN_PUBLISH_ENDED;
    return step_after(slot->step);
}

uint8_t run_publish_flag(uint8_t step) {
    return step == PUBLISH_STEP_MESSAGE ? RUN_PUBLISH_HAS_MESSAGE : RUN_PUBLISH_HAS_REQUEST;
}
