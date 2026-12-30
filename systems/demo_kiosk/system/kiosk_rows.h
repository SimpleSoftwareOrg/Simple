#ifndef SYSTEMS_DEMO_KIOSK_SYSTEM_KIOSK_ROWS_H
#define SYSTEMS_DEMO_KIOSK_SYSTEM_KIOSK_ROWS_H

static const roll_state kiosk_roll_initial = {.label = {.len = 10, .text = "kiosk desk"}};

static const ev_instance kiosk_desk_instances[] = {
    {.module = &desk_module, .state = KIOSK_LINKED ? &kiosk_memory.desk : NULL, .state_bytes = sizeof(desk_state)},
    {.module = &roll_module, .state = KIOSK_LINKED ? &kiosk_memory.roll : NULL, .initial = &kiosk_roll_initial,
     .state_bytes = sizeof(roll_state)},
};

static const ev_subsystem kiosk_subsystems[] = {
    {.name = "desk", .catalog = &desk_catalog, .instances = kiosk_desk_instances,
     .instance_count = sizeof kiosk_desk_instances / sizeof kiosk_desk_instances[0]},
};

static const ev_kind_ref kiosk_inputs[] = {{DESK_ASK, &desk_ask_entry}};

static const ev_kind_ref kiosk_outlets[] = {{DESK_ANSWER, &desk_answer_entry}};

#endif
