#include "lib/mod/ui/catalog/ui_catalog.h"

static const ev_field ui_opened_fields[] = {
    {.name = "conn", .scalar = EV_U64, .offset = offsetof(ui_opened, conn), .count = 1},
    {.name = "slot", .scalar = EV_U8, .offset = offsetof(ui_opened, slot), .count = 1,
     .bounded = true, .low = 0, .high = UI_SLOT_LAST},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(ui_opened, reserved),
     .count = UI_OPENED_RESERVED_BYTES},
};

static const ev_field ui_action_fields[] = {
    {.name = "conn", .scalar = EV_U64, .offset = offsetof(ui_action, conn), .count = 1},
    {.name = "bytes", .scalar = EV_U32, .role = EV_TAIL_PART, .offset = offsetof(ui_action, bytes), .count = 1,
     .bounded = true, .low = 1, .high = UI_LINE_MAX},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(ui_action, reserved), .count = 1},
};

static const ev_field ui_closed_fields[] = {
    {.name = "conn", .scalar = EV_U64, .offset = offsetof(ui_closed, conn), .count = 1},
    {.name = "sent", .scalar = EV_U64, .offset = offsetof(ui_closed, sent), .count = 1},
    {.name = "drop_bytes", .scalar = EV_U32, .offset = offsetof(ui_closed, drop_bytes), .count = 1,
     .bounded = true, .low = 0, .high = UI_DROP_MAX},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(ui_closed, reason), .count = 1,
     .bounded = true, .low = UI_CLOSED_PEER_GONE, .high = UI_CLOSED_STALE_TIMEOUT},
    {.name = "skipped", .scalar = EV_U8, .offset = offsetof(ui_closed, skipped), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(ui_closed, reserved),
     .count = UI_CLOSED_RESERVED_BYTES},
};

static const ev_field ui_viewer_fields[] = {
    {.name = "conn", .scalar = EV_U64, .offset = offsetof(ui_viewer, conn), .count = 1},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(ui_viewer, person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "session", .scalar = EV_U32, .offset = offsetof(ui_viewer, session), .count = 1},
    {.name = "slot", .scalar = EV_U8, .offset = offsetof(ui_viewer, slot), .count = 1,
     .bounded = true, .low = 0, .high = UI_VIEWER_SLOT_LAST},
    {.name = "way", .scalar = EV_U8, .offset = offsetof(ui_viewer, way), .count = 1,
     .bounded = true, .low = UI_WAY_LOCAL, .high = UI_WAY_BROWSER},
    {.name = "how", .scalar = EV_U8, .offset = offsetof(ui_viewer, how), .count = 1,
     .bounded = true, .low = UI_HOW_SETTINGS, .high = UI_HOW_SESSION},
    {.name = "spare_byte", .scalar = EV_U8, .offset = offsetof(ui_viewer, spare_byte), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "spare_word", .scalar = EV_U32, .offset = offsetof(ui_viewer, spare_word), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

const ev_entry ui_opened_entry = {
    .name = "ui.opened", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(ui_opened),
    .fields = ui_opened_fields, .field_count = sizeof ui_opened_fields / sizeof ui_opened_fields[0]};

const ev_entry ui_action_entry = {
    .name = "ui.action", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(ui_action),
    .fields = ui_action_fields, .field_count = sizeof ui_action_fields / sizeof ui_action_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = UI_LINE_MAX};

const ev_entry ui_closed_entry = {
    .name = "ui.closed", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(ui_closed),
    .fields = ui_closed_fields, .field_count = sizeof ui_closed_fields / sizeof ui_closed_fields[0]};

const ev_entry ui_viewer_entry = {
    .name = "ui.viewer", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(ui_viewer),
    .fields = ui_viewer_fields, .field_count = sizeof ui_viewer_fields / sizeof ui_viewer_fields[0]};

static const ev_entry *const ui_entries[] = {&ui_opened_entry, &ui_action_entry, &ui_closed_entry, &ui_viewer_entry};

const ev_catalog ui_library = {
    .name = "ui",
    .scope = EV_SCOPE_LIBRARY,
    .entries = ui_entries,
    .entry_count = sizeof ui_entries / sizeof ui_entries[0],
};
