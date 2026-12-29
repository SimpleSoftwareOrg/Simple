#include "lib/mod/screenbook/catalog/screenbook_catalog.h"

static const ev_field screenbook_tried_fields[] = {
    {.name = "standard", .scalar = EV_U64, .offset = offsetof(screenbook_tried, standard), .count = 1},
    {.name = "number", .scalar = EV_U32, .offset = offsetof(screenbook_tried, number), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "made_from", .scalar = EV_U32, .offset = offsetof(screenbook_tried, made_from), .count = 1},
    {.name = "whose", .scalar = EV_U32, .offset = offsetof(screenbook_tried, whose), .count = 1},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(screenbook_tried, person), .count = 1},
    {.name = "kind", .scalar = EV_U8, .offset = offsetof(screenbook_tried, kind), .count = 1,
     .bounded = true, .low = SCREENBOOK_BLOCK, .high = SCREENBOOK_KIND_MOST},
    {.name = "doer", .scalar = EV_U8, .offset = offsetof(screenbook_tried, doer), .count = 1,
     .bounded = true, .low = SCREENBOOK_BY_HAND, .high = SCREENBOOK_BY_AGENT},
    {.name = "name_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(screenbook_tried, name_bytes),
     .count = 1, .bounded = true, .low = 1, .high = SCREENBOOK_NAME_BYTES},
    {.name = "reason_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(screenbook_tried, reason_bytes),
     .count = 1, .bounded = true, .low = 0, .high = SCREENBOOK_REASON_BYTES},
    {.name = "text_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(screenbook_tried, text_bytes),
     .count = 1, .bounded = true, .low = 1, .high = SCREENBOOK_TEXT_BYTES},
};

static const ev_field screenbook_kept_fields[] = {
    {.name = "standard", .scalar = EV_U64, .offset = offsetof(screenbook_kept, standard), .count = 1},
    {.name = "number", .scalar = EV_U32, .offset = offsetof(screenbook_kept, number), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "seen", .scalar = EV_U32, .offset = offsetof(screenbook_kept, seen), .count = 1},
    {.name = "made_from", .scalar = EV_U32, .offset = offsetof(screenbook_kept, made_from), .count = 1},
    {.name = "whose", .scalar = EV_U32, .offset = offsetof(screenbook_kept, whose), .count = 1},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(screenbook_kept, person), .count = 1},
    {.name = "kind", .scalar = EV_U8, .offset = offsetof(screenbook_kept, kind), .count = 1,
     .bounded = true, .low = SCREENBOOK_BLOCK, .high = SCREENBOOK_KIND_MOST},
    {.name = "doer", .scalar = EV_U8, .offset = offsetof(screenbook_kept, doer), .count = 1,
     .bounded = true, .low = SCREENBOOK_BY_HAND, .high = SCREENBOOK_BY_AGENT},
    {.name = "how", .scalar = EV_U8, .offset = offsetof(screenbook_kept, how), .count = 1,
     .bounded = true, .low = SCREENBOOK_KEPT_TRY, .high = SCREENBOOK_KEPT_AGAIN},
    {.name = "spare_byte", .scalar = EV_U8, .offset = offsetof(screenbook_kept, spare_byte), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "name_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(screenbook_kept, name_bytes),
     .count = 1, .bounded = true, .low = 1, .high = SCREENBOOK_NAME_BYTES},
    {.name = "reason_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(screenbook_kept, reason_bytes),
     .count = 1, .bounded = true, .low = 0, .high = SCREENBOOK_REASON_BYTES},
    {.name = "text_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(screenbook_kept, text_bytes),
     .count = 1, .bounded = true, .low = 1, .high = SCREENBOOK_TEXT_BYTES},
    {.name = "spare_code", .scalar = EV_U16, .offset = offsetof(screenbook_kept, spare_code), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field screenbook_dropped_fields[] = {
    {.name = "number", .scalar = EV_U32, .offset = offsetof(screenbook_dropped, number), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "whose", .scalar = EV_U32, .offset = offsetof(screenbook_dropped, whose), .count = 1},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(screenbook_dropped, person), .count = 1},
    {.name = "kind", .scalar = EV_U8, .offset = offsetof(screenbook_dropped, kind), .count = 1,
     .bounded = true, .low = SCREENBOOK_BLOCK, .high = SCREENBOOK_KIND_MOST},
    {.name = "doer", .scalar = EV_U8, .offset = offsetof(screenbook_dropped, doer), .count = 1,
     .bounded = true, .low = SCREENBOOK_BY_HAND, .high = SCREENBOOK_BY_AGENT},
    {.name = "what", .scalar = EV_U8, .offset = offsetof(screenbook_dropped, what), .count = 1,
     .bounded = true, .low = SCREENBOOK_DROPPED_TRY, .high = SCREENBOOK_DROPPED_EARLIER},
    {.name = "spare_byte", .scalar = EV_U8, .offset = offsetof(screenbook_dropped, spare_byte), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "name_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(screenbook_dropped, name_bytes),
     .count = 1, .bounded = true, .low = 1, .high = SCREENBOOK_NAME_BYTES},
    {.name = "reason_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(screenbook_dropped, reason_bytes),
     .count = 1, .bounded = true, .low = 0, .high = SCREENBOOK_REASON_BYTES},
    {.name = "spare_number", .scalar = EV_U32, .offset = offsetof(screenbook_dropped, spare_number), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

const ev_entry screenbook_tried_entry = {
    .name = "screenbook.tried", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(screenbook_tried),
    .fields = screenbook_tried_fields, .field_count = sizeof screenbook_tried_fields / sizeof screenbook_tried_fields[0],
    .tail = EV_TAIL_TEXT,
    .tail_max_bytes = SCREENBOOK_NAME_BYTES + SCREENBOOK_REASON_BYTES + SCREENBOOK_TEXT_BYTES};

const ev_entry screenbook_kept_entry = {
    .name = "screenbook.kept", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(screenbook_kept),
    .fields = screenbook_kept_fields, .field_count = sizeof screenbook_kept_fields / sizeof screenbook_kept_fields[0],
    .tail = EV_TAIL_TEXT,
    .tail_max_bytes = SCREENBOOK_NAME_BYTES + SCREENBOOK_REASON_BYTES + SCREENBOOK_TEXT_BYTES};

const ev_entry screenbook_dropped_entry = {
    .name = "screenbook.dropped", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(screenbook_dropped),
    .fields = screenbook_dropped_fields, .field_count = sizeof screenbook_dropped_fields / sizeof screenbook_dropped_fields[0],
    .tail = EV_TAIL_TEXT,
    .tail_max_bytes = SCREENBOOK_NAME_BYTES + SCREENBOOK_REASON_BYTES};

static const ev_entry *const screenbook_entries[] = {
    &screenbook_tried_entry, &screenbook_kept_entry, &screenbook_dropped_entry};

const ev_catalog screenbook_library = {
    .name = "screenbook",
    .scope = EV_SCOPE_LIBRARY,
    .entries = screenbook_entries,
    .entry_count = sizeof screenbook_entries / sizeof screenbook_entries[0],
};
