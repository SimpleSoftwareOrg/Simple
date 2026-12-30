#include "lib/sim/landline/landline_app.h"

#include <stddef.h>

enum { STEP_BYTES = 16777216, INBOX_BYTES = 65536, INBOX_INPUTS = 2, MODULES = 3, GUEST_KINDS = 32 };

static const ev_entry *const entries[ORDER_APP_KINDS] = {
    &landing_brought_entry, &landing_offered_entry, &landing_agreed_entry, &landing_not_agreed_entry, &landing_wished_entry,
    &landing_answered_entry, &landing_joined_entry, &landing_held_entry, &landing_left_entry, &landing_fit_wanted_entry,
    &landing_run_over_entry, &landing_fitted_entry, &landing_check_named_entry, &landing_asked_entry, &landing_answer_came_entry,
    &landing_listed_entry, &landing_told_entry, &landing_dropped_entry, &landing_opened_entry, &landing_said_entry,
    &landing_landed_entry, &landing_moved_outside_entry, &landing_door_entry, &io_blob_part_entry, &io_blob_close_entry,
    &io_blob_stored_entry, &proc_start_wanted_entry, &proc_output_stored_entry, &proc_exited_entry, &proc_kill_wanted_entry,
    &proc_killed_entry, &proc_timed_out_entry, &proc_unknown_entry, &proc_start_refused_entry, &clock_tick_entry,
    &clock_wake_entry,
};

static const uint16_t intake_kinds[INTAKE_BIND_COUNT] = {
    ORDER_WORLD_BROUGHT, ORDER_WORLD_OFFERED, ORDER_WORLD_AGREED, ORDER_WORLD_NOT_AGREED, ORDER_WORLD_WISHED, ORDER_WORLD_ANSWERED,
    ORDER_WORLD_JOINED, ORDER_WORLD_HELD, ORDER_WORLD_LEFT, ORDER_WORLD_FIT_WANTED, ORDER_WORLD_FITTED, ORDER_WORLD_OPENED,
    ORDER_WORLD_SAID, ORDER_WORLD_LANDED, ORDER_WORLD_MOVED_OUTSIDE, ORDER_WORLD_DOOR, ORDER_WORLD_CLOCK_TICK, ORDER_WORLD_CLOCK_WAKE,
};

static const uint16_t hands_kinds[HANDS_BIND_COUNT] = {
    ORDER_WORLD_OFFERED, ORDER_WORLD_AGREED, ORDER_WORLD_ANSWERED, ORDER_WORLD_LEFT, ORDER_WORLD_ASKED, ORDER_WORLD_FIT_WANTED,
    ORDER_WORLD_OPENED, ORDER_WORLD_RUN_OVER, ORDER_WORLD_FITTED, ORDER_WORLD_SAID, ORDER_WORLD_BLOB_PART, ORDER_WORLD_BLOB_CLOSE,
    ORDER_WORLD_BLOB_STORED, ORDER_WORLD_START_WANTED, ORDER_WORLD_OUTPUT_STORED, ORDER_WORLD_EXITED, ORDER_WORLD_KILLED,
    ORDER_WORLD_TIMED_OUT, ORDER_WORLD_UNKNOWN, ORDER_WORLD_START_REFUSED, ORDER_WORLD_CLOCK_TICK, ORDER_WORLD_CLOCK_WAKE,
};

static const uint16_t order_kinds[ORDER_BIND_COUNT] = {
    ORDER_WORLD_OFFERED, ORDER_WORLD_WISHED, ORDER_WORLD_ANSWERED, ORDER_WORLD_JOINED, ORDER_WORLD_HELD, ORDER_WORLD_LEFT,
    ORDER_WORLD_FIT_WANTED, ORDER_WORLD_FITTED, ORDER_WORLD_CHECK_NAMED, ORDER_WORLD_ASKED, ORDER_WORLD_ANSWER_CAME, ORDER_WORLD_LISTED,
    ORDER_WORLD_TOLD, ORDER_WORLD_DROPPED, ORDER_WORLD_OPENED, ORDER_WORLD_SAID, ORDER_WORLD_LANDED, ORDER_WORLD_MOVED_OUTSIDE,
    ORDER_WORLD_DOOR, ORDER_WORLD_CLOCK_TICK, ORDER_WORLD_CLOCK_WAKE,
};

static const uint16_t input_kinds[] = {
    ORDER_WORLD_BROUGHT, ORDER_WORLD_AGREED, ORDER_WORLD_NOT_AGREED, ORDER_WORLD_WISHED, ORDER_WORLD_ANSWER_CAME, ORDER_WORLD_MOVED_OUTSIDE,
    ORDER_WORLD_BLOB_STORED, ORDER_WORLD_OUTPUT_STORED, ORDER_WORLD_EXITED, ORDER_WORLD_KILLED, ORDER_WORLD_TIMED_OUT, ORDER_WORLD_UNKNOWN,
    ORDER_WORLD_START_REFUSED, ORDER_WORLD_CLOCK_TICK,
};

static const uint16_t outlet_kinds[] = {
    ORDER_WORLD_OFFERED, ORDER_WORLD_ANSWERED, ORDER_WORLD_JOINED, ORDER_WORLD_HELD, ORDER_WORLD_LEFT, ORDER_WORLD_ASKED, ORDER_WORLD_TOLD,
    ORDER_WORLD_DROPPED, ORDER_WORLD_OPENED, ORDER_WORLD_SAID, ORDER_WORLD_LANDED, ORDER_WORLD_DOOR, ORDER_WORLD_LISTED,
    ORDER_WORLD_BLOB_PART, ORDER_WORLD_BLOB_CLOSE, ORDER_WORLD_START_WANTED, ORDER_WORLD_CLOCK_WAKE, ORDER_WORLD_RUN_OVER, ORDER_WORLD_FITTED,
    ORDER_WORLD_KILL_WANTED,
};

enum { INPUTS = sizeof input_kinds / sizeof input_kinds[0], OUTLETS = sizeof outlet_kinds / sizeof outlet_kinds[0] };

static const ev_catalog *const libraries[] = {&landing_library, &io_library, &proc_library, &clock_library};
static const ev_catalog catalog = {.name = "landing.line", .scope = EV_SCOPE_FIRST_SUBSYSTEM, .entries = entries, .entry_count = ORDER_APP_KINDS,
                                   .libraries = libraries, .library_count = 4};
static order_app_states states[2];
static ev_bind intake_binds[INTAKE_BIND_COUNT];
static ev_bind hands_binds[HANDS_BIND_COUNT];
static ev_bind order_binds[ORDER_BIND_COUNT];
static ev_kind_ref inputs[INPUTS];
static ev_kind_ref outlets[OUTLETS];
static ev_bind guest_binds[GUEST_KINDS];
static ev_instance instances[MODULES + 1] = {
    {.module = &intake_module, .state = &states[0].intake, .initial = &states[1].intake,
     .state_bytes = sizeof states[0].intake, .binds = intake_binds, .bind_count = INTAKE_BIND_COUNT},
    {.module = &hands_module, .state = &states[0].hands, .initial = &states[1].hands,
     .state_bytes = sizeof states[0].hands, .binds = hands_binds, .bind_count = HANDS_BIND_COUNT},
    {.module = &order_module, .state = &states[0].order, .initial = &states[1].order,
     .state_bytes = sizeof states[0].order, .binds = order_binds, .bind_count = ORDER_BIND_COUNT},
};
static ev_subsystem subsystem = {.name = "line", .catalog = &catalog, .instances = instances, .instance_count = MODULES};
static const ev_system landing = {.name = "landing", .subsystems = &subsystem, .subsystem_count = 1, .inputs = inputs, .input_count = INPUTS,
                                  .outlets = outlets, .outlet_count = OUTLETS, .step_bytes = STEP_BYTES, .inbox_bytes = INBOX_BYTES,
                                  .inbox_inputs = INBOX_INPUTS};
static const ev_system *const systems[] = {&landing};
static const ev_application whole = {.name = "landing", .systems = systems, .system_count = 1};

static void bind(ev_bind *binds, const uint16_t *kinds, uint16_t count) {
    for (uint16_t slot = 0; slot < count; slot++) binds[slot] = (ev_bind){.slot = slot, .kind = kinds[slot]};
}

static void refer(ev_kind_ref *refs, const uint16_t *kinds, uint16_t count) {
    for (uint16_t index = 0; index < count; index++) {
        refs[index] = (ev_kind_ref){.kind = kinds[index], .entry = entries[kinds[index] - ORDER_WORLD_BROUGHT]};
    }
}

void order_app_invite(const order_app_guest *guest) {
    if (guest->count > GUEST_KINDS) return;
    bind(guest_binds, guest->kinds, guest->count);
    instances[MODULES] = (ev_instance){.module = guest->module, .state = guest->state, .initial = guest->initial,
                                       .state_bytes = guest->module->state_bytes, .binds = guest_binds, .bind_count = guest->count};
    subsystem.instance_count = MODULES + 1;
}

const ev_application *order_app(const hands_projects *homes, const order_projects *projects) {
    bind(intake_binds, intake_kinds, INTAKE_BIND_COUNT);
    bind(hands_binds, hands_kinds, HANDS_BIND_COUNT);
    bind(order_binds, order_kinds, ORDER_BIND_COUNT);
    refer(inputs, input_kinds, INPUTS);
    refer(outlets, outlet_kinds, OUTLETS);
    states[1].hands.projects = *homes;
    states[1].order.projects = *projects;
    return &whole;
}

const order_app_states *order_app_now(void) {
    return &states[0];
}

const ev_entry *order_app_entry(uint16_t kind) {
    return kind < ORDER_WORLD_BROUGHT || kind >= ORDER_WORLD_KINDS ? NULL : entries[kind - ORDER_WORLD_BROUGHT];
}
