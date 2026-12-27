#include "lib/mod/project/catalog/project_catalog.h"

static const ev_field project_set_fields[] = {
    {.name = "digest", .scalar = EV_U8, .offset = offsetof(project_set, digest), .count = PROJECT_DIGEST_BYTES},
    {.name = "question", .scalar = EV_U64, .offset = offsetof(project_set, question), .count = 1},
    {.name = "spare_long", .scalar = EV_U64, .offset = offsetof(project_set, spare_long), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(project_set, project), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "version", .scalar = EV_U32, .offset = offsetof(project_set, version), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "set_by", .scalar = EV_U32, .offset = offsetof(project_set, set_by), .count = 1},
    {.name = "spare_number", .scalar = EV_U32, .offset = offsetof(project_set, spare_number), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "name_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(project_set, name_bytes), .count = 1,
     .bounded = true, .low = 1, .high = PROJECT_NAME_MOST},
    {.name = "repository_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(project_set, repository_bytes), .count = 1,
     .bounded = true, .low = PROJECT_REPOSITORY_LEAST, .high = PROJECT_REPOSITORY_MOST},
    {.name = "branch_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(project_set, branch_bytes), .count = 1,
     .bounded = true, .low = 1, .high = PROJECT_BRANCH_MOST},
    {.name = "label_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(project_set, label_bytes), .count = 1,
     .bounded = true, .low = 1, .high = PROJECT_LABEL_MOST},
    {.name = "spare_text_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(project_set, spare_text_bytes), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "digest_form", .scalar = EV_U16, .offset = offsetof(project_set, digest_form), .count = 1,
     .bounded = true, .low = 1, .high = UINT16_MAX},
    {.name = "state", .scalar = EV_U8, .offset = offsetof(project_set, state), .count = 1,
     .bounded = true, .low = PROJECT_OPEN, .high = PROJECT_CLOSED},
    {.name = "starts", .scalar = EV_U8, .offset = offsetof(project_set, starts), .count = 1,
     .bounded = true, .low = PROJECT_STARTS_NOBODY, .high = PROJECT_STARTS_ITEMS},
    {.name = "release", .scalar = EV_U8, .offset = offsetof(project_set, release), .count = 1,
     .bounded = true, .low = PROJECT_RELEASE_NONE, .high = PROJECT_RELEASE_FACTORY},
    {.name = "forge", .scalar = EV_U8, .offset = offsetof(project_set, forge), .count = 1,
     .bounded = true, .low = PROJECT_FORGE_GITHUB, .high = PROJECT_FORGE_GITHUB},
};

static const ev_field project_held_fields[] = {
    {.name = "question", .scalar = EV_U64, .offset = offsetof(project_held, question), .count = 1},
    {.name = "reference", .scalar = EV_U64, .offset = offsetof(project_held, reference), .count = 1},
    {.name = "spare_long", .scalar = EV_U64, .offset = offsetof(project_held, spare_long), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(project_held, project), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(project_held, person), .count = 1},
    {.name = "spare_number", .scalar = EV_U32, .offset = offsetof(project_held, spare_number), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "note_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(project_held, note_bytes), .count = 1,
     .bounded = true, .low = 0, .high = PROJECT_NOTE_MOST},
    {.name = "spare_code", .scalar = EV_U16, .offset = offsetof(project_held, spare_code), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "act", .scalar = EV_U8, .offset = offsetof(project_held, act), .count = 1,
     .bounded = true, .low = PROJECT_HOLDS, .high = PROJECT_LIFTS},
    {.name = "holder", .scalar = EV_U8, .offset = offsetof(project_held, holder), .count = 1,
     .bounded = true, .low = PROJECT_BY_PERSON, .high = PROJECT_BY_LIMIT},
    {.name = "runs", .scalar = EV_U8, .offset = offsetof(project_held, runs), .count = 1,
     .bounded = true, .low = PROJECT_RUNS_NOT_SAID, .high = PROJECT_RUNS_STOP},
    {.name = "writer", .scalar = EV_U8, .offset = offsetof(project_held, writer), .count = 1,
     .bounded = true, .low = PROJECT_WRITER_NOT_SAID, .high = PROJECT_WRITER_PROGRAM},
    {.name = "spare_count", .scalar = EV_U32, .offset = offsetof(project_held, spare_count), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

const ev_entry project_set_entry = {
    .name = "project.set", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(project_set),
    .fields = project_set_fields, .field_count = sizeof project_set_fields / sizeof project_set_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = PROJECT_TAIL_MOST};

const ev_entry project_held_entry = {
    .name = "project.held", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(project_held),
    .fields = project_held_fields, .field_count = sizeof project_held_fields / sizeof project_held_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = PROJECT_TAIL_MOST};

static const ev_entry *const project_entries[] = {&project_set_entry, &project_held_entry};

const ev_catalog project_library = {
    .name = "project",
    .scope = EV_SCOPE_LIBRARY,
    .entries = project_entries,
    .entry_count = sizeof project_entries / sizeof project_entries[0],
};
