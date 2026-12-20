#include "systems/desk/work/catalog/work_catalog.h"

_Static_assert(sizeof(work_guest_click_wanted) == WORK_GUEST_CLICK_WANTED_BYTES, "click_wanted is 16 bytes");
_Static_assert(offsetof(work_guest_click_wanted, pos_y) == 4, "click_wanted.pos_y at 4");
_Static_assert(offsetof(work_guest_click_wanted, site_id) == 8, "click_wanted.site_id at 8");
_Static_assert(offsetof(work_guest_click_wanted, button) == 10, "click_wanted.button at 10");
_Static_assert(offsetof(work_guest_click_wanted, flags) == 11, "click_wanted.flags at 11");
_Static_assert(offsetof(work_guest_click_wanted, reserved) == 12, "click_wanted.reserved at 12");
_Static_assert(sizeof(work_guest_type_wanted) == WORK_GUEST_TYPE_WANTED_BYTES, "type_wanted is 8 bytes");
_Static_assert(offsetof(work_guest_type_wanted, reserved) == 2, "type_wanted.reserved at 2");
_Static_assert(sizeof(work_guest_key_wanted) == WORK_GUEST_KEY_WANTED_BYTES, "key_wanted is 8 bytes");
_Static_assert(offsetof(work_guest_key_wanted, site_id) == 2, "key_wanted.site_id at 2");
_Static_assert(offsetof(work_guest_key_wanted, modifiers) == 4, "key_wanted.modifiers at 4");
_Static_assert(offsetof(work_guest_key_wanted, flags) == 5, "key_wanted.flags at 5");
_Static_assert(offsetof(work_guest_key_wanted, reserved) == 6, "key_wanted.reserved at 6");
_Static_assert(sizeof(work_guest_screen_wanted) == WORK_GUEST_SCREEN_WANTED_BYTES, "screen_wanted is 8 bytes");
_Static_assert(offsetof(work_guest_screen_wanted, short_lived) == 4, "screen_wanted.short_lived at 4");
_Static_assert(offsetof(work_guest_screen_wanted, reserved) == 5, "screen_wanted.reserved at 5");
_Static_assert(sizeof(work_guest_input_refused) == WORK_GUEST_INPUT_REFUSED_BYTES, "input_refused is 8 bytes");
_Static_assert(offsetof(work_guest_input_refused, detail) == 2, "input_refused.detail at 2");
_Static_assert(offsetof(work_guest_input_refused, reserved) == 4, "input_refused.reserved at 4");
_Static_assert(sizeof(work_guest_screen_frame) == WORK_GUEST_SCREEN_FRAME_BYTES, "screen_frame is 64 bytes");
_Static_assert(offsetof(work_guest_screen_frame, step_num) == 8, "screen_frame.step_num at 8");
_Static_assert(offsetof(work_guest_screen_frame, byte_len) == 12, "screen_frame.byte_len at 12");
_Static_assert(offsetof(work_guest_screen_frame, width) == 16, "screen_frame.width at 16");
_Static_assert(offsetof(work_guest_screen_frame, height) == 20, "screen_frame.height at 20");
_Static_assert(offsetof(work_guest_screen_frame, hash) == 24, "screen_frame.hash at 24");
_Static_assert(offsetof(work_guest_screen_frame, short_lived) == 56, "screen_frame.short_lived at 56");
_Static_assert(offsetof(work_guest_screen_frame, reserved) == 57, "screen_frame.reserved at 57");
_Static_assert(sizeof(work_guest_screen_refused) == WORK_GUEST_SCREEN_REFUSED_BYTES, "screen_refused is 8 bytes");
_Static_assert(offsetof(work_guest_screen_refused, detail) == 2, "screen_refused.detail at 2");
_Static_assert(offsetof(work_guest_screen_refused, reserved) == 4, "screen_refused.reserved at 4");
_Static_assert(sizeof(work_guest_console_locked) == WORK_GUEST_CONSOLE_LOCKED_BYTES, "console_locked is 8 bytes");

static const ev_field work_guest_click_wanted_fields[] = {
    {.name = "pos_x", .scalar = EV_U32, .offset = offsetof(work_guest_click_wanted, pos_x), .count = 1},
    {.name = "pos_y", .scalar = EV_U32, .offset = offsetof(work_guest_click_wanted, pos_y), .count = 1},
    {.name = "site_id", .scalar = EV_U16, .offset = offsetof(work_guest_click_wanted, site_id), .count = 1},
    {.name = "button", .scalar = EV_U8, .offset = offsetof(work_guest_click_wanted, button), .count = 1},
    {.name = "flags", .scalar = EV_U8, .offset = offsetof(work_guest_click_wanted, flags), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_guest_click_wanted, reserved), .count = 4},
};

static const ev_field work_guest_type_wanted_fields[] = {
    {.name = "text_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(work_guest_type_wanted, text_bytes), .count = 1,
     .bounded = true, .low = 0, .high = WORK_BRIDGE_TEXT_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_guest_type_wanted, reserved), .count = 6},
};

static const ev_field work_guest_key_wanted_fields[] = {
    {.name = "key_code", .scalar = EV_U16, .offset = offsetof(work_guest_key_wanted, key_code), .count = 1},
    {.name = "site_id", .scalar = EV_U16, .offset = offsetof(work_guest_key_wanted, site_id), .count = 1},
    {.name = "modifiers", .scalar = EV_U8, .offset = offsetof(work_guest_key_wanted, modifiers), .count = 1},
    {.name = "flags", .scalar = EV_U8, .offset = offsetof(work_guest_key_wanted, flags), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_guest_key_wanted, reserved), .count = 2},
};

static const ev_field work_guest_screen_wanted_fields[] = {
    {.name = "step_num", .scalar = EV_U32, .offset = offsetof(work_guest_screen_wanted, step_num), .count = 1},
    {.name = "short_lived", .scalar = EV_U8, .offset = offsetof(work_guest_screen_wanted, short_lived), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_guest_screen_wanted, reserved), .count = 3},
};

static const ev_field work_guest_input_refused_fields[] = {
    {.name = "reason", .scalar = EV_U16, .offset = offsetof(work_guest_input_refused, reason), .count = 1,
     .bounded = true, .low = 1, .high = WORK_BRIDGE_INPUT_REFUSE_MAX},
    {.name = "detail", .scalar = EV_U16, .offset = offsetof(work_guest_input_refused, detail), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_guest_input_refused, reserved), .count = 4},
};

static const ev_field work_guest_screen_frame_fields[] = {
    {.name = "frame_seq", .scalar = EV_U64, .offset = offsetof(work_guest_screen_frame, frame_seq), .count = 1},
    {.name = "step_num", .scalar = EV_U32, .offset = offsetof(work_guest_screen_frame, step_num), .count = 1},
    {.name = "byte_len", .scalar = EV_U32, .offset = offsetof(work_guest_screen_frame, byte_len), .count = 1,
     .bounded = true, .low = 1, .high = WORK_BRIDGE_SCREEN_MAX_BYTES},
    {.name = "width", .scalar = EV_U32, .offset = offsetof(work_guest_screen_frame, width), .count = 1,
     .bounded = true, .low = 1, .high = WORK_BRIDGE_FRAME_DIM_MAX},
    {.name = "height", .scalar = EV_U32, .offset = offsetof(work_guest_screen_frame, height), .count = 1,
     .bounded = true, .low = 1, .high = WORK_BRIDGE_FRAME_DIM_MAX},
    {.name = "hash", .scalar = EV_U8, .offset = offsetof(work_guest_screen_frame, hash), .count = EV_BLOB_HASH_BYTES},
    {.name = "short_lived", .scalar = EV_U8, .offset = offsetof(work_guest_screen_frame, short_lived), .count = 1,
     .bounded = true, .low = 0, .high = WORK_BRIDGE_SCREEN_FLAG_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_guest_screen_frame, reserved), .count = 7},
};

static const ev_field work_guest_screen_refused_fields[] = {
    {.name = "reason", .scalar = EV_U16, .offset = offsetof(work_guest_screen_refused, reason), .count = 1,
     .bounded = true, .low = 1, .high = WORK_BRIDGE_SCREEN_REFUSE_MAX},
    {.name = "detail", .scalar = EV_U16, .offset = offsetof(work_guest_screen_refused, detail), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_guest_screen_refused, reserved), .count = 4},
};

static const ev_field work_guest_console_locked_fields[] = {
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_guest_console_locked, reserved), .count = 8},
};

const ev_entry work_guest_click_wanted_entry = {
    .name = "work.guest_click_wanted", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_guest_click_wanted), .fields = work_guest_click_wanted_fields,
    .field_count = sizeof work_guest_click_wanted_fields / sizeof work_guest_click_wanted_fields[0]};

const ev_entry work_guest_type_wanted_entry = {
    .name = "work.guest_type_wanted", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_guest_type_wanted), .fields = work_guest_type_wanted_fields,
    .field_count = sizeof work_guest_type_wanted_fields / sizeof work_guest_type_wanted_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = WORK_BRIDGE_TEXT_MAX};

const ev_entry work_guest_key_wanted_entry = {
    .name = "work.guest_key_wanted", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_guest_key_wanted), .fields = work_guest_key_wanted_fields,
    .field_count = sizeof work_guest_key_wanted_fields / sizeof work_guest_key_wanted_fields[0]};

const ev_entry work_guest_screen_wanted_entry = {
    .name = "work.guest_screen_wanted", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_guest_screen_wanted), .fields = work_guest_screen_wanted_fields,
    .field_count = sizeof work_guest_screen_wanted_fields / sizeof work_guest_screen_wanted_fields[0]};

const ev_entry work_guest_input_refused_entry = {
    .name = "work.guest_input_refused", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_guest_input_refused), .fields = work_guest_input_refused_fields,
    .field_count = sizeof work_guest_input_refused_fields / sizeof work_guest_input_refused_fields[0]};

const ev_entry work_guest_screen_frame_entry = {
    .name = "work.guest_screen_frame", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_guest_screen_frame), .fields = work_guest_screen_frame_fields,
    .field_count = sizeof work_guest_screen_frame_fields / sizeof work_guest_screen_frame_fields[0]};

const ev_entry work_guest_screen_refused_entry = {
    .name = "work.guest_screen_refused", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_guest_screen_refused), .fields = work_guest_screen_refused_fields,
    .field_count = sizeof work_guest_screen_refused_fields / sizeof work_guest_screen_refused_fields[0]};

const ev_entry work_guest_console_locked_entry = {
    .name = "work.guest_console_locked", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_guest_console_locked), .fields = work_guest_console_locked_fields,
    .field_count = sizeof work_guest_console_locked_fields / sizeof work_guest_console_locked_fields[0]};

_Static_assert(sizeof(work_guest_move_wanted) == WORK_GUEST_MOVE_WANTED_BYTES, "move_wanted is 16 bytes");
_Static_assert(offsetof(work_guest_move_wanted, pos_y) == 4, "move_wanted.pos_y at 4");
_Static_assert(offsetof(work_guest_move_wanted, site_id) == 8, "move_wanted.site_id at 8");
_Static_assert(offsetof(work_guest_move_wanted, reserved) == 10, "move_wanted.reserved at 10");

static const ev_field work_guest_move_wanted_fields[] = {
    {.name = "pos_x", .scalar = EV_U32, .offset = offsetof(work_guest_move_wanted, pos_x), .count = 1},
    {.name = "pos_y", .scalar = EV_U32, .offset = offsetof(work_guest_move_wanted, pos_y), .count = 1},
    {.name = "site_id", .scalar = EV_U16, .offset = offsetof(work_guest_move_wanted, site_id), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_guest_move_wanted, reserved), .count = 6},
};

const ev_entry work_guest_move_wanted_entry = {
    .name = "work.guest_move_wanted", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_guest_move_wanted), .fields = work_guest_move_wanted_fields,
    .field_count = sizeof work_guest_move_wanted_fields / sizeof work_guest_move_wanted_fields[0]};

_Static_assert(sizeof(work_guest_input_done) == WORK_GUEST_INPUT_DONE_BYTES, "input_done is 8 bytes");
_Static_assert(sizeof(work_guest_monitor_down) == WORK_GUEST_MONITOR_DOWN_BYTES, "monitor_down is 16 bytes");
_Static_assert(offsetof(work_guest_monitor_down, reason) == 8, "monitor_down.reason at 8");
_Static_assert(offsetof(work_guest_monitor_down, reserved) == 9, "monitor_down.reserved at 9");
_Static_assert(sizeof(work_guest_vm_event) == WORK_GUEST_VM_EVENT_BYTES, "vm_event is 16 bytes");
_Static_assert(offsetof(work_guest_vm_event, kind) == 8, "vm_event.kind at 8");
_Static_assert(offsetof(work_guest_vm_event, reserved) == 9, "vm_event.reserved at 9");

static const ev_field work_guest_input_done_fields[] = {
    {.name = "request_id", .scalar = EV_U64, .offset = offsetof(work_guest_input_done, request_id), .count = 1},
};

static const ev_field work_guest_monitor_down_fields[] = {
    {.name = "session_num", .scalar = EV_U64, .offset = offsetof(work_guest_monitor_down, session_num), .count = 1},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(work_guest_monitor_down, reason), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_guest_monitor_down, reserved), .count = 7},
};

static const ev_field work_guest_vm_event_fields[] = {
    {.name = "session_num", .scalar = EV_U64, .offset = offsetof(work_guest_vm_event, session_num), .count = 1},
    {.name = "kind", .scalar = EV_U8, .offset = offsetof(work_guest_vm_event, kind), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_guest_vm_event, reserved), .count = 7},
};

const ev_entry work_guest_input_done_entry = {
    .name = "work.guest_input_done", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_guest_input_done), .fields = work_guest_input_done_fields,
    .field_count = sizeof work_guest_input_done_fields / sizeof work_guest_input_done_fields[0]};

const ev_entry work_guest_monitor_down_entry = {
    .name = "work.guest_monitor_down", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_guest_monitor_down), .fields = work_guest_monitor_down_fields,
    .field_count = sizeof work_guest_monitor_down_fields / sizeof work_guest_monitor_down_fields[0]};

const ev_entry work_guest_vm_event_entry = {
    .name = "work.guest_vm_event", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_guest_vm_event), .fields = work_guest_vm_event_fields,
    .field_count = sizeof work_guest_vm_event_fields / sizeof work_guest_vm_event_fields[0]};
