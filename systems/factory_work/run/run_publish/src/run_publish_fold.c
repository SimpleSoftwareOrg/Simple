#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "systems/factory_work/run/run_publish/src/run_publish_glue.h"

static run_publish_slot *working(run_publish_table *table, uint64_t run_id) {
    uint32_t index = run_publish_index(table, run_id);
    return index < RUN_PUBLISH_SLOTS ? &table->slots[index] : NULL;
}

void run_publish_table_on_wanted(run_publish_table *table, const ev_head *head, const run_publish_wanted *event) {
    uint32_t place;
    if (run_publish_refusal(table, event) != 0u) {
        table->refused++;
        return;
    }
    place = run_publish_free_slot(table);
    table->claims++;
    table->slots[place] = run_publish_fresh(event, head->seq);
    table->slots[place].age = table->claims;
}

void run_publish_table_on_found(run_publish_table *table, const ev_head *head, const run_publish_found *event) {
    run_publish_slot *slot = working(table, event->run_id);
    (void)head;
    if (slot == NULL || slot->step != event->step) return;
    slot->has = (slot->has | RUN_PUBLISH_HAS_FOUND) & UINT8_MAX;
    if (run_publish_proves(slot->step)) return;
    if (slot->step == PUBLISH_STEP_FIND || slot->step == PUBLISH_STEP_MAKE) slot->pull = event->pull;
    else memcpy(slot->head, event->head, sizeof slot->head);
}

void run_publish_table_on_failed(run_publish_table *table, const ev_head *head, const run_publish_failed *event) {
    run_publish_slot *slot;
    (void)head;
    if (event->reason <= RUN_WHY_FULL) return;
    slot = working(table, event->run_id);
    if (slot == NULL) return;
    slot->state = RUN_PUBLISH_SLOT_FAILED;
    slot->step = event->step;
    slot->why = event->reason;
}

void run_publish_table_on_exited(run_publish_table *table, const ev_head *head, const proc_exited *event) {
    uint32_t index = run_publish_step_index(table, event->run_id);
    run_publish_slot *slot;
    uint8_t next;
    (void)head;
    if (index >= RUN_PUBLISH_SLOTS) return;
    slot = &table->slots[index];
    if (run_publish_verdict(slot, event) != 0u) return;
    next = run_publish_next(slot);
    if (next == RUN_PUBLISH_ENDED) return;
    slot->step = next;
    slot->has = RUN_PUBLISH_HAS_BOTH;
}

void run_publish_table_on_asked(run_publish_table *table, const ev_head *head, const run_wanted *event) {
    uint32_t index = run_publish_asked_index(table, event->run_id);
    (void)head;
    if (index < RUN_PUBLISH_SLOTS) {
        table->slots[index].step = core_at_most_u8(steps_field(event->run_id) - STEPS_PUBLISH_FIRST, RUN_PUBLISH_LAST_STEP);
    }
}

void run_publish_table_on_blob(run_publish_table *table, const ev_head *head, const io_blob_stored *event) {
    uint32_t index = run_publish_store_index(table, event->stream);
    run_publish_slot *slot;
    uint8_t step;
    (void)head;
    if (index >= RUN_PUBLISH_SLOTS || event->source != IO_SOURCE_PARTS || event->outcome != IO_STORED_OK) return;
    slot = &table->slots[index];
    step = core_at_most_u8(steps_field(event->stream) - STEPS_PUBLISH_FIRST, RUN_PUBLISH_LAST_STEP);
    memcpy(step == PUBLISH_STEP_MESSAGE ? slot->message : slot->request, event->hash, sizeof event->hash);
    slot->has = (slot->has | run_publish_flag(step)) & UINT8_MAX;
    if (slot->has == RUN_PUBLISH_HAS_BOTH) slot->step = PUBLISH_STEP_SCAN;
}

void run_publish_table_on_published(run_publish_table *table, const ev_head *head, const run_published *event) {
    run_publish_slot *slot = working(table, event->run_id);
    (void)head;
    if (slot != NULL) slot->state = RUN_PUBLISH_SLOT_DONE;
}
