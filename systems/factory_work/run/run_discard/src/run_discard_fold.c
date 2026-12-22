#include <stdint.h>

#include "systems/factory_work/run/run_discard/src/run_discard_glue.h"

static void end_step(run_discard_table *table, uint64_t step_id, uint8_t why) {
    uint32_t index = run_discard_step_index(table, step_id);
    if (index < RUN_DISCARD_SLOTS) table->slots[index] = run_discard_after(&table->slots[index], why);
}

void run_discard_table_on_wanted(run_discard_table *table, const ev_head *head, const run_discard_wanted *event) {
    if (run_discard_refusal(table, event->run_id) != 0u) return;
    table->slots[run_discard_free_slot(table)] =
        (run_discard_slot){.run_id = event->run_id, .seq = head->seq, .state = RUN_DISCARD_WORKING};
}

void run_discard_table_on_done(run_discard_table *table, const ev_head *head, const run_discarded *event) {
    (void)head;
    for (uint32_t index = 0; index < RUN_DISCARD_SLOTS; index++) {
        run_discard_slot *slot = &table->slots[index];
        if (slot->run_id == event->run_id && slot->step >= RUN_DISCARD_STEPS) *slot = (run_discard_slot){0};
    }
}

void run_discard_table_on_exited(run_discard_table *table, const ev_head *head, const proc_exited *event) {
    (void)head;
    end_step(table, event->run_id, run_discard_verdict(event));
}

void run_discard_table_on_killed(run_discard_table *table, const ev_head *head, const proc_killed *event) {
    (void)head;
    end_step(table, event->run_id, RUN_WHY_ENDED);
}

void run_discard_table_on_timed_out(run_discard_table *table, const ev_head *head, const proc_timed_out *event) {
    (void)head;
    end_step(table, event->run_id, RUN_WHY_ENDED);
}

void run_discard_table_on_unknown(run_discard_table *table, const ev_head *head, const proc_unknown *event) {
    (void)head;
    end_step(table, event->run_id, RUN_WHY_ENDED);
}

void run_discard_table_on_start_refused(run_discard_table *table, const ev_head *head, const proc_start_refused *event) {
    (void)head;
    end_step(table, event->run_id, RUN_WHY_REFUSED);
}

void run_discard_table_on_refused(run_discard_table *table, const ev_head *head, const run_refused *event) {
    uint32_t index = run_discard_step_index(table, event->run_id);
    (void)head;
    end_step(table, event->run_id, RUN_WHY_REFUSED);
    if (index < RUN_DISCARD_SLOTS) table->slots[index].step = RUN_DISCARD_STEPS;
}

void run_discard_table_on_lost(run_discard_table *table, const ev_head *head, const run_lost *event) {
    uint32_t index = run_discard_step_index(table, event->run_id);
    (void)head;
    end_step(table, event->run_id, RUN_WHY_ENDED);
    if (index < RUN_DISCARD_SLOTS) table->slots[index].step = RUN_DISCARD_STEPS;
}
