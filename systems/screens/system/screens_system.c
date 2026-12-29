#include "systems/screens/system/screens_system.h"

#include "lib/mod/call/call.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/declare.h"
#include "lib/mod/screenbook/screenbook.h"
#include "systems/screens/book/catalog/screens_catalog.h"
#include "systems/screens/book/screens_ask/screens_ask.h"
#include "systems/screens/book/screens_people/screens_people.h"
#include "systems/screens/foreign/screens_foreign.h"

static screens_people_state screens_people_shared_state;
static screenbook_state screens_book_state;
static declare_state screens_declare_state;
static call_state screens_call_state;

static const declare_state screens_declare_initial = {
    .table = {.tools = screens_rows, .tool_count = SCREENS_TOOLS},
    .progress = {.own = {.system = SCREENS_SYSTEM_NUMBER, .slot = SCREENS_BOOK_SLOT}}};

static const ev_instance screens_book_instances[SCREENS_BOOK_INSTANCES] = {
    {.module = &screenbook_module, .state = &screens_book_state, .state_bytes = sizeof screens_book_state},
    {.module = &screens_ask_module},
    {.module = &declare_module, .state = &screens_declare_state, .initial = &screens_declare_initial,
     .state_bytes = sizeof screens_declare_state},
    {.module = &call_9_module, .state = &screens_call_state, .state_bytes = sizeof screens_call_state},
};

static const ev_instance screens_shared[SCREENS_SHARED_INSTANCES] = {
    {.module = &screens_people_module, .state = &screens_people_shared_state, .state_bytes = sizeof screens_people_shared_state},
};

static const ev_subsystem screens_subsystems[] = {
    {.name = "book", .catalog = &screens_catalog, .instances = screens_book_instances, .instance_count = SCREENS_BOOK_INSTANCES},
};

static const ev_kind_ref screens_inputs[] = {{SCREENS_CLOCK_TICK, &clock_tick_entry}};

static const ev_kind_ref screens_outlets[] = {{SCREENS_CLOCK_WAKE, &clock_wake_entry}};

const ev_system screens_system = {
    .name = "screens",
    .subsystems = screens_subsystems,
    .subsystem_count = sizeof screens_subsystems / sizeof screens_subsystems[0],
    .foreign = &screens_foreign,
    .shared = screens_shared,
    .shared_count = SCREENS_SHARED_INSTANCES,
    .inputs = screens_inputs,
    .input_count = sizeof screens_inputs / sizeof screens_inputs[0],
    .outlets = screens_outlets,
    .outlet_count = sizeof screens_outlets / sizeof screens_outlets[0],
    .step_bytes = SCREENS_STEP_BYTES,
    .inbox_bytes = SCREENS_INBOX_BYTES,
    .inbox_inputs = SCREENS_INBOX_INPUTS,
};
