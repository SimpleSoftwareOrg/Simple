#include "systems/factory_work/task/catalog/task_catalog.h"

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/caller/catalog/caller_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"

static const ev_entry *const task_entries[] = {
    &call_asked_entry,
    &call_reply_entry,
    &declare_row_entry,
    &caller_ask_entry,
    &caller_known_entry,
    &caller_refused_entry,
    &clock_tick_entry,
    &clock_wake_entry,
};

static const ev_catalog *const task_libraries[] = {
    &call_library,
    &declare_library,
    &caller_library,
    &clock_library,
};

const ev_catalog factory_task_catalog = {
    .name = "factory.task",
    .scope = TASK_SCOPE,
    .entries = task_entries,
    .entry_count = sizeof task_entries / sizeof task_entries[0],
    .libraries = task_libraries,
    .library_count = sizeof task_libraries / sizeof task_libraries[0],
};
