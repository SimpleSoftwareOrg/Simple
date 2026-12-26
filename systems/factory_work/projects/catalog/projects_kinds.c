#include "systems/factory_work/projects/catalog/projects_kinds.h"

static const ev_entry *const projects_kinds_entries[] = {
    &project_set_entry,
    &project_held_entry,
};

static const ev_catalog *const projects_kinds_libraries[] = {
    &project_library,
};

const ev_catalog factory_projects_catalog = {
    .name = "factory.projects",
    .scope = PROJECTS_SCOPE,
    .entries = projects_kinds_entries,
    .entry_count = sizeof projects_kinds_entries / sizeof projects_kinds_entries[0],
    .libraries = projects_kinds_libraries,
    .library_count = sizeof projects_kinds_libraries / sizeof projects_kinds_libraries[0],
};
