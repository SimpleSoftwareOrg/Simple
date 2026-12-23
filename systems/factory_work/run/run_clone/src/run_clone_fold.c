#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/run_clone/src/run_clone_glue.h"

static run_clone_slot *working(run_clone_table *clones, uint64_t run_id) {
    uint32_t index = run_clone_index(clones, run_id);
    if (index >= RUN_CLONE_SLOTS || clones->slots[index].state != RUN_CLONE_SLOT_WORKING) return NULL;
    return &clones->slots[index];
}

static void free_follow(run_clone_table *clones, uint64_t run_id) {
    uint32_t index = run_clone_follow_index(clones, run_id);
    if (index < RUN_CLONE_SLOTS) memset(&clones->follows[index], 0, sizeof clones->follows[index]);
}

void run_clone_table_on_wanted(run_clone_table *clones, const ev_head *head, const run_clone_wanted *event) {
    uint32_t room;
    (void)head;
    if (run_clone_refusal(clones, event) != 0u) {
        clones->refused++;
        return;
    }
    room = run_clone_room(clones);
    clones->claims++;
    clones->slots[room] = run_clone_fresh(event, clones->claims);
    if (run_clone_follow_index(clones, event->run_id) < RUN_CLONE_SLOTS) clones->slots[room].followed = 1u;
}

void run_clone_table_on_follows(run_clone_table *clones, const ev_head *head, const run_follows *event) {
    uint32_t room = run_clone_follow_room(clones, event->run_id);
    run_clone_follow *follow;
    (void)head;
    if (room >= RUN_CLONE_SLOTS) {
        if (event->run_id > clones->unplaced) clones->unplaced = event->run_id;
        return;
    }
    follow = &clones->follows[room];
    memset(follow, 0, sizeof *follow);
    follow->run_id = event->run_id;
    follow->patch_bytes = event->patch_bytes;
    memcpy(follow->patch, event->patch, RUN_FOLLOW_HASH_BYTES);
}

void run_clone_table_on_stored(run_clone_table *clones, const ev_head *head, const proc_output_stored *event) {
    uint32_t index = run_clone_step_index(clones, event->run_id);
    uint32_t follow_index;
    run_clone_follow *follow;
    (void)head;
    if (index >= RUN_CLONE_SLOTS || clones->slots[index].step != CLONE_STEP_DIFF) return;
    if (event->stream != PROC_STREAM_STDOUT) return;
    follow_index = run_clone_follow_index(clones, clones->slots[index].run_id);
    if (follow_index >= RUN_CLONE_SLOTS) return;
    follow = &clones->follows[follow_index];
    if (follow->pieces < UINT8_MAX) follow->pieces++;
    if (event->index == 0u) follow->same = memcmp(event->hash, follow->patch, RUN_FOLLOW_HASH_BYTES) == 0 ? 1u : 0u;
}

void run_clone_table_on_based(run_clone_table *clones, const ev_head *head, const run_clone_based *event) {
    run_clone_slot *slot = working(clones, event->run_id);
    (void)head;
    if (slot != NULL) memcpy(slot->base, event->base, RUN_CLONE_HEX);
}

void run_clone_table_on_sized(run_clone_table *clones, const ev_head *head, const run_clone_sized *event) {
    run_clone_slot *slot = working(clones, event->run_id);
    (void)head;
    if (slot == NULL) return;
    slot->size_bytes = event->bytes;
    slot->sized = 1;
}

void run_clone_table_on_failed(run_clone_table *clones, const ev_head *head, const run_clone_failed *event) {
    run_clone_slot *slot;
    (void)head;
    if (event->reason <= RUN_CLONE_WHY_FULL) {
        if (event->reason != RUN_CLONE_WHY_TAKEN && run_clone_index(clones, event->run_id) >= RUN_CLONE_SLOTS) {
            free_follow(clones, event->run_id);
        }
        return;
    }
    slot = working(clones, event->run_id);
    if (slot == NULL) return;
    slot->state = RUN_CLONE_SLOT_FAILED;
    slot->step = event->step;
    slot->why = event->reason;
    free_follow(clones, event->run_id);
}

void run_clone_table_on_brief_failed(run_clone_table *clones, const ev_head *head, const run_brief_failed *event) {
    (void)head;
    if (event->reason == RUN_BRIEF_WHY_TAKEN) return;
    if (event->reason <= RUN_BRIEF_WHY_FULL && run_clone_index(clones, event->run_id) < RUN_CLONE_SLOTS) return;
    free_follow(clones, event->run_id);
}

static void advance_after_gate(run_clone_table *clones, run_clone_slot *slot) {
    uint32_t follow_index = run_clone_follow_index(clones, slot->run_id);
    const run_clone_follow *follow = follow_index < RUN_CLONE_SLOTS ? &clones->follows[follow_index] : NULL;
    if (slot->step == CLONE_STEP_GATE && slot->followed != 0u) {
        slot->step = CLONE_STEP_APPLY;
        return;
    }
    if (slot->step == CLONE_STEP_APPLY) {
        slot->step = CLONE_STEP_DIFF;
        return;
    }
    if (slot->step == CLONE_STEP_DIFF && run_clone_diff_verdict(follow) != 0u) return;
    slot->state = RUN_CLONE_SLOT_DONE;
    free_follow(clones, slot->run_id);
}

void run_clone_table_on_exited(run_clone_table *clones, const ev_head *head, const proc_exited *event) {
    uint32_t index = run_clone_step_index(clones, event->run_id);
    run_clone_slot *slot;
    (void)head;
    if (index >= RUN_CLONE_SLOTS) return;
    slot = &clones->slots[index];
    if (run_clone_verdict(slot, event) != 0u) return;
    if (slot->step < CLONE_STEP_GATE) {
        slot->step++;
        return;
    }
    advance_after_gate(clones, slot);
}
