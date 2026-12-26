#include <stddef.h>
#include <stdint.h>

#include "systems/access/work/access_view/src/access_view_glue.h"

static const rows_field access_view_people_fields[] = {
    {.name = "id", .shape = ACCESS_VIEW_SHAPE_PERSON, .key = ACCESS_VIEW_KEY_ID, .kind = ROWS_COLUMN_IDENTITY,
     .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Number"},
    {.name = "role", .shape = ACCESS_VIEW_SHAPE_PERSON, .key = ACCESS_VIEW_KEY_ROLE, .kind = ROWS_COLUMN_STATE,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Role"},
    {.name = "project", .shape = ACCESS_VIEW_SHAPE_PERSON_TEAM, .key = ACCESS_VIEW_KEY_PROJECT, .kind = ROWS_COLUMN_IDENTITY,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Project"},
    {.name = "since", .shape = ACCESS_VIEW_SHAPE_PERSON_TEAM, .key = ACCESS_VIEW_KEY_SINCE, .kind = ROWS_COLUMN_MOMENT,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Since"},
    {.name = "by", .shape = ACCESS_VIEW_SHAPE_PERSON_TEAM, .key = ACCESS_VIEW_KEY_BY, .kind = ROWS_COLUMN_NUMBER,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Taken in by"},
};

static const rows_list access_view_people_lists[] = {
    {.name = "teams", .shape = ACCESS_VIEW_SHAPE_PERSON_TEAM, .parent = ACCESS_VIEW_SHAPE_PERSON},
};

const rows_table access_view_people_table = {
    .columns = access_view_people_fields,
    .lists = access_view_people_lists,
    .shape = ACCESS_VIEW_SHAPE_PERSON,
    .column_count = sizeof access_view_people_fields / sizeof access_view_people_fields[0],
    .list_count = sizeof access_view_people_lists / sizeof access_view_people_lists[0],
};

static const rows_field access_view_teams_fields[] = {
    {.name = "id", .shape = ACCESS_VIEW_SHAPE_PROJECT, .key = ACCESS_VIEW_KEY_ID, .kind = ROWS_COLUMN_IDENTITY,
     .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Number"},
    {.name = "person", .shape = ACCESS_VIEW_SHAPE_PROJECT_PERSON, .key = ACCESS_VIEW_KEY_PERSON, .kind = ROWS_COLUMN_IDENTITY,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Person"},
    {.name = "since", .shape = ACCESS_VIEW_SHAPE_PROJECT_PERSON, .key = ACCESS_VIEW_KEY_SINCE, .kind = ROWS_COLUMN_MOMENT,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Since"},
    {.name = "by", .shape = ACCESS_VIEW_SHAPE_PROJECT_PERSON, .key = ACCESS_VIEW_KEY_BY, .kind = ROWS_COLUMN_NUMBER,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Taken in by"},
};

static const rows_list access_view_teams_lists[] = {
    {.name = "people", .shape = ACCESS_VIEW_SHAPE_PROJECT_PERSON, .parent = ACCESS_VIEW_SHAPE_PROJECT},
};

const rows_table access_view_teams_table = {
    .columns = access_view_teams_fields,
    .lists = access_view_teams_lists,
    .shape = ACCESS_VIEW_SHAPE_PROJECT,
    .column_count = sizeof access_view_teams_fields / sizeof access_view_teams_fields[0],
    .list_count = sizeof access_view_teams_lists / sizeof access_view_teams_lists[0],
};

static const rows_field access_view_invitations_fields[] = {
    {.name = "id", .shape = ACCESS_VIEW_SHAPE_INVITATION, .key = ACCESS_VIEW_KEY_ID, .kind = ROWS_COLUMN_IDENTITY,
     .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Number"},
    {.name = "by", .shape = ACCESS_VIEW_SHAPE_INVITATION, .key = ACCESS_VIEW_KEY_BY, .kind = ROWS_COLUMN_NUMBER,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Made by"},
    {.name = "until", .shape = ACCESS_VIEW_SHAPE_INVITATION, .key = ACCESS_VIEW_KEY_UNTIL, .kind = ROWS_COLUMN_MOMENT,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Good until"},
};

const rows_table access_view_invitations_table = {
    .columns = access_view_invitations_fields,
    .shape = ACCESS_VIEW_SHAPE_INVITATION,
    .column_count = sizeof access_view_invitations_fields / sizeof access_view_invitations_fields[0],
};

static const rows_field access_view_passkeys_fields[] = {
    {.name = "id", .shape = ACCESS_VIEW_SHAPE_PASSKEY, .key = ACCESS_VIEW_KEY_ID, .kind = ROWS_COLUMN_IDENTITY,
     .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Number"},
    {.name = "used", .shape = ACCESS_VIEW_SHAPE_PASSKEY, .key = ACCESS_VIEW_KEY_USED, .kind = ROWS_COLUMN_MOMENT,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Last used"},
};

const rows_table access_view_passkeys_table = {
    .columns = access_view_passkeys_fields,
    .shape = ACCESS_VIEW_SHAPE_PASSKEY,
    .column_count = sizeof access_view_passkeys_fields / sizeof access_view_passkeys_fields[0],
};

static const rows_field access_view_sessions_fields[] = {
    {.name = "id", .shape = ACCESS_VIEW_SHAPE_SESSION, .key = ACCESS_VIEW_KEY_ID, .kind = ROWS_COLUMN_IDENTITY,
     .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Number"},
    {.name = "kind", .shape = ACCESS_VIEW_SHAPE_SESSION, .key = ACCESS_VIEW_KEY_KIND, .kind = ROWS_COLUMN_STATE,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Where"},
    {.name = "passkey", .shape = ACCESS_VIEW_SHAPE_SESSION, .key = ACCESS_VIEW_KEY_NUMBER, .kind = ROWS_COLUMN_NUMBER,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Passkey"},
    {.name = "until", .shape = ACCESS_VIEW_SHAPE_SESSION, .key = ACCESS_VIEW_KEY_UNTIL, .kind = ROWS_COLUMN_MOMENT,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Good until"},
};

const rows_table access_view_sessions_table = {
    .columns = access_view_sessions_fields,
    .shape = ACCESS_VIEW_SHAPE_SESSION,
    .column_count = sizeof access_view_sessions_fields / sizeof access_view_sessions_fields[0],
};

static const rows_field access_view_acts_fields[] = {
    {.name = "id", .shape = ACCESS_VIEW_SHAPE_ACT, .key = ACCESS_VIEW_KEY_ID, .kind = ROWS_COLUMN_IDENTITY,
     .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Number"},
    {.name = "kind", .shape = ACCESS_VIEW_SHAPE_ACT, .key = ACCESS_VIEW_KEY_KIND, .kind = ROWS_COLUMN_WORDS,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "About"},
    {.name = "class", .shape = ACCESS_VIEW_SHAPE_ACT, .key = ACCESS_VIEW_KEY_CLASS, .kind = ROWS_COLUMN_STATE,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Asked by"},
    {.name = "by", .shape = ACCESS_VIEW_SHAPE_ACT, .key = ACCESS_VIEW_KEY_BY, .kind = ROWS_COLUMN_NUMBER,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Person"},
    {.name = "until", .shape = ACCESS_VIEW_SHAPE_ACT, .key = ACCESS_VIEW_KEY_UNTIL, .kind = ROWS_COLUMN_MOMENT,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Good until"},
    {.name = "text", .shape = ACCESS_VIEW_SHAPE_ACT, .key = ACCESS_VIEW_KEY_TEXT, .kind = ROWS_COLUMN_WORDS,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Text"},
    {.name = "page", .shape = ACCESS_VIEW_SHAPE_ACT, .key = ACCESS_VIEW_KEY_DO, .kind = ROWS_COLUMN_WORDS,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Page"},
    {.name = "agreed", .shape = ACCESS_VIEW_SHAPE_ACT, .key = ACCESS_VIEW_KEY_PERSON, .kind = ROWS_COLUMN_NUMBER,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Agreed by"},
};

const rows_table access_view_acts_table = {
    .columns = access_view_acts_fields,
    .shape = ACCESS_VIEW_SHAPE_ACT,
    .column_count = sizeof access_view_acts_fields / sizeof access_view_acts_fields[0],
};

static const rows_field access_view_keys_fields[] = {
    {.name = "id", .shape = ACCESS_VIEW_SHAPE_KEY, .key = ACCESS_VIEW_KEY_ID, .kind = ROWS_COLUMN_IDENTITY,
     .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Number"},
    {.name = "name", .shape = ACCESS_VIEW_SHAPE_KEY, .key = ACCESS_VIEW_KEY_NAME, .kind = ROWS_COLUMN_WORDS,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Name"},
    {.name = "version", .shape = ACCESS_VIEW_SHAPE_KEY, .key = ACCESS_VIEW_KEY_VERSION, .kind = ROWS_COLUMN_NUMBER,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Version"},
    {.name = "mark", .shape = ACCESS_VIEW_SHAPE_KEY, .key = ACCESS_VIEW_KEY_MARK, .kind = ROWS_COLUMN_WORDS,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Fingerprint"},
    {.name = "state", .shape = ACCESS_VIEW_SHAPE_KEY, .key = ACCESS_VIEW_KEY_STATE, .kind = ROWS_COLUMN_WORDS,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Do"},
    {.name = "changed", .shape = ACCESS_VIEW_SHAPE_KEY, .key = ACCESS_VIEW_KEY_SINCE, .kind = ROWS_COLUMN_MOMENT,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Changed"},
    {.name = "by", .shape = ACCESS_VIEW_SHAPE_KEY, .key = ACCESS_VIEW_KEY_BY, .kind = ROWS_COLUMN_NUMBER,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "By"},
    {.name = "place", .shape = ACCESS_VIEW_SHAPE_KEY_PLACE, .key = ACCESS_VIEW_KEY_PLACE, .kind = ROWS_COLUMN_NUMBER,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Place"},
    {.name = "used", .shape = ACCESS_VIEW_SHAPE_KEY_PLACE, .key = ACCESS_VIEW_KEY_USED, .kind = ROWS_COLUMN_MOMENT,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Last used"},
};

static const rows_list access_view_keys_lists[] = {
    {.name = "places", .shape = ACCESS_VIEW_SHAPE_KEY_PLACE, .parent = ACCESS_VIEW_SHAPE_KEY},
};

const rows_table access_view_keys_table = {
    .columns = access_view_keys_fields,
    .lists = access_view_keys_lists,
    .shape = ACCESS_VIEW_SHAPE_KEY,
    .column_count = sizeof access_view_keys_fields / sizeof access_view_keys_fields[0],
    .list_count = sizeof access_view_keys_lists / sizeof access_view_keys_lists[0],
};

static const rows_field access_view_openers_fields[] = {
    {.name = "id", .shape = ACCESS_VIEW_SHAPE_OPENER, .key = ACCESS_VIEW_KEY_ID, .kind = ROWS_COLUMN_IDENTITY,
     .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Number"},
    {.name = "kind", .shape = ACCESS_VIEW_SHAPE_OPENER, .key = ACCESS_VIEW_KEY_KIND, .kind = ROWS_COLUMN_STATE,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Kind"},
    {.name = "machine", .shape = ACCESS_VIEW_SHAPE_OPENER, .key = ACCESS_VIEW_KEY_MACHINE, .kind = ROWS_COLUMN_NUMBER,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Machine"},
    {.name = "added", .shape = ACCESS_VIEW_SHAPE_OPENER, .key = ACCESS_VIEW_KEY_SINCE, .kind = ROWS_COLUMN_MOMENT,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Added"},
    {.name = "by", .shape = ACCESS_VIEW_SHAPE_OPENER, .key = ACCESS_VIEW_KEY_BY, .kind = ROWS_COLUMN_NUMBER,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "By"},
};

const rows_table access_view_openers_table = {
    .columns = access_view_openers_fields,
    .shape = ACCESS_VIEW_SHAPE_OPENER,
    .column_count = sizeof access_view_openers_fields / sizeof access_view_openers_fields[0],
};

const rows_table *access_view_table_of(uint16_t tool) {
    switch (tool) {
    case ACCESS_TOOL_PEOPLE_LIST: return &access_view_people_table;
    case ACCESS_TOOL_TEAMS_LIST: return &access_view_teams_table;
    case ACCESS_TOOL_INVITATIONS_LIST: return &access_view_invitations_table;
    case ACCESS_TOOL_PASSKEYS_LIST: return &access_view_passkeys_table;
    case ACCESS_TOOL_SESSIONS_LIST: return &access_view_sessions_table;
    case ACCESS_TOOL_ACTS_LIST: return &access_view_acts_table;
    case ACCESS_TOOL_KEYS_LIST: return &access_view_keys_table;
    case ACCESS_TOOL_OPENERS_LIST: return &access_view_openers_table;
    default: return NULL;
    }
}
