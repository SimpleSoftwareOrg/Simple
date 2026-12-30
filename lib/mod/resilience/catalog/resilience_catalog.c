#include "lib/mod/resilience/catalog/resilience_catalog.h"

static const ev_entry *const resilience_entries[] = {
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
};

const ev_catalog resilience_library = {
    .name = "resilience",
    .scope = EV_SCOPE_LIBRARY,
    .entries = resilience_entries,
    .entry_count = sizeof resilience_entries / sizeof resilience_entries[0],
};
