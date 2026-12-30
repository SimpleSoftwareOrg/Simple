#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/factory_work/run/run_keep/src/run_keep_internal.h"
#include "systems/factory_work/run/steps/steps.h"

bool run_keep_live(uint8_t state) {
    return state == RUN_STATE_REQUESTED || state == RUN_STATE_STARTED;
}

const run_slot *run_keep_find(const run_table *table, uint64_t run_id) {
    if (table == NULL) return NULL;
    for (uint32_t index = 0; index < RUN_KEEP_SLOTS; index++) {
        const run_slot *slot = &table->slots[index];
        if (slot->state != RUN_STATE_FREE && slot->run_id == run_id) return slot;
    }
    return NULL;
}

run_slot *run_keep_slot(run_table *table, uint64_t run_id) {
    for (uint32_t index = 0; index < RUN_KEEP_SLOTS; index++) {
        run_slot *slot = &table->slots[index];
        if (slot->state != RUN_STATE_FREE && slot->run_id == run_id) return slot;
    }
    return NULL;
}

uint32_t run_keep_left_after(uint32_t left_s, const clock_tick *tick) {
    if (tick->missed >= left_s) return 0u;
    return left_s - tick->missed - 1u;
}

uint32_t run_keep_deadline_s(uint32_t wall_limit_ms) {
    uint32_t wall_s = wall_limit_ms / RUN_KEEP_MS_PER_S;
    if (wall_limit_ms % RUN_KEEP_MS_PER_S != 0u) wall_s++;
    return wall_s + RUN_KEEP_MARGIN_S;
}

uint32_t run_keep_of_task(const run_table *table, uint64_t task_id, uint64_t *run_ids, uint32_t capacity) {
    uint32_t found = 0;
    if (table == NULL) return 0;
    for (uint32_t index = 0; index < RUN_KEEP_SLOTS; index++) {
        const run_slot *slot = &table->slots[index];
        if (slot->state == RUN_STATE_FREE || slot->task_id != task_id) continue;
        if (run_ids != NULL && found < capacity) run_ids[found] = slot->run_id;
        found++;
    }
    return found;
}

bool run_keep_last_output(const run_slot *slot, uint8_t stream, uint32_t *index) {
    if (slot == NULL || index == NULL) return false;
    if (stream < PROC_STREAM_STDOUT || stream > PROC_STREAM_STDERR) return false;
    if (slot->chunks[stream - 1u] == 0u) return false;
    *index = slot->last_index[stream - 1u];
    return true;
}

uint32_t run_keep_count(const run_table *table, uint8_t state) {
    if (table == NULL || state >= RUN_STATE_COUNT) return 0;
    return table->counts[state];
}

bool run_keep_reusable(const run_slot *slot) {
    return !run_keep_live(slot->state) && slot->unreported == 0u;
}

bool run_keep_has_room(const run_table *table) {
    for (uint32_t index = 0; index < RUN_KEEP_SLOTS; index++) {
        if (run_keep_reusable(&table->slots[index])) return true;
    }
    return false;
}

uint32_t run_keep_active(const run_table *table) {
    return run_keep_count(table, RUN_STATE_REQUESTED) + run_keep_count(table, RUN_STATE_STARTED);
}

static const uint64_t run_keep_helper_bit = ~(UINT64_MAX >> 1);

uint64_t run_keep_helper_id(uint64_t run_id) {
    return run_id | run_keep_helper_bit;
}

uint64_t run_keep_target_of(uint64_t run_id) {
    return run_id & ~run_keep_helper_bit;
}

bool run_keep_is_helper(uint64_t run_id) {
    return (run_id & run_keep_helper_bit) != 0u;
}

uint32_t run_keep_helpers(const run_table *table) {
    uint32_t found = 0;
    if (table == NULL) return 0;
    for (uint32_t index = 0; index < RUN_KEEP_SLOTS; index++) {
        const run_slot *slot = &table->slots[index];
        if (run_keep_live(slot->state) && run_keep_is_helper(slot->run_id)) found++;
    }
    return found;
}

static uint32_t slot_need(const run_slot *slot) {
    if (slot->unreported != 0u) return 1;
    if (!run_keep_live(slot->state)) return 0;
    return slot->fresh == 0u && slot->left_s > 0u ? slot->left_s : 1u;
}

enum { LOSS_OF_OTHER = 0, LOSS_OF_RUN, LOSS_OF_HELPER };

static uint8_t loss_class(uint64_t run_id) {
    if (run_keep_is_helper(run_id)) return LOSS_OF_HELPER;
    return steps_run(run_id) == 0u ? LOSS_OF_OTHER : LOSS_OF_RUN;
}

static bool lost_before(const run_slot *slot, const run_slot *other) {
    uint8_t first = loss_class(slot->run_id);
    uint8_t second = loss_class(other->run_id);
    if (first != second) return first < second;
    return slot->request_seq < other->request_seq;
}

const run_slot *run_keep_next_unreported(const run_table *table) {
    const run_slot *next = NULL;
    for (uint32_t index = 0; index < RUN_KEEP_SLOTS; index++) {
        const run_slot *slot = &table->slots[index];
        if (slot->unreported == 0u) continue;
        if (next == NULL || lost_before(slot, next)) next = slot;
    }
    return next;
}

clockwake_need run_keep_need(const run_table *table) {
    clockwake_need need = {.seconds = 0, .data_time = false};
    if (table == NULL) return need;
    for (uint32_t index = 0; index < RUN_KEEP_SLOTS; index++) {
        uint32_t wait = slot_need(&table->slots[index]);
        if (wait != 0u && (need.seconds == 0u || wait < need.seconds)) need.seconds = wait;
    }
    return need;
}
