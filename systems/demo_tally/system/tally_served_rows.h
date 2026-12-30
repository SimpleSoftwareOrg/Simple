#ifndef SYSTEMS_DEMO_TALLY_SYSTEM_TALLY_SERVED_ROWS_H
#define SYSTEMS_DEMO_TALLY_SYSTEM_TALLY_SERVED_ROWS_H

enum { TALLY_SERVED_SYSTEM_NUMBER = 2, TALLY_SERVED_COUNTS_SLOT = 1 };

static const roll_state tally_served_roll_initial = {.label = {.len = 5, .text = "tally"}};
static const declare_state tally_served_declare_initial = {
    .table = {.tools = counts_ask_rows, .tool_count = COUNTS_ASK_TOOLS},
    .progress = {.own = {.system = TALLY_SERVED_SYSTEM_NUMBER, .slot = TALLY_SERVED_COUNTS_SLOT}},
};

static const ev_instance tally_served_instances[] = {
    {.module = &counter_module, .state = TALLY_SERVED_LINKED ? &tally_served_memory.counter : NULL,
     .state_bytes = sizeof(counter_state)},
    {.module = &roll_module, .state = TALLY_SERVED_LINKED ? &tally_served_memory.roll : NULL, .initial = &tally_served_roll_initial,
     .state_bytes = sizeof(roll_state)},
    {.module = &call_2_module, .state = TALLY_SERVED_LINKED ? &tally_served_memory.call : NULL,
     .state_bytes = sizeof(call_state)},
    {.module = &declare_module, .state = TALLY_SERVED_LINKED ? &tally_served_memory.declare : NULL, .initial = &tally_served_declare_initial,
     .state_bytes = sizeof(declare_state)},
    {.module = &counts_ask_module},
    {.module = &counts_view_module},
    {.module = &counts_members_module, .state = TALLY_SERVED_LINKED ? &tally_served_memory.members : NULL,
     .state_bytes = sizeof(counts_members_state)},
};

static const ev_subsystem tally_served_subsystems[] = {
    {.name = "counts", .catalog = &counts_catalog, .instances = tally_served_instances,
     .instance_count = sizeof tally_served_instances / sizeof tally_served_instances[0]},
};

static const ev_kind_ref tally_served_inputs[] = {{COUNTS_CLOCK_TICK, &clock_tick_entry}};
static const ev_kind_ref tally_served_outlets[] = {{COUNTS_CLOCK_WAKE, &clock_wake_entry}};

#endif
