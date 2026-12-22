#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/run_clone/src/run_clone_glue.h"

static run_clone_slot *working(run_clone_table *clones, uint64_t run_id) {
    uint32_t index = run_clone_index(clones, run_id);
    if (index >= RUN_CLONE_SLOTS || clones->slots[index].state != RUN_CLONE_SLOT_WORKING) return NULL;
    return &clones->slots[index];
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
    if (event->reason <= RUN_CLONE_WHY_FULL) return;
    slot = working(clones, event->run_id);
    if (slot == NULL) return;
    slot->state = RUN_CLONE_SLOT_FAILED;
    slot->step = event->step;
    slot->why = event->reason;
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
    slot->state = RUN_CLONE_SLOT_DONE;
}
