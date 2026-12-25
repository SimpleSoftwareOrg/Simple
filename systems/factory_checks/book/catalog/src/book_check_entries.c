#include "systems/factory_checks/book/catalog/book_records.h"

static const ev_field book_known_fields[] = {
    {.name = "check", .scalar = EV_U64, .offset = offsetof(book_known, check), .count = 1},
    {.name = "version", .scalar = EV_U64, .offset = offsetof(book_known, version), .count = 1},
    {.name = "yes", .scalar = EV_U64, .offset = offsetof(book_known, yes), .count = 1},
    {.name = "instead", .scalar = EV_U64, .offset = offsetof(book_known, instead), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "proof", .scalar = EV_U8, .offset = offsetof(book_known, proof), .count = BOOK_DIGEST_BYTES},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(book_known, project), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "name_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(book_known, name_bytes), .count = 1,
     .bounded = true, .low = 1, .high = BOOK_NAME_MOST},
    {.name = "group", .scalar = EV_U8, .offset = offsetof(book_known, group), .count = 1,
     .bounded = true, .low = BOOK_GROUP_NOT_KNOWN, .high = BOOK_GROUP_INCIDENT},
    {.name = "kind", .scalar = EV_U8, .offset = offsetof(book_known, kind), .count = 1,
     .bounded = true, .low = BOOK_KIND_NOT_SAID, .high = BOOK_KIND_GATE},
    {.name = "state", .scalar = EV_U8, .offset = offsetof(book_known, state), .count = 1,
     .bounded = true, .low = BOOK_TRIAL, .high = BOOK_REMOVED},
    {.name = "yes_form", .scalar = EV_U8, .offset = offsetof(book_known, yes_form), .count = 1,
     .bounded = true, .low = BOOK_YES_NONE, .high = BOOK_YES_COMMIT},
    {.name = "later_2", .scalar = EV_U16, .offset = offsetof(book_known, later_2), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "later_4", .scalar = EV_U32, .offset = offsetof(book_known, later_4), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field book_counted_row_fields[] = {
    {.name = "check", .scalar = EV_U64, .offset = offsetof(book_counted_row, check), .count = 1},
    {.name = "version", .scalar = EV_U64, .offset = offsetof(book_counted_row, version), .count = 1},
    {.name = "cpu_ms", .scalar = EV_U64, .offset = offsetof(book_counted_row, cpu_ms), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "wait_ms", .scalar = EV_U64, .offset = offsetof(book_counted_row, wait_ms), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "runs", .scalar = EV_U32, .offset = offsetof(book_counted_row, runs), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "reds", .scalar = EV_U32, .offset = offsetof(book_counted_row, reds), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "catches", .scalar = EV_U32, .offset = offsetof(book_counted_row, catches), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "false_alarms", .scalar = EV_U32, .offset = offsetof(book_counted_row, false_alarms), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "unsteady", .scalar = EV_U32, .offset = offsetof(book_counted_row, unsteady), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "given_up", .scalar = EV_U32, .offset = offsetof(book_counted_row, given_up), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "left_out", .scalar = EV_U32, .offset = offsetof(book_counted_row, left_out), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "not_run", .scalar = EV_U32, .offset = offsetof(book_counted_row, not_run), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "wait_timed", .scalar = EV_U32, .offset = offsetof(book_counted_row, wait_timed), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "cpu_timed", .scalar = EV_U32, .offset = offsetof(book_counted_row, cpu_timed), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "began", .scalar = EV_U32, .offset = offsetof(book_counted_row, began), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "last", .scalar = EV_U32, .offset = offsetof(book_counted_row, last), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "corner", .scalar = EV_U16, .offset = offsetof(book_counted_row, corner), .count = 1,
     .bounded = true, .low = 1, .high = UINT16_MAX},
    {.name = "later_2", .scalar = EV_U16, .offset = offsetof(book_counted_row, later_2), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "later_4", .scalar = EV_U32, .offset = offsetof(book_counted_row, later_4), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field book_counted_fields[] = {
    {.name = "handed", .scalar = EV_U64, .offset = offsetof(book_counted, handed), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(book_counted, project), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "series", .scalar = EV_U32, .offset = offsetof(book_counted, series), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "first_day", .scalar = EV_U32, .offset = offsetof(book_counted, first_day), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "last_day", .scalar = EV_U32, .offset = offsetof(book_counted, last_day), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "rows", .scalar = EV_U16, .role = EV_TAIL_COUNT, .offset = offsetof(book_counted, rows), .count = 1,
     .bounded = true, .low = 1, .high = BOOK_ROWS_MOST},
    {.name = "part", .scalar = EV_U16, .offset = offsetof(book_counted, part), .count = 1,
     .bounded = true, .low = 1, .high = UINT16_MAX},
    {.name = "parts", .scalar = EV_U16, .offset = offsetof(book_counted, parts), .count = 1,
     .bounded = true, .low = 1, .high = UINT16_MAX},
    {.name = "later_2", .scalar = EV_U16, .offset = offsetof(book_counted, later_2), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field book_missed_fields[] = {
    {.name = "check", .scalar = EV_U64, .offset = offsetof(book_missed, check), .count = 1},
    {.name = "version", .scalar = EV_U64, .offset = offsetof(book_missed, version), .count = 1},
    {.name = "fault", .scalar = EV_U64, .offset = offsetof(book_missed, fault), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "tree", .scalar = EV_U8, .offset = offsetof(book_missed, tree), .count = BOOK_DIGEST_BYTES},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(book_missed, project), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "day", .scalar = EV_U32, .offset = offsetof(book_missed, day), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "corner", .scalar = EV_U16, .offset = offsetof(book_missed, corner), .count = 1,
     .bounded = true, .low = 0, .high = UINT16_MAX},
    {.name = "how", .scalar = EV_U8, .offset = offsetof(book_missed, how), .count = 1,
     .bounded = true, .low = BOOK_MISSED_LATER, .high = BOOK_MISSED_UNNAMED},
    {.name = "tree_form", .scalar = EV_U8, .offset = offsetof(book_missed, tree_form), .count = 1,
     .bounded = true, .low = BOOK_TREE_GIT, .high = BOOK_TREE_ROWS},
    {.name = "later_4", .scalar = EV_U32, .offset = offsetof(book_missed, later_4), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field book_corner_fields[] = {
    {.name = "project", .scalar = EV_U32, .offset = offsetof(book_corner, project), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "corner", .scalar = EV_U16, .offset = offsetof(book_corner, corner), .count = 1,
     .bounded = true, .low = BOOK_WHOLE_TREE, .high = UINT16_MAX},
    {.name = "path_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(book_corner, path_bytes), .count = 1,
     .bounded = true, .low = 1, .high = BOOK_PATH_MOST},
    {.name = "later_8", .scalar = EV_U64, .offset = offsetof(book_corner, later_8), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field book_gone_row_fields[] = {
    {.name = "check", .scalar = EV_U64, .offset = offsetof(book_gone_row, check), .count = 1},
    {.name = "went_to", .scalar = EV_U64, .offset = offsetof(book_gone_row, went_to), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "why", .scalar = EV_U8, .offset = offsetof(book_gone_row, why), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "later", .scalar = EV_U8, .offset = offsetof(book_gone_row, later), .count = 7,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field book_gone_fields[] = {
    {.name = "handed", .scalar = EV_U64, .offset = offsetof(book_gone, handed), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "yes", .scalar = EV_U64, .offset = offsetof(book_gone, yes), .count = 1},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(book_gone, project), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "rows", .scalar = EV_U16, .role = EV_TAIL_COUNT, .offset = offsetof(book_gone, rows), .count = 1,
     .bounded = true, .low = 1, .high = BOOK_GONE_MOST},
    {.name = "yes_form", .scalar = EV_U8, .offset = offsetof(book_gone, yes_form), .count = 1,
     .bounded = true, .low = BOOK_YES_NONE, .high = BOOK_YES_COMMIT},
    {.name = "later_1", .scalar = EV_U8, .offset = offsetof(book_gone, later_1), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

const ev_entry book_known_entry = {
    .name = "book.known", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(book_known),
    .fields = book_known_fields, .field_count = sizeof book_known_fields / sizeof book_known_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = BOOK_NAME_MOST};

const ev_entry book_counted_entry = {
    .name = "book.counted", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(book_counted),
    .fields = book_counted_fields, .field_count = sizeof book_counted_fields / sizeof book_counted_fields[0],
    .tail = EV_TAIL_RECORDS, .tail_max_bytes = BOOK_ROWS_MOST * sizeof(book_counted_row), .tail_record_bytes = sizeof(book_counted_row),
    .tail_fields = book_counted_row_fields, .tail_field_count = sizeof book_counted_row_fields / sizeof book_counted_row_fields[0]};

const ev_entry book_missed_entry = {
    .name = "book.missed", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(book_missed),
    .fields = book_missed_fields, .field_count = sizeof book_missed_fields / sizeof book_missed_fields[0]};

const ev_entry book_corner_entry = {
    .name = "book.corner", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(book_corner),
    .fields = book_corner_fields, .field_count = sizeof book_corner_fields / sizeof book_corner_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = BOOK_PATH_MOST};

const ev_entry book_gone_entry = {
    .name = "book.gone", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(book_gone),
    .fields = book_gone_fields, .field_count = sizeof book_gone_fields / sizeof book_gone_fields[0],
    .tail = EV_TAIL_RECORDS, .tail_max_bytes = BOOK_GONE_MOST * sizeof(book_gone_row), .tail_record_bytes = sizeof(book_gone_row),
    .tail_fields = book_gone_row_fields, .tail_field_count = sizeof book_gone_row_fields / sizeof book_gone_row_fields[0]};
