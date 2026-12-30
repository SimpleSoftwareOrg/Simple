#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/factory_work/run/run_pull/src/run_pull_glue.h"

static bool any_asking(const run_pull_table *table) {
    for (uint32_t index = 0; index < RUN_PULL_SLOTS; index++) {
        const run_pull_slot *slot = &table->slots[index];
        if (slot->used != 0u && slot->asking != 0u) return true;
    }
    return false;
}

bool run_pull_waiting(const run_pull_slot *slot) {
    if (slot == NULL || slot->used == 0u || slot->life_s == 0u) return false;
    return slot->seen.state != PULL_MERGED && slot->seen.state != PULL_CLOSED;
}

clockwake_need run_pull_need(const run_pull_table *table) {
    clockwake_need need = {.seconds = 0, .data_time = false};
    uint32_t least = 0;
    if (table == NULL || any_asking(table)) return need;
    for (uint32_t index = 0; index < RUN_PULL_SLOTS; index++) {
        const run_pull_slot *slot = &table->slots[index];
        uint32_t wait;
        if (!run_pull_waiting(slot)) continue;
        wait = slot->fresh_left == 0u && slot->left_s > 0u ? slot->left_s : 1u;
        if (least == 0u || wait < least) least = wait;
    }
    need.seconds = least;
    return need;
}

uint32_t run_pull_index(const run_pull_table *table, uint64_t run_id) {
    if (table == NULL) return RUN_PULL_SLOTS;
    for (uint32_t index = 0; index < RUN_PULL_SLOTS; index++) {
        const run_pull_slot *slot = &table->slots[index];
        if (slot->used != 0u && slot->run_id == run_id) return index;
    }
    return RUN_PULL_SLOTS;
}

static bool active_is(const run_pull_slot *slot, uint64_t step_id) {
    uint64_t base;
    if (slot == NULL || slot->used == 0u || slot->asking == 0u) return false;
    if (!steps_is(step_id, STEPS_PULL, STEPS_PULL)) return false;
    base = steps_run(step_id);
    return base != 0u && base == slot->step_run;
}

const run_pull_slot *run_pull_step_find(const run_pull_table *table, uint64_t step_id) {
    if (table == NULL) return NULL;
    for (uint32_t index = 0; index < RUN_PULL_SLOTS; index++) {
        const run_pull_slot *slot = &table->slots[index];
        if (active_is(slot, step_id)) return slot;
    }
    return NULL;
}

run_pull_slot *run_pull_step_slot(run_pull_table *table, uint64_t step_id) {
    if (table == NULL) return NULL;
    for (uint32_t index = 0; index < RUN_PULL_SLOTS; index++) {
        run_pull_slot *slot = &table->slots[index];
        if (active_is(slot, step_id)) return slot;
    }
    return NULL;
}

run_pull_slot *run_pull_due(run_pull_table *table) {
    if (table == NULL || any_asking(table)) return NULL;
    for (uint32_t index = 0; index < RUN_PULL_SLOTS; index++) {
        run_pull_slot *slot = &table->slots[index];
        if (run_pull_waiting(slot) && slot->left_s == 0u) return slot;
    }
    return NULL;
}

static uint32_t room_index(run_pull_table *table) {
    for (uint32_t index = 0; index < RUN_PULL_SLOTS; index++) {
        if (table->slots[index].used == 0u) return index;
    }
    for (uint32_t index = 0; index < RUN_PULL_SLOTS; index++) {
        if (!run_pull_waiting(&table->slots[index])) return index;
    }
    if (table->evicted < UINT32_MAX) table->evicted++;
    return 0u;
}

void run_pull_wait(run_pull_slot *slot, uint32_t left_s) {
    slot->left_s = left_s;
    slot->fresh_left = 1u;
}

run_pull_slot *run_pull_claim(run_pull_table *table, const run_published *event) {
    uint32_t index = run_pull_index(table, event->run_id);
    run_pull_slot *slot;
    if (index >= RUN_PULL_SLOTS) index = room_index(table);
    slot = &table->slots[index];
    *slot = (run_pull_slot){.run_id = event->run_id, .pull = event->pull, .life_s = RUN_PULL_LIFE_S, .used = 1u,
                            .fresh_life = 1u};
    run_pull_wait(slot, RUN_PULL_FIRST_S);
    if (table->claims < UINT64_MAX) table->claims++;
    return slot;
}

bool run_pull_exited_good(const proc_exited *event) {
    if (event == NULL) return false;
    if (event->term_kind != PROC_TERM_EXITED || event->exit_code != 0) return false;
    return event->stdout_chunks == 1u;
}

static bool ask_merge_soon(run_pull_slot *slot) {
    if (slot->seen.merge != PULL_MERGE_UNKNOWN) slot->unsure = 0;
    else if (slot->unsure <= RUN_PULL_UNSURE_MAX) slot->unsure++;
    return slot->unsure > 0u && slot->unsure <= RUN_PULL_UNSURE_MAX;
}

static uint32_t good_wait(run_pull_slot *slot) {
    bool soon = ask_merge_soon(slot);
    return soon || slot->seen.pending > 0u || slot->seen.total == 0u ? RUN_PULL_PENDING_S : RUN_PULL_SETTLED_S;
}

static uint32_t miss_wait(uint8_t misses) {
    static const uint32_t waits[] = {RUN_PULL_PENDING_S, RUN_PULL_PENDING_S, RUN_PULL_MISS2_S, RUN_PULL_MISS3_S};
    return misses < sizeof waits / sizeof waits[0] ? waits[misses] : RUN_PULL_SETTLED_S;
}

void run_pull_table_on_end(run_pull_table *table, uint64_t step_id, bool good) {
    run_pull_slot *slot = run_pull_step_slot(table, step_id);
    if (slot == NULL) return;
    if (good) {
        slot->misses = 0;
        run_pull_wait(slot, good_wait(slot));
    } else {
        if (slot->misses < RUN_PULL_MISSES_MAX) slot->misses++;
        run_pull_wait(slot, miss_wait(slot->misses));
    }
    slot->asking = 0u;
}
