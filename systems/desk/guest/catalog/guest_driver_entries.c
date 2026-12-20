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
