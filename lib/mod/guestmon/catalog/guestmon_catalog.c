#include "lib/mod/guestmon/catalog/guestmon_catalog.h"

static const ev_field guestmon_pointer_move_fields[] = {
    {.name = "request_num", .scalar = EV_U64, .offset = offsetof(guestmon_pointer_move, request_num), .count = 1},
    {.name = "pos_x", .scalar = EV_U16, .offset = offsetof(guestmon_pointer_move, pos_x), .count = 1,
     .bounded = true, .low = 0, .high = GUESTMON_AXIS_MAX},
    {.name = "pos_y", .scalar = EV_U16, .offset = offsetof(guestmon_pointer_move, pos_y), .count = 1,
     .bounded = true, .low = 0, .high = GUESTMON_AXIS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(guestmon_pointer_move, reserved), .count = 4},
};

static const ev_field guestmon_button_fields[] = {
    {.name = "request_num", .scalar = EV_U64, .offset = offsetof(guestmon_button, request_num), .count = 1},
    {.name = "button", .scalar = EV_U8, .offset = offsetof(guestmon_button, button), .count = 1,
     .bounded = true, .low = GUESTMON_BTN_LEFT, .high = GUESTMON_BTN_RIGHT},
    {.name = "pressed", .scalar = EV_U8, .offset = offsetof(guestmon_button, pressed), .count = 1,
     .bounded = true, .low = 0, .high = GUESTMON_PRESSED_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(guestmon_button, reserved), .count = 6},
};

static const ev_field guestmon_key_fields[] = {
    {.name = "request_num", .scalar = EV_U64, .offset = offsetof(guestmon_key, request_num), .count = 1},
    {.name = "key_code", .scalar = EV_U16, .offset = offsetof(guestmon_key, key_code), .count = 1,
     .bounded = true, .low = 1, .high = GUESTMON_KEY_CODE_MAX},
    {.name = "pressed", .scalar = EV_U8, .offset = offsetof(guestmon_key, pressed), .count = 1,
     .bounded = true, .low = 0, .high = GUESTMON_PRESSED_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(guestmon_key, reserved), .count = 5},
};

static const ev_field guestmon_release_fields[] = {
    {.name = "request_num", .scalar = EV_U64, .offset = offsetof(guestmon_release, request_num), .count = 1},
    {.name = "keep_space", .scalar = EV_U8, .offset = offsetof(guestmon_release, keep_space), .count = 1,
     .bounded = true, .low = 0, .high = GUESTMON_PRESSED_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(guestmon_release, reserved), .count = 7},
};

static const ev_field guestmon_screendump_fields[] = {
    {.name = "request_num", .scalar = EV_U64, .offset = offsetof(guestmon_screendump, request_num), .count = 1},
};

static const ev_field guestmon_done_fields[] = {
    {.name = "request_num", .scalar = EV_U64, .offset = offsetof(guestmon_done, request_num), .count = 1},
    {.name = "cmd_id", .scalar = EV_U64, .offset = offsetof(guestmon_done, cmd_id), .count = 1},
};

static const ev_field guestmon_shot_done_fields[] = {
    {.name = "request_num", .scalar = EV_U64, .offset = offsetof(guestmon_shot_done, request_num), .count = 1},
    {.name = "cmd_id", .scalar = EV_U64, .offset = offsetof(guestmon_shot_done, cmd_id), .count = 1},
    {.name = "byte_len", .scalar = EV_U32, .offset = offsetof(guestmon_shot_done, byte_len), .count = 1,
     .bounded = true, .low = 1, .high = GUESTMON_SHOT_MAX_BYTES},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(guestmon_shot_done, reserved), .count = 4},
    {.name = "hash", .scalar = EV_U8, .offset = offsetof(guestmon_shot_done, hash),
     .count = GUESTMON_SHOT_HASH_BYTES},
};

static const ev_field guestmon_failed_fields[] = {
    {.name = "request_num", .scalar = EV_U64, .offset = offsetof(guestmon_failed, request_num), .count = 1},
    {.name = "cmd_id", .scalar = EV_U64, .offset = offsetof(guestmon_failed, cmd_id), .count = 1},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(guestmon_failed, reason), .count = 1,
     .bounded = true, .low = GUESTMON_FAIL_DOWN, .high = GUESTMON_FAIL_NOT_PICTURE},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(guestmon_failed, reserved), .count = 7},
};

static const ev_field guestmon_up_fields[] = {
    {.name = "session_num", .scalar = EV_U64, .offset = offsetof(guestmon_up, session_num), .count = 1},
};

static const ev_field guestmon_down_fields[] = {
    {.name = "session_num", .scalar = EV_U64, .offset = offsetof(guestmon_down, session_num), .count = 1},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(guestmon_down, reason), .count = 1,
     .bounded = true, .low = GUESTMON_DOWN_CONNECT, .high = GUESTMON_DOWN_TIMEOUT},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(guestmon_down, reserved), .count = 7},
};

static const ev_field guestmon_vm_event_fields[] = {
    {.name = "session_num", .scalar = EV_U64, .offset = offsetof(guestmon_vm_event, session_num), .count = 1},
    {.name = "kind", .scalar = EV_U8, .offset = offsetof(guestmon_vm_event, kind), .count = 1,
     .bounded = true, .low = GUESTMON_VM_STOP, .high = GUESTMON_VM_RESET},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(guestmon_vm_event, reserved), .count = 7},
};

const ev_entry guestmon_pointer_move_entry = {
    .name = "guestmon.pointer_move", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(guestmon_pointer_move), .fields = guestmon_pointer_move_fields,
    .field_count = sizeof guestmon_pointer_move_fields / sizeof guestmon_pointer_move_fields[0]};

const ev_entry guestmon_button_entry = {
    .name = "guestmon.button", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(guestmon_button), .fields = guestmon_button_fields,
    .field_count = sizeof guestmon_button_fields / sizeof guestmon_button_fields[0]};

const ev_entry guestmon_key_entry = {
    .name = "guestmon.key", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(guestmon_key), .fields = guestmon_key_fields,
    .field_count = sizeof guestmon_key_fields / sizeof guestmon_key_fields[0]};

const ev_entry guestmon_release_entry = {
    .name = "guestmon.release", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(guestmon_release), .fields = guestmon_release_fields,
    .field_count = sizeof guestmon_release_fields / sizeof guestmon_release_fields[0]};

const ev_entry guestmon_screendump_entry = {
    .name = "guestmon.screendump", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(guestmon_screendump), .fields = guestmon_screendump_fields,
    .field_count = sizeof guestmon_screendump_fields / sizeof guestmon_screendump_fields[0]};

const ev_entry guestmon_done_entry = {
    .name = "guestmon.done", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(guestmon_done), .fields = guestmon_done_fields,
    .field_count = sizeof guestmon_done_fields / sizeof guestmon_done_fields[0]};

const ev_entry guestmon_shot_done_entry = {
    .name = "guestmon.shot_done", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(guestmon_shot_done), .fields = guestmon_shot_done_fields,
    .field_count = sizeof guestmon_shot_done_fields / sizeof guestmon_shot_done_fields[0]};

const ev_entry guestmon_failed_entry = {
    .name = "guestmon.failed", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(guestmon_failed), .fields = guestmon_failed_fields,
    .field_count = sizeof guestmon_failed_fields / sizeof guestmon_failed_fields[0]};

const ev_entry guestmon_up_entry = {
    .name = "guestmon.up", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(guestmon_up), .fields = guestmon_up_fields,
    .field_count = sizeof guestmon_up_fields / sizeof guestmon_up_fields[0]};

const ev_entry guestmon_down_entry = {
    .name = "guestmon.down", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(guestmon_down), .fields = guestmon_down_fields,
    .field_count = sizeof guestmon_down_fields / sizeof guestmon_down_fields[0]};

const ev_entry guestmon_vm_event_entry = {
    .name = "guestmon.vm_event", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(guestmon_vm_event), .fields = guestmon_vm_event_fields,
    .field_count = sizeof guestmon_vm_event_fields / sizeof guestmon_vm_event_fields[0]};

static const ev_entry *const guestmon_entries[] = {
    &guestmon_pointer_move_entry,
    &guestmon_button_entry,
    &guestmon_key_entry,
    &guestmon_screendump_entry,
    &guestmon_done_entry,
    &guestmon_shot_done_entry,
    &guestmon_failed_entry,
    &guestmon_up_entry,
    &guestmon_down_entry,
    &guestmon_vm_event_entry,
    &guestmon_release_entry,
};

const ev_catalog guestmon_library = {
    .name = "guestmon",
    .scope = EV_SCOPE_LIBRARY,
    .entries = guestmon_entries,
    .entry_count = sizeof guestmon_entries / sizeof guestmon_entries[0],
};
