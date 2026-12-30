#include "systems/factory_crew/talk/catalog/crew_talk_catalog.h"

#include "lib/mod/clock/catalog/clock_catalog.h"

static const ev_entry *const crew_talk_entries[] = {
    &crew_talk_said_entry,
    &crew_talk_refused_entry,
    &crew_talk_given_entry,
    &crew_talk_answered_entry,
    &crew_wait_asked_entry,
    &crew_wait_over_entry,
    &crew_tool_called_entry,
    &clock_tick_entry,
    &clock_wake_entry,
};

static const ev_catalog *const crew_talk_libraries[] = {
    &clock_library,
};

const ev_catalog crew_talk_catalog = {
    .name = "crew.talk",
    .scope = CREW_TALK_SCOPE,
    .entries = crew_talk_entries,
    .entry_count = sizeof crew_talk_entries / sizeof crew_talk_entries[0],
    .libraries = crew_talk_libraries,
    .library_count = sizeof crew_talk_libraries / sizeof crew_talk_libraries[0],
};
