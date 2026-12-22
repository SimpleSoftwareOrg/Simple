#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/run_brief/src/run_brief_glue.h"

static run_brief_slot *working(run_brief_table *briefs, uint64_t run_id) {
    uint32_t index = run_brief_index(briefs, run_id);
    if (index >= RUN_BRIEF_SLOTS || briefs->slots[index].state != RUN_BRIEF_SLOT_WORKING) return NULL;
    return &briefs->slots[index];
}

void run_brief_table_on_wanted(run_brief_table *briefs, const ev_head *head, const run_brief_wanted *event) {
    uint32_t place;
    (void)head;
    if (run_brief_refusal(briefs, event) != 0u) {
        briefs->refused++;
        return;
    }
    place = run_brief_free_slot(briefs);
    briefs->claims++;
    briefs->slots[place] = run_brief_fresh(event, briefs->claims);
}

void run_brief_table_on_based(run_brief_table *briefs, const ev_head *head, const run_brief_based *event) {
    run_brief_slot *slot = working(briefs, event->run_id);
    (void)head;
    if (slot != NULL && slot->step == BRIEF_STEP_HEAD) memcpy(slot->base, event->base, RUN_BRIEF_HEX);
}

void run_brief_table_on_failed(run_brief_table *briefs, const ev_head *head, const run_brief_failed *event) {
    run_brief_slot *slot;
    (void)head;
    if (event->reason <= RUN_BRIEF_WHY_FULL) return;
    slot = working(briefs, event->run_id);
    if (slot == NULL) return;
    slot->state = RUN_BRIEF_SLOT_FAILED;
    slot->step = event->step;
    slot->why = event->reason;
}

void run_brief_table_on_stored(run_brief_table *briefs, const ev_head *head, const proc_output_stored *event) {
    uint32_t index = run_brief_step_index(briefs, event->run_id);
    run_brief_slot *slot;
    (void)head;
    if (index >= RUN_BRIEF_SLOTS || event->stream != PROC_STREAM_STDOUT || event->index != 0u) return;
    slot = &briefs->slots[index];
    if (slot->step == BRIEF_STEP_ISSUE) {
        memcpy(slot->card, event->hash, RUN_BRIEF_HASH_BYTES);
        slot->has = (slot->has | RUN_BRIEF_HAS_CARD) & UINT8_MAX;
    }
    if (slot->step == BRIEF_STEP_RULES) {
        memcpy(slot->rules, event->hash, RUN_BRIEF_HASH_BYTES);
        slot->has = (slot->has | RUN_BRIEF_HAS_RULES) & UINT8_MAX;
    }
}

void run_brief_table_on_exited(run_brief_table *briefs, const ev_head *head, const proc_exited *event) {
    uint32_t index = run_brief_step_index(briefs, event->run_id);
    run_brief_slot *slot;
    (void)head;
    if (index >= RUN_BRIEF_SLOTS) return;
    slot = &briefs->slots[index];
    if (run_brief_verdict(slot, event) != 0u) return;
    if (slot->step == BRIEF_STEP_PUT) return;
    slot->step = (slot->step + 1u) & UINT8_MAX;
}

void run_brief_table_on_ready(run_brief_table *briefs, const ev_head *head, const run_brief_ready *event) {
    run_brief_slot *slot = working(briefs, event->run_id);
    (void)head;
    if (slot != NULL) slot->state = RUN_BRIEF_SLOT_DONE;
}

void run_brief_table_on_blob(run_brief_table *briefs, const ev_head *head, const io_blob_stored *event) {
    uint32_t index = run_brief_step_index(briefs, event->stream);
    run_brief_slot *slot;
    (void)head;
    if (index >= RUN_BRIEF_SLOTS || event->outcome != IO_STORED_OK || event->source != IO_SOURCE_PARTS) return;
    slot = &briefs->slots[index];
    memcpy(slot->hash, event->hash, RUN_BRIEF_HASH_BYTES);
    slot->bytes = event->bytes & UINT32_MAX;
    slot->step = BRIEF_STEP_PUT;
}
