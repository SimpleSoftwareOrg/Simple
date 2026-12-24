#include "systems/desk/guest/catalog/guest_catalog.h"

static const ev_field guest_driver_pointer_move_fields[] = {
    {.name = "request_id", .scalar = EV_U64, .offset = offsetof(guest_input_pointer_move, request_id), .count = 1},
    {.name = "pos_x", .scalar = EV_U32, .offset = offsetof(guest_input_pointer_move, pos_x), .count = 1},
    {.name = "pos_y", .scalar = EV_U32, .offset = offsetof(guest_input_pointer_move, pos_y), .count = 1},
    {.name = "delay_us", .scalar = EV_U32, .offset = offsetof(guest_input_pointer_move, delay_us), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(guest_input_pointer_move, reserved), .count = 4},
};

static const ev_field guest_driver_button_fields[] = {
    {.name = "request_id", .scalar = EV_U64, .offset = offsetof(guest_input_button, request_id), .count = 1},
    {.name = "delay_us", .scalar = EV_U32, .offset = offsetof(guest_input_button, delay_us), .count = 1},
    {.name = "button", .scalar = EV_U8, .offset = offsetof(guest_input_button, button), .count = 1,
     .bounded = true, .low = GUEST_BTN_LEFT, .high = GUEST_BTN_RIGHT},
    {.name = "pressed", .scalar = EV_U8, .offset = offsetof(guest_input_button, pressed), .count = 1,
     .bounded = true, .low = 0, .high = GUEST_KEY_PRESSED_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(guest_input_button, reserved), .count = 2},
};

static const ev_field guest_driver_key_fields[] = {
    {.name = "request_id", .scalar = EV_U64, .offset = offsetof(guest_input_key, request_id), .count = 1},
    {.name = "delay_us", .scalar = EV_U32, .offset = offsetof(guest_input_key, delay_us), .count = 1},
    {.name = "key_code", .scalar = EV_U16, .offset = offsetof(guest_input_key, key_code), .count = 1,
     .bounded = true, .low = GUEST_KEY_A, .high = GUEST_KEY_MAX},
    {.name = "pressed", .scalar = EV_U8, .offset = offsetof(guest_input_key, pressed), .count = 1,
     .bounded = true, .low = 0, .high = GUEST_KEY_PRESSED_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(guest_input_key, reserved), .count = 1},
};

const ev_entry guest_driver_pointer_move_entry = {
    .name = "guest.driver_pointer_move", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(guest_input_pointer_move), .fields = guest_driver_pointer_move_fields,
    .field_count = sizeof guest_driver_pointer_move_fields / sizeof guest_driver_pointer_move_fields[0]};

const ev_entry guest_driver_button_entry = {
    .name = "guest.driver_button", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(guest_input_button), .fields = guest_driver_button_fields,
    .field_count = sizeof guest_driver_button_fields / sizeof guest_driver_button_fields[0]};

const ev_entry guest_driver_key_entry = {
    .name = "guest.driver_key", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(guest_input_key), .fields = guest_driver_key_fields,
    .field_count = sizeof guest_driver_key_fields / sizeof guest_driver_key_fields[0]};

_Static_assert(sizeof(guest_input_move_wanted) == GUEST_MOVE_WANTED_BYTES, "move_wanted is 16 bytes");
_Static_assert(offsetof(guest_input_move_wanted, pos_y) == 4, "move_wanted.pos_y at 4");
_Static_assert(offsetof(guest_input_move_wanted, site_id) == 8, "move_wanted.site_id at 8");
_Static_assert(offsetof(guest_input_move_wanted, reserved) == 10, "move_wanted.reserved at 10");

static const ev_field guest_input_move_wanted_fields[] = {
    {.name = "pos_x", .scalar = EV_U32, .offset = offsetof(guest_input_move_wanted, pos_x), .count = 1},
    {.name = "pos_y", .scalar = EV_U32, .offset = offsetof(guest_input_move_wanted, pos_y), .count = 1},
    {.name = "site_id", .scalar = EV_U16, .offset = offsetof(guest_input_move_wanted, site_id), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(guest_input_move_wanted, reserved), .count = 6},
};

const ev_entry guest_input_move_wanted_entry = {
    .name = "guest.input_move_wanted", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(guest_input_move_wanted), .fields = guest_input_move_wanted_fields,
    .field_count = sizeof guest_input_move_wanted_fields / sizeof guest_input_move_wanted_fields[0]};

_Static_assert(sizeof(guest_input_done) == GUEST_INPUT_DONE_BYTES, "input_done is 8 bytes");
_Static_assert(sizeof(guest_monitor_up) == GUEST_MONITOR_UP_BYTES, "monitor_up is 8 bytes");
_Static_assert(sizeof(guest_monitor_down) == GUEST_MONITOR_DOWN_BYTES, "monitor_down is 16 bytes");
_Static_assert(offsetof(guest_monitor_down, reason) == 8, "monitor_down.reason at 8");
_Static_assert(offsetof(guest_monitor_down, reserved) == 9, "monitor_down.reserved at 9");
_Static_assert(sizeof(guest_vm_event) == GUEST_VM_EVENT_BYTES, "vm_event is 16 bytes");
_Static_assert(offsetof(guest_vm_event, kind) == 8, "vm_event.kind at 8");
_Static_assert(offsetof(guest_vm_event, reserved) == 9, "vm_event.reserved at 9");
_Static_assert(sizeof(guest_input_end_wanted) == GUEST_INPUT_END_WANTED_BYTES, "input_end_wanted is 8 bytes");

static const ev_field guest_input_done_fields[] = {
    {.name = "request_id", .scalar = EV_U64, .offset = offsetof(guest_input_done, request_id), .count = 1},
};

static const ev_field guest_driver_screen_wanted_fields[] = {
    {.name = "step_num", .scalar = EV_U32, .offset = offsetof(guest_screen_wanted, step_num), .count = 1},
    {.name = "short_lived", .scalar = EV_U8, .offset = offsetof(guest_screen_wanted, short_lived), .count = 1,
     .bounded = true, .low = 0, .high = GUEST_SCREEN_FLAG_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(guest_screen_wanted, reserved), .count = 3},
};

static const ev_field guest_monitor_up_fields[] = {
    {.name = "session_num", .scalar = EV_U64, .offset = offsetof(guest_monitor_up, session_num), .count = 1},
};

static const ev_field guest_monitor_down_fields[] = {
    {.name = "session_num", .scalar = EV_U64, .offset = offsetof(guest_monitor_down, session_num), .count = 1},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(guest_monitor_down, reason), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(guest_monitor_down, reserved), .count = 7},
};

static const ev_field guest_vm_event_fields[] = {
    {.name = "session_num", .scalar = EV_U64, .offset = offsetof(guest_vm_event, session_num), .count = 1},
    {.name = "kind", .scalar = EV_U8, .offset = offsetof(guest_vm_event, kind), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(guest_vm_event, reserved), .count = 7},
};

static const ev_field guest_input_end_wanted_fields[] = {
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(guest_input_end_wanted, reserved), .count = 8},
};

const ev_entry guest_input_done_entry = {
    .name = "guest.input_done", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(guest_input_done), .fields = guest_input_done_fields,
    .field_count = sizeof guest_input_done_fields / sizeof guest_input_done_fields[0]};

const ev_entry guest_driver_screen_wanted_entry = {
    .name = "guest.driver_screen_wanted", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(guest_screen_wanted), .fields = guest_driver_screen_wanted_fields,
    .field_count = sizeof guest_driver_screen_wanted_fields / sizeof guest_driver_screen_wanted_fields[0]};

const ev_entry guest_monitor_up_entry = {
    .name = "guest.monitor_up", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(guest_monitor_up), .fields = guest_monitor_up_fields,
    .field_count = sizeof guest_monitor_up_fields / sizeof guest_monitor_up_fields[0]};

const ev_entry guest_monitor_down_entry = {
    .name = "guest.monitor_down", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(guest_monitor_down), .fields = guest_monitor_down_fields,
    .field_count = sizeof guest_monitor_down_fields / sizeof guest_monitor_down_fields[0]};

const ev_entry guest_vm_event_entry = {
    .name = "guest.vm_event", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(guest_vm_event), .fields = guest_vm_event_fields,
    .field_count = sizeof guest_vm_event_fields / sizeof guest_vm_event_fields[0]};

const ev_entry guest_input_end_wanted_entry = {
    .name = "guest.input_end_wanted", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(guest_input_end_wanted), .fields = guest_input_end_wanted_fields,
    .field_count = sizeof guest_input_end_wanted_fields / sizeof guest_input_end_wanted_fields[0]};
