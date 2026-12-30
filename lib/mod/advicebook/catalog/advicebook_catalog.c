#include "lib/mod/advicebook/catalog/advicebook_catalog.h"

static const ev_field found_fields[] = {
    {.name = "figures.opens", .scalar = EV_U32, .offset = offsetof(advicebook_found, figures.opens), .count = 1},
    {.name = "figures.sessions", .scalar = EV_U32, .offset = offsetof(advicebook_found, figures.sessions), .count = 1},
    {.name = "figures.uses", .scalar = EV_U32, .offset = offsetof(advicebook_found, figures.uses), .count = 1},
    {.name = "figures.most_people_on_one_day", .scalar = EV_U32,
     .offset = offsetof(advicebook_found, figures.most_people_on_one_day), .count = 1,
     .bounded = true, .low = 0, .high = ADVICEBOOK_PEOPLE_MOST},
    {.name = "figures.first_day", .scalar = EV_U32, .offset = offsetof(advicebook_found, figures.first_day), .count = 1,
     .bounded = true, .low = 0, .high = ADVICEBOOK_DAY_LAST},
    {.name = "figures.last_day", .scalar = EV_U32, .offset = offsetof(advicebook_found, figures.last_day), .count = 1,
     .bounded = true, .low = 0, .high = ADVICEBOOK_DAY_LAST},
    {.name = "figures.days_used", .scalar = EV_U16, .offset = offsetof(advicebook_found, figures.days_used), .count = 1},
    {.name = "figures.screen_bytes", .scalar = EV_U16, .role = EV_TAIL_PART,
     .offset = offsetof(advicebook_found, figures.screen_bytes), .count = 1,
     .bounded = true, .low = 1, .high = ADVICEBOOK_NAME_MOST},
    {.name = "figures.element_bytes", .scalar = EV_U16, .role = EV_TAIL_PART,
     .offset = offsetof(advicebook_found, figures.element_bytes), .count = 1,
     .bounded = true, .low = 0, .high = ADVICEBOOK_NAME_MOST},
    {.name = "figures.sentence_bytes", .scalar = EV_U16, .role = EV_TAIL_PART,
     .offset = offsetof(advicebook_found, figures.sentence_bytes), .count = 1,
     .bounded = true, .low = 1, .high = ADVICEBOOK_TEXT_MOST},
    {.name = "figures.kind", .scalar = EV_U8, .offset = offsetof(advicebook_found, figures.kind), .count = 1,
     .bounded = true, .low = ADVICEBOOK_NOT_USED, .high = ADVICEBOOK_BROKEN_OFF},
    {.name = "figures.uses_known", .scalar = EV_U8, .offset = offsetof(advicebook_found, figures.uses_known), .count = 1,
     .bounded = true, .low = ADVICEBOOK_USES_COUNTED, .high = ADVICEBOOK_USES_ONLY_RARE},
    {.name = "figures.people_known", .scalar = EV_U8, .offset = offsetof(advicebook_found, figures.people_known), .count = 1,
     .bounded = true, .low = ADVICEBOOK_PEOPLE_COUNTED, .high = ADVICEBOOK_PEOPLE_NOT_COUNTED},
    {.name = "figures.spare_byte", .scalar = EV_U8, .offset = offsetof(advicebook_found, figures.spare_byte), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "figures.project", .scalar = EV_U32, .offset = offsetof(advicebook_found, figures.project), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "figures.version", .scalar = EV_U32, .offset = offsetof(advicebook_found, figures.version), .count = 1},
    {.name = "figures.spare_number", .scalar = EV_U32, .offset = offsetof(advicebook_found, figures.spare_number), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "figures.cases", .scalar = EV_U32, .offset = offsetof(advicebook_found, figures.cases), .count = 1},
    {.name = "figures.cases_of", .scalar = EV_U32, .offset = offsetof(advicebook_found, figures.cases_of), .count = 1},
    {.name = "figures.spare_whole", .scalar = EV_U64, .offset = offsetof(advicebook_found, figures.spare_whole), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field made_fields[] = {
    {.name = "number", .scalar = EV_U64, .offset = offsetof(advicebook_made, number), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "digest", .scalar = EV_U64, .offset = offsetof(advicebook_made, digest), .count = 1},
    {.name = "figures.opens", .scalar = EV_U32, .offset = offsetof(advicebook_made, figures.opens), .count = 1},
    {.name = "figures.sessions", .scalar = EV_U32, .offset = offsetof(advicebook_made, figures.sessions), .count = 1},
    {.name = "figures.uses", .scalar = EV_U32, .offset = offsetof(advicebook_made, figures.uses), .count = 1},
    {.name = "figures.most_people_on_one_day", .scalar = EV_U32,
     .offset = offsetof(advicebook_made, figures.most_people_on_one_day), .count = 1,
     .bounded = true, .low = 0, .high = ADVICEBOOK_PEOPLE_MOST},
    {.name = "figures.first_day", .scalar = EV_U32, .offset = offsetof(advicebook_made, figures.first_day), .count = 1,
     .bounded = true, .low = 0, .high = ADVICEBOOK_DAY_LAST},
    {.name = "figures.last_day", .scalar = EV_U32, .offset = offsetof(advicebook_made, figures.last_day), .count = 1,
     .bounded = true, .low = 0, .high = ADVICEBOOK_DAY_LAST},
    {.name = "figures.days_used", .scalar = EV_U16, .offset = offsetof(advicebook_made, figures.days_used), .count = 1},
    {.name = "figures.screen_bytes", .scalar = EV_U16, .role = EV_TAIL_PART,
     .offset = offsetof(advicebook_made, figures.screen_bytes), .count = 1,
     .bounded = true, .low = 1, .high = ADVICEBOOK_NAME_MOST},
    {.name = "figures.element_bytes", .scalar = EV_U16, .role = EV_TAIL_PART,
     .offset = offsetof(advicebook_made, figures.element_bytes), .count = 1,
     .bounded = true, .low = 0, .high = ADVICEBOOK_NAME_MOST},
    {.name = "figures.sentence_bytes", .scalar = EV_U16, .role = EV_TAIL_PART,
     .offset = offsetof(advicebook_made, figures.sentence_bytes), .count = 1,
     .bounded = true, .low = 1, .high = ADVICEBOOK_TEXT_MOST},
    {.name = "figures.kind", .scalar = EV_U8, .offset = offsetof(advicebook_made, figures.kind), .count = 1,
     .bounded = true, .low = ADVICEBOOK_NOT_USED, .high = ADVICEBOOK_BROKEN_OFF},
    {.name = "figures.uses_known", .scalar = EV_U8, .offset = offsetof(advicebook_made, figures.uses_known), .count = 1,
     .bounded = true, .low = ADVICEBOOK_USES_COUNTED, .high = ADVICEBOOK_USES_ONLY_RARE},
    {.name = "figures.people_known", .scalar = EV_U8, .offset = offsetof(advicebook_made, figures.people_known), .count = 1,
     .bounded = true, .low = ADVICEBOOK_PEOPLE_COUNTED, .high = ADVICEBOOK_PEOPLE_NOT_COUNTED},
    {.name = "figures.spare_byte", .scalar = EV_U8, .offset = offsetof(advicebook_made, figures.spare_byte), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "figures.project", .scalar = EV_U32, .offset = offsetof(advicebook_made, figures.project), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "figures.version", .scalar = EV_U32, .offset = offsetof(advicebook_made, figures.version), .count = 1},
    {.name = "figures.spare_number", .scalar = EV_U32, .offset = offsetof(advicebook_made, figures.spare_number), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "figures.cases", .scalar = EV_U32, .offset = offsetof(advicebook_made, figures.cases), .count = 1},
    {.name = "figures.cases_of", .scalar = EV_U32, .offset = offsetof(advicebook_made, figures.cases_of), .count = 1},
    {.name = "figures.spare_whole", .scalar = EV_U64, .offset = offsetof(advicebook_made, figures.spare_whole), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field answered_fields[] = {
    {.name = "number", .scalar = EV_U64, .offset = offsetof(advicebook_answered, number), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(advicebook_answered, person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "answer", .scalar = EV_U8, .offset = offsetof(advicebook_answered, answer), .count = 1,
     .bounded = true, .low = ADVICEBOOK_MAKE_A_REQUEST, .high = ADVICEBOOK_NOT_NOW},
    {.name = "spare_byte", .scalar = EV_U8, .offset = offsetof(advicebook_answered, spare_byte), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "spare_code", .scalar = EV_U16, .offset = offsetof(advicebook_answered, spare_code), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "spare_first", .scalar = EV_U64, .offset = offsetof(advicebook_answered, spare_first), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "spare_second", .scalar = EV_U64, .offset = offsetof(advicebook_answered, spare_second), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field gone_fields[] = {
    {.name = "number", .scalar = EV_U64, .offset = offsetof(advicebook_gone, number), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "why", .scalar = EV_U8, .offset = offsetof(advicebook_gone, why), .count = 1,
     .bounded = true, .low = ADVICEBOOK_ELEMENT_GONE, .high = ADVICEBOOK_USED_NOW},
    {.name = "spare_byte", .scalar = EV_U8, .offset = offsetof(advicebook_gone, spare_byte), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "spare_code", .scalar = EV_U16, .offset = offsetof(advicebook_gone, spare_code), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "spare_number", .scalar = EV_U32, .offset = offsetof(advicebook_gone, spare_number), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "spare_first", .scalar = EV_U64, .offset = offsetof(advicebook_gone, spare_first), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "spare_second", .scalar = EV_U64, .offset = offsetof(advicebook_gone, spare_second), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

const ev_entry advicebook_found_entry = {
    .name = "advicebook.found", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(advicebook_found),
    .fields = found_fields, .field_count = sizeof found_fields / sizeof found_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = ADVICEBOOK_TEXT_MOST};

const ev_entry advicebook_made_entry = {
    .name = "advicebook.made", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(advicebook_made),
    .fields = made_fields, .field_count = sizeof made_fields / sizeof made_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = ADVICEBOOK_TEXT_MOST};

const ev_entry advicebook_answered_entry = {
    .name = "advicebook.answered", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(advicebook_answered),
    .fields = answered_fields, .field_count = sizeof answered_fields / sizeof answered_fields[0]};

const ev_entry advicebook_gone_entry = {
    .name = "advicebook.gone", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(advicebook_gone),
    .fields = gone_fields, .field_count = sizeof gone_fields / sizeof gone_fields[0]};

static const ev_entry *const advicebook_entries[] = {&advicebook_found_entry, &advicebook_made_entry, &advicebook_answered_entry,
                                                     &advicebook_gone_entry};

const ev_catalog advicebook_library = {
    .name = "advicebook",
    .scope = EV_SCOPE_LIBRARY,
    .entries = advicebook_entries,
    .entry_count = sizeof advicebook_entries / sizeof advicebook_entries[0],
};
