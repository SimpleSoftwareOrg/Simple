#ifndef SYSTEMS_DEMO_TALLY_SYSTEM_TALLY_ROWS_H
#define SYSTEMS_DEMO_TALLY_SYSTEM_TALLY_ROWS_H

static const roll_state tally_roll_initial = {.label = {.len = 5, .text = "tally"}};

static const ev_instance tally_counts_instances[] = {
    {.module = &counter_module, .state = TALLY_LINKED ? &tally_memory.counter : NULL,
     .state_bytes = sizeof(counter_state)},
    {.module = &roll_module, .state = TALLY_LINKED ? &tally_memory.roll : NULL, .initial = &tally_roll_initial,
     .state_bytes = sizeof(roll_state)},
};

static const ev_subsystem tally_subsystems[] = {
    {.name = "counts", .catalog = &counts_catalog, .instances = tally_counts_instances,
     .instance_count = sizeof tally_counts_instances / sizeof tally_counts_instances[0]},
};

#endif
