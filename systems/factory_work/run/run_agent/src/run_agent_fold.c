#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/run_agent/src/run_agent_glue.h"

void run_agent_table_on_wanted(run_agent_table *agents, const ev_head *head, const run_container_wanted *event) {
    uint32_t index;
    run_agent_slot *slot;
    (void)head;
    if (run_agent_index(agents, event->run_id) < RUN_AGENT_SLOTS) return;
    index = run_agent_room(agents);
    if (index >= RUN_AGENT_SLOTS) return;
    slot = &agents->slots[index];
    if (slot->state == RUN_AGENT_SLOT_READING && agents->evicted < UINT32_MAX) agents->evicted++;
    memset(slot, 0, sizeof *slot);
    agents->claims++;
    slot->run_id = event->run_id;
    slot->task_id = event->task_id;
    slot->age = agents->claims;
    slot->state = RUN_AGENT_SLOT_READING;
    agent_begin(&slot->scan);
}

void run_agent_table_on_read(run_agent_table *agents, const ev_head *head, const run_agent_read *event, ev_bytes tail) {
    uint32_t index = run_agent_reading(agents, event->run_id);
    run_agent_slot *slot;
    (void)head;
    if (index >= RUN_AGENT_SLOTS) return;
    slot = &agents->slots[index];
    slot->tally = event->tally;
    slot->next_index = event->index < UINT32_MAX ? event->index + 1u : UINT32_MAX;
    if (tail.len == sizeof slot->scan && event->layout == RUN_AGENT_SCAN_LAYOUT) {
        memcpy(&slot->scan, tail.bytes, sizeof slot->scan);
    } else {
        agent_break(&slot->scan);
    }
}

void run_agent_table_on_ended(run_agent_table *agents, const ev_head *head, const run_agent_ended *event) {
    uint32_t index = run_agent_reading(agents, event->run_id);
    run_agent_slot *slot;
    (void)head;
    if (index >= RUN_AGENT_SLOTS) return;
    slot = &agents->slots[index];
    slot->state = RUN_AGENT_SLOT_ENDED;
    slot->outcome = event->outcome;
    slot->cause = event->cause;
    slot->tally = event->tally;
}

void run_agent_table_on_refused(run_agent_table *agents, const ev_head *head, const run_refused *event) {
    uint32_t index = run_agent_reading(agents, event->run_id);
    (void)head;
    if (index >= RUN_AGENT_SLOTS || event->reason == RUN_REFUSED_DUPLICATE) return;
    agents->slots[index].state = RUN_AGENT_SLOT_ENDED;
    agents->slots[index].outcome = RUN_AGENT_CRASHED;
    agents->slots[index].cause = RUN_AGENT_CAUSE_REFUSED;
}
