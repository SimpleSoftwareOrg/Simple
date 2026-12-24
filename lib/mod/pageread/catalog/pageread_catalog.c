#include "lib/mod/pageread/catalog/pageread_catalog.h"

static const ev_field pageread_wanted_fields[] = {
    {.name = "request_num", .scalar = EV_U64, .offset = offsetof(pageread_wanted, request_num), .count = 1},
    {.name = "text_offset", .scalar = EV_U32, .offset = offsetof(pageread_wanted, text_offset), .count = 1},
    {.name = "text_len", .scalar = EV_U32, .offset = offsetof(pageread_wanted, text_len), .count = 1},
    {.name = "name_len", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(pageread_wanted, name_len),
     .count = 1, .bounded = true, .low = 0, .high = PAGEREAD_NAME_MOST},
    {.name = "host_len", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(pageread_wanted, host_len),
     .count = 1, .bounded = true, .low = 0, .high = PAGEREAD_HOST_MOST},
    {.name = "path_len", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(pageread_wanted, path_len),
     .count = 1, .bounded = true, .low = 0, .high = PAGEREAD_PATH_MOST},
    {.name = "mark_len", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(pageread_wanted, mark_len),
     .count = 1, .bounded = true, .low = 0, .high = PAGEREAD_NAME_MOST},
    {.name = "link_host_len", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(pageread_wanted, link_host_len),
     .count = 1, .bounded = true, .low = 0, .high = PAGEREAD_HOST_MOST},
    {.name = "link_path_len", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(pageread_wanted, link_path_len),
     .count = 1, .bounded = true, .low = 0, .high = PAGEREAD_PATH_MOST},
    {.name = "items_len", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(pageread_wanted, items_len),
     .count = 1, .bounded = true, .low = 0, .high = PAGEREAD_ITEMS_BYTES_MOST},
    {.name = "frames_len", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(pageread_wanted, frames_len),
     .count = 1, .bounded = true, .low = 0, .high = PAGEREAD_FRAMES_BYTES_MOST},
    {.name = "at_x", .scalar = EV_U16, .offset = offsetof(pageread_wanted, at_x), .count = 1},
    {.name = "at_y", .scalar = EV_U16, .offset = offsetof(pageread_wanted, at_y), .count = 1},
    {.name = "kind", .scalar = EV_U8, .offset = offsetof(pageread_wanted, kind), .count = 1,
     .bounded = true, .low = PAGEREAD_KIND_SCREEN, .high = PAGEREAD_KIND_CHECKED},
    {.name = "role", .scalar = EV_U8, .offset = offsetof(pageread_wanted, role), .count = 1},
    {.name = "mark_role", .scalar = EV_U8, .offset = offsetof(pageread_wanted, mark_role), .count = 1},
    {.name = "flags", .scalar = EV_U8, .offset = offsetof(pageread_wanted, flags), .count = 1,
     .bounded = true, .low = 0, .high = PAGEREAD_FLAG_AT | PAGEREAD_FLAG_FOCUSED | PAGEREAD_FLAG_START_PAGE},
    {.name = "text_hash", .scalar = EV_U8, .offset = offsetof(pageread_wanted, text_hash), .count = PAGEREAD_HASH_BYTES},
};

static const ev_field pageread_done_fields[] = {
    {.name = "request_num", .scalar = EV_U64, .offset = offsetof(pageread_done, request_num), .count = 1},
    {.name = "first_diff", .scalar = EV_U32, .offset = offsetof(pageread_done, first_diff), .count = 1},
    {.name = "point_x", .scalar = EV_U16, .offset = offsetof(pageread_done, point_x), .count = 1},
    {.name = "point_y", .scalar = EV_U16, .offset = offsetof(pageread_done, point_y), .count = 1},
    {.name = "outcome", .scalar = EV_U8, .offset = offsetof(pageread_done, outcome), .count = 1,
     .bounded = true, .low = PAGEREAD_YES, .high = PAGEREAD_UNFOCUSED},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(pageread_done, reserved), .count = 7},
    {.name = "box_left", .scalar = EV_I32, .offset = offsetof(pageread_done, box_left), .count = 1},
    {.name = "box_top", .scalar = EV_I32, .offset = offsetof(pageread_done, box_top), .count = 1},
    {.name = "box_width", .scalar = EV_I32, .offset = offsetof(pageread_done, box_width), .count = 1},
    {.name = "box_height", .scalar = EV_I32, .offset = offsetof(pageread_done, box_height), .count = 1},
};

static const ev_field pageread_cancel_fields[] = {
    {.name = "cancel_num", .scalar = EV_U64, .offset = offsetof(pageread_cancel, cancel_num), .count = 1},
};

const ev_entry pageread_wanted_entry = {
    .name = "pageread.wanted", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(pageread_wanted), .fields = pageread_wanted_fields,
    .field_count = sizeof pageread_wanted_fields / sizeof pageread_wanted_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = PAGEREAD_TAIL_MOST};

const ev_entry pageread_done_entry = {
    .name = "pageread.done", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(pageread_done), .fields = pageread_done_fields,
    .field_count = sizeof pageread_done_fields / sizeof pageread_done_fields[0]};

const ev_entry pageread_cancel_entry = {
    .name = "pageread.cancel", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(pageread_cancel), .fields = pageread_cancel_fields,
    .field_count = sizeof pageread_cancel_fields / sizeof pageread_cancel_fields[0]};

static const ev_entry *const pageread_entries[] = {
    &pageread_wanted_entry,
    &pageread_done_entry,
    &pageread_cancel_entry,
};

const ev_catalog pageread_library = {
    .name = "pageread",
    .scope = EV_SCOPE_LIBRARY,
    .entries = pageread_entries,
    .entry_count = sizeof pageread_entries / sizeof pageread_entries[0],
};
