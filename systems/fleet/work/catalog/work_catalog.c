#include "systems/fleet/work/catalog/work_catalog.h"

#include "lib/mod/nodework/catalog/nodework_catalog.h"

static const ev_entry *const work_entries[] = {
    &nodework_report_entry, &nodework_want_entry, &nodework_refused_entry, &nodework_beat_entry,
    &nodework_job_wanted_entry, &nodework_node_changed_entry, &nodework_look_entry, &nodework_placed_entry,
    &nodework_ended_entry, &nodework_not_started_entry, &nodework_job_dropped_entry,
};

static const ev_catalog *const work_libraries[] = {&nodework_library};

const ev_catalog fleet_work_catalog = {
    .name = "fleet.work",
    .scope = WORK_SCOPE,
    .entries = work_entries,
    .entry_count = sizeof work_entries / sizeof work_entries[0],
    .libraries = work_libraries,
    .library_count = sizeof work_libraries / sizeof work_libraries[0],
};
