#include "systems/screens/book/catalog/screens_catalog.h"

static const ev_entry *const screens_entries[] = {
    &screenbook_tried_entry, &screenbook_kept_entry, &screenbook_dropped_entry, &clock_tick_entry,
    &clock_wake_entry,       &call_asked_entry,      &call_reply_entry,         &declare_row_entry};

static const ev_catalog *const screens_libraries[] = {&screenbook_library, &clock_library, &call_library, &declare_library};

const ev_catalog screens_catalog = {
    .name = "screens.book",
    .scope = SCREENS_SCOPE,
    .entries = screens_entries,
    .entry_count = sizeof screens_entries / sizeof screens_entries[0],
    .libraries = screens_libraries,
    .library_count = sizeof screens_libraries / sizeof screens_libraries[0],
};
