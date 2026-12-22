#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/run_said/src/run_said_glue.h"
#include "systems/factory_work/run/steps/steps.h"

static run_said_slot *slot_in(run_said_table *table, uint64_t run_id, uint8_t state) {
    uint32_t index = run_said_index(table, run_id, state);
    return index < RUN_SAID_SLOTS ? &table->slots[index] : NULL;
}

void run_said_table_on_started(run_said_table *table, const ev_head *head, const proc_started *event) {
    uint32_t place = run_said_place(table);
    (void)head;
    if (event->run_id == 0u || run_keep_is_helper(event->run_id) || steps_field(event->run_id) != 0u || place >= RUN_SAID_SLOTS) return;
    memset(&table->slots[place], 0, sizeof table->slots[place]);
    table->slots[place].run_id = event->run_id;
    table->slots[place].state = RUN_SAID_SLOT_RUNNING;
}

void run_said_table_on_stored(run_said_table *table, const ev_head *head, const proc_output_stored *event) {
    run_said_slot *slot = slot_in(table, event->run_id, RUN_SAID_SLOT_RUNNING);
    (void)head;
    if (slot == NULL || event->stream != PROC_STREAM_STDOUT) return;
    if (event->index != slot->chunks) {
        slot->broken = 1;
        return;
    }
    memcpy(slot->hashes[slot->chunks % SAID_CHUNKS_MAX], event->hash, SAID_HASH_BYTES);
    slot->chunks++;
}

static void end_run(run_said_table *table, uint64_t run_id) {
    run_said_slot *slot = slot_in(table, run_id, RUN_SAID_SLOT_RUNNING);
    if (slot != NULL) memset(slot, 0, sizeof *slot);
}

void run_said_table_on_exited(run_said_table *table, const ev_head *head, const proc_exited *event) {
    (void)head;
    end_run(table, event->run_id);
}

void run_said_table_on_killed(run_said_table *table, const ev_head *head, const proc_killed *event) {
    (void)head;
    end_run(table, event->run_id);
}

void run_said_table_on_timed_out(run_said_table *table, const ev_head *head, const proc_timed_out *event) {
    (void)head;
    end_run(table, event->run_id);
}

void run_said_table_on_unknown(run_said_table *table, const ev_head *head, const proc_unknown *event) {
    (void)head;
    end_run(table, event->run_id);
}

void run_said_table_on_lost(run_said_table *table, const ev_head *head, const run_lost *event) {
    (void)head;
    end_run(table, event->run_id);
}

void run_said_table_on_close(run_said_table *table, const ev_head *head, const io_blob_close *event) {
    uint32_t place = run_said_place(table);
    uint64_t run_id = steps_run(event->stream);
    (void)head;
    if (!steps_is(event->stream, STEPS_SAID, STEPS_SAID) || place >= RUN_SAID_SLOTS || run_said_find(table, run_id) < RUN_SAID_SLOTS) return;
    table->slots[place].run_id = run_id;
    table->slots[place].state = RUN_SAID_SLOT_STORING;
}

void run_said_table_on_blob(run_said_table *table, const ev_head *head, const io_blob_stored *event) {
    run_said_slot *slot = slot_in(table, steps_run(event->stream), RUN_SAID_SLOT_STORING);
    (void)head;
    if (slot == NULL || event->source != IO_SOURCE_PARTS || !steps_is(event->stream, STEPS_SAID, STEPS_SAID)) return;
    if (event->outcome == IO_STORED_OK) slot->state = RUN_SAID_SLOT_READING;
}

void run_said_table_on_ready(run_said_table *table, const ev_head *head, const run_said_ready *event) {
    uint32_t index = run_said_find(table, event->run_id);
    (void)head;
    if (index < RUN_SAID_SLOTS) memset(&table->slots[index], 0, sizeof table->slots[index]);
}
