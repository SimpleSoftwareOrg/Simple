#include "systems/factory_crew/desk/catalog/crew_desk_catalog.h"

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"

static const ev_entry *const crew_desk_entries[] = {
    &crew_chat_opened_entry,
    &crew_chat_said_entry,
    &crew_chat_answer_wanted_entry,
    &crew_chat_answered_entry,
    &crew_chat_unanswered_entry,
    &crew_chat_packed_entry,
    &crew_chat_closed_entry,
    &call_asked_entry,
    &call_reply_entry,
    &declare_row_entry,
    &clock_tick_entry,
    &clock_wake_entry,
    &io_blob_part_entry,
    &io_blob_close_entry,
    &io_blob_stored_entry,
};

static const ev_catalog *const crew_desk_libraries[] = {
    &call_library,
    &declare_library,
    &clock_library,
    &io_library,
};

const ev_catalog crew_desk_catalog = {
    .name = "crew.desk",
    .scope = CREW_DESK_SCOPE,
    .entries = crew_desk_entries,
    .entry_count = sizeof crew_desk_entries / sizeof crew_desk_entries[0],
    .libraries = crew_desk_libraries,
    .library_count = sizeof crew_desk_libraries / sizeof crew_desk_libraries[0],
};
