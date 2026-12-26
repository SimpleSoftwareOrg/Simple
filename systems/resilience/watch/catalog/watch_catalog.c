#include "systems/resilience/watch/catalog/watch_catalog.h"

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/resilience/catalog/resilience_catalog.h"

static const ev_entry *const resilience_watch_entries[] = {
    &resilience_machine_seen_entry,
    &resilience_list_seen_entry,
    &resilience_copy_seen_entry,
    &resilience_tail_aside_entry,
    &resilience_act_unknown_entry,
    &resilience_event_aside_entry,
    &resilience_file_missing_entry,
    &resilience_files_seen_entry,
    &resilience_way_seen_entry,
    &resilience_outside_seen_entry,
    &resilience_restart_asked_entry,
    &resilience_machine_busy_entry,
    &resilience_hold_restart_entry,
    &resilience_empty_machine_entry,
    &resilience_restart_now_entry,
    &resilience_restart_done_entry,
    &resilience_hand_over_entry,
    &resilience_warned_entry,
    &resilience_over_entry,
    &clock_tick_entry,
    &clock_wake_entry,
};

static const ev_catalog *const resilience_watch_libraries[] = {&resilience_library, &clock_library};

const ev_catalog resilience_watch_catalog = {
    .name = "resilience.watch",
    .scope = RESILIENCE_WATCH_SCOPE,
    .entries = resilience_watch_entries,
    .entry_count = sizeof resilience_watch_entries / sizeof resilience_watch_entries[0],
    .libraries = resilience_watch_libraries,
    .library_count = sizeof resilience_watch_libraries / sizeof resilience_watch_libraries[0],
};
