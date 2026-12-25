#include "systems/factory_checks/book/catalog/book_records.h"

static const ev_field book_handed_fields[] = {
    {.name = "list", .scalar = EV_U8, .offset = offsetof(book_handed, list), .count = BOOK_DIGEST_BYTES},
    {.name = "commit", .scalar = EV_U8, .offset = offsetof(book_handed, commit), .count = BOOK_DIGEST_BYTES},
    {.name = "bytes", .scalar = EV_U64, .offset = offsetof(book_handed, bytes), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "made_us", .scalar = EV_U64, .offset = offsetof(book_handed, made_us), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "run", .scalar = EV_U64, .offset = offsetof(book_handed, run), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "lines", .scalar = EV_U32, .offset = offsetof(book_handed, lines), .count = 1,
     .bounded = true, .low = 0, .high = BOOK_LINES_MOST},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(book_handed, project), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(book_handed, person), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "series", .scalar = EV_U32, .offset = offsetof(book_handed, series), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "first_day", .scalar = EV_U32, .offset = offsetof(book_handed, first_day), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "last_day", .scalar = EV_U32, .offset = offsetof(book_handed, last_day), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "what", .scalar = EV_U8, .offset = offsetof(book_handed, what), .count = 1,
     .bounded = true, .low = BOOK_LIST_CHECKS, .high = BOOK_LIST_STAGE},
    {.name = "commit_form", .scalar = EV_U8, .offset = offsetof(book_handed, commit_form), .count = 1,
     .bounded = true, .low = BOOK_COMMIT_NONE, .high = BOOK_COMMIT_GIT_LONG},
    {.name = "piece", .scalar = EV_U16, .offset = offsetof(book_handed, piece), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "pieces", .scalar = EV_U16, .offset = offsetof(book_handed, pieces), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "later_2", .scalar = EV_U16, .offset = offsetof(book_handed, later_2), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field book_part_taken_fields[] = {
    {.name = "list", .scalar = EV_U8, .offset = offsetof(book_part_taken, list), .count = BOOK_DIGEST_BYTES},
    {.name = "handed", .scalar = EV_U64, .offset = offsetof(book_part_taken, handed), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "first", .scalar = EV_U32, .offset = offsetof(book_part_taken, first), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "lines", .scalar = EV_U32, .offset = offsetof(book_part_taken, lines), .count = 1,
     .bounded = true, .low = 1, .high = BOOK_ROWS_MOST},
    {.name = "part", .scalar = EV_U16, .offset = offsetof(book_part_taken, part), .count = 1,
     .bounded = true, .low = 1, .high = UINT16_MAX},
    {.name = "parts", .scalar = EV_U16, .offset = offsetof(book_part_taken, parts), .count = 1,
     .bounded = true, .low = 1, .high = UINT16_MAX},
    {.name = "what", .scalar = EV_U8, .offset = offsetof(book_part_taken, what), .count = 1,
     .bounded = true, .low = BOOK_LIST_CHECKS, .high = BOOK_LIST_STAGE},
    {.name = "later", .scalar = EV_U8, .offset = offsetof(book_part_taken, later), .count = 3,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field book_list_answered_fields[] = {
    {.name = "list", .scalar = EV_U8, .offset = offsetof(book_list_answered, list), .count = BOOK_DIGEST_BYTES},
    {.name = "handed", .scalar = EV_U64, .offset = offsetof(book_list_answered, handed), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "lines", .scalar = EV_U32, .offset = offsetof(book_list_answered, lines), .count = 1,
     .bounded = true, .low = 0, .high = BOOK_LINES_MOST},
    {.name = "taken", .scalar = EV_U32, .offset = offsetof(book_list_answered, taken), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "left_out", .scalar = EV_U32, .offset = offsetof(book_list_answered, left_out), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "bad_line", .scalar = EV_U32, .offset = offsetof(book_list_answered, bad_line), .count = 1,
     .bounded = true, .low = 0, .high = BOOK_LINES_MOST},
    {.name = "gone", .scalar = EV_U32, .offset = offsetof(book_list_answered, gone), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "what", .scalar = EV_U8, .offset = offsetof(book_list_answered, what), .count = 1,
     .bounded = true, .low = BOOK_LIST_CHECKS, .high = BOOK_LIST_STAGE},
    {.name = "result", .scalar = EV_U8, .offset = offsetof(book_list_answered, result), .count = 1,
     .bounded = true, .low = BOOK_LIST_TAKEN, .high = BOOK_LIST_REFUSED},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(book_list_answered, reason), .count = 1,
     .bounded = true, .low = BOOK_REASON_NONE, .high = BOOK_REASON_TO_COME},
    {.name = "later_1", .scalar = EV_U8, .offset = offsetof(book_list_answered, later_1), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

const ev_entry book_handed_entry = {
    .name = "book.handed", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(book_handed),
    .fields = book_handed_fields, .field_count = sizeof book_handed_fields / sizeof book_handed_fields[0]};

const ev_entry book_part_taken_entry = {
    .name = "book.part_taken", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(book_part_taken),
    .fields = book_part_taken_fields, .field_count = sizeof book_part_taken_fields / sizeof book_part_taken_fields[0]};

const ev_entry book_list_answered_entry = {
    .name = "book.list_answered", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(book_list_answered),
    .fields = book_list_answered_fields, .field_count = sizeof book_list_answered_fields / sizeof book_list_answered_fields[0]};
