#include "systems/factory_faults/fault/catalog/fault_catalog.h"

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/caller/catalog/caller_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"

static const ev_entry *const fault_entries[] = {
    &fault_opened_entry,
    &fault_refused_entry,
    &fault_kinded_entry,
    &fault_answered_entry,
    &fault_proven_entry,
    &fault_excuse_wanted_entry,
    &fault_excused_entry,
    &fault_control_wanted_entry,
    &fault_sweep_wanted_entry,
    &fault_work_closed_entry,
    &fault_wish_lost_entry,
    &fault_excuse_lost_entry,
    &fault_work_undone_entry,
    &fault_closed_entry,
    &fault_opened_again_entry,
    &fault_guard_failed_entry,
    &call_asked_entry,
    &call_reply_entry,
    &declare_row_entry,
    &caller_ask_entry,
    &caller_known_entry,
    &caller_refused_entry,
    &clock_tick_entry,
    &clock_wake_entry,
    &io_blob_part_entry,
    &io_blob_close_entry,
    &io_blob_stored_entry,
};

static const ev_catalog *const fault_libraries[] = {
    &call_library,
    &declare_library,
    &caller_library,
    &clock_library,
    &io_library,
};

const ev_catalog fault_catalog = {
    .name = "faults.fault",
    .scope = FAULT_SCOPE,
    .entries = fault_entries,
    .entry_count = sizeof fault_entries / sizeof fault_entries[0],
    .libraries = fault_libraries,
    .library_count = sizeof fault_libraries / sizeof fault_libraries[0],
};
