#ifndef SYSTEMS_SCREENS_SYSTEM_SCREENS_ROWS_H
#define SYSTEMS_SCREENS_SYSTEM_SCREENS_ROWS_H

#include <stddef.h>

#include "lib/mod/call/call.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/declare.h"
#include "lib/mod/screenbook/screenbook.h"
#include "systems/screens/book/catalog/screens_catalog.h"
#include "systems/screens/book/screens_ask/screens_ask.h"
#include "systems/screens/book/screens_people/screens_people.h"
#include "systems/screens/foreign/screens_foreign.h"
#include "systems/screens/system/screens_states.h"
#include "systems/screens/system/screens_system.h"

static const declare_state screens_declare_initial = {
    .table = {.tools = screens_rows, .tool_count = SCREENS_TOOLS},
    .progress = {.own = {.system = SCREENS_SYSTEM_NUMBER, .slot = SCREENS_BOOK_SLOT}}};

static const ev_instance screens_book_instances[SCREENS_BOOK_INSTANCES] = {
    {.module = &screenbook_module, .state = SCREENS_LINKED ? &screens_memory.book : NULL, .state_bytes = sizeof(screenbook_state)},
    {.module = &screens_ask_module},
    {.module = &declare_module, .state = SCREENS_LINKED ? &screens_memory.declare : NULL, .initial = &screens_declare_initial,
     .state_bytes = sizeof(declare_state)},
    {.module = &call_9_module, .state = SCREENS_LINKED ? &screens_memory.call : NULL, .state_bytes = sizeof(call_state)},
};

static const ev_instance screens_shared[SCREENS_SHARED_INSTANCES] = {
    {.module = &screens_people_module, .state = SCREENS_LINKED ? &screens_memory.shared_people : NULL,
     .state_bytes = sizeof(screens_people_state)},
};

static const ev_subsystem screens_subsystems[] = {
    {.name = "book", .catalog = &screens_catalog, .instances = screens_book_instances, .instance_count = SCREENS_BOOK_INSTANCES},
};

static const ev_kind_ref screens_inputs[] = {{SCREENS_CLOCK_TICK, &clock_tick_entry}};

static const ev_kind_ref screens_outlets[] = {{SCREENS_CLOCK_WAKE, &clock_wake_entry}};

#endif
