#include "systems/desk/guest/catalog/guest_catalog.h"

static const ev_field guest_input_click_wanted_fields[] = {
    {.name = "pos_x", .scalar = EV_U32, .offset = offsetof(guest_input_click_wanted, pos_x), .count = 1},
    {.name = "pos_y", .scalar = EV_U32, .offset = offsetof(guest_input_click_wanted, pos_y), .count = 1},
    {.name = "site_id", .scalar = EV_U16, .offset = offsetof(guest_input_click_wanted, site_id), .count = 1},
    {.name = "button", .scalar = EV_U8, .offset = offsetof(guest_input_click_wanted, button), .count = 1},
    {.name = "flags", .scalar = EV_U8, .offset = offsetof(guest_input_click_wanted, flags), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(guest_input_click_wanted, reserved),
     .count = 4},
};

static const ev_field guest_input_type_wanted_fields[] = {
    {.name = "text_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(guest_input_type_wanted, text_bytes),
     .count = 1, .bounded = true, .low = 0, .high = GUEST_TEXT_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(guest_input_type_wanted, reserved),
     .count = 6},
};

static const ev_field guest_input_key_wanted_fields[] = {
    {.name = "key_code", .scalar = EV_U16, .offset = offsetof(guest_input_key_wanted, key_code), .count = 1},
    {.name = "site_id", .scalar = EV_U16, .offset = offsetof(guest_input_key_wanted, site_id), .count = 1},
    {.name = "modifiers", .scalar = EV_U8, .offset = offsetof(guest_input_key_wanted, modifiers), .count = 1},
    {.name = "flags", .scalar = EV_U8, .offset = offsetof(guest_input_key_wanted, flags), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(guest_input_key_wanted, reserved),
     .count = 2},
};

static const ev_field guest_input_pointer_move_fields[] = {
    {.name = "request_id", .scalar = EV_U64, .offset = offsetof(guest_input_pointer_move, request_id), .count = 1},
    {.name = "pos_x", .scalar = EV_U32, .offset = offsetof(guest_input_pointer_move, pos_x), .count = 1},
    {.name = "pos_y", .scalar = EV_U32, .offset = offsetof(guest_input_pointer_move, pos_y), .count = 1},
    {.name = "delay_us", .scalar = EV_U32, .offset = offsetof(guest_input_pointer_move, delay_us), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(guest_input_pointer_move, reserved),
     .count = 4},
};

static const ev_field guest_input_button_fields[] = {
    {.name = "request_id", .scalar = EV_U64, .offset = offsetof(guest_input_button, request_id), .count = 1},
    {.name = "delay_us", .scalar = EV_U32, .offset = offsetof(guest_input_button, delay_us), .count = 1},
    {.name = "button", .scalar = EV_U8, .offset = offsetof(guest_input_button, button), .count = 1,
     .bounded = true, .low = GUEST_BTN_LEFT, .high = GUEST_BTN_RIGHT},
    {.name = "pressed", .scalar = EV_U8, .offset = offsetof(guest_input_button, pressed), .count = 1,
     .bounded = true, .low = 0, .high = GUEST_KEY_PRESSED_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(guest_input_button, reserved),
     .count = 2},
};

static const ev_field guest_input_key_fields[] = {
    {.name = "request_id", .scalar = EV_U64, .offset = offsetof(guest_input_key, request_id), .count = 1},
    {.name = "delay_us", .scalar = EV_U32, .offset = offsetof(guest_input_key, delay_us), .count = 1},
    {.name = "key_code", .scalar = EV_U16, .offset = offsetof(guest_input_key, key_code), .count = 1,
     .bounded = true, .low = GUEST_KEY_A, .high = GUEST_KEY_MAX},
    {.name = "pressed", .scalar = EV_U8, .offset = offsetof(guest_input_key, pressed), .count = 1,
     .bounded = true, .low = 0, .high = GUEST_KEY_PRESSED_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(guest_input_key, reserved),
     .count = 1},
};

static const ev_field guest_input_sent_fields[] = {
    {.name = "request_id", .scalar = EV_U64, .offset = offsetof(guest_input_sent, request_id), .count = 1},
};

static const ev_field guest_input_failed_fields[] = {
    {.name = "request_id", .scalar = EV_U64, .offset = offsetof(guest_input_failed, request_id), .count = 1},
    {.name = "error_code", .scalar = EV_U32, .offset = offsetof(guest_input_failed, error_code), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(guest_input_failed, reserved),
     .count = 4},
};

static const ev_field guest_input_refused_fields[] = {
    {.name = "reason", .scalar = EV_U16, .offset = offsetof(guest_input_refused, reason), .count = 1,
     .bounded = true, .low = GUEST_REFUSE_BUSY, .high = GUEST_REFUSE_MAX},
    {.name = "detail", .scalar = EV_U16, .offset = offsetof(guest_input_refused, detail), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(guest_input_refused, reserved),
     .count = 4},
};

static const ev_field guest_input_caps_set_fields[] = {
    {.name = "actions_per_run", .scalar = EV_U32, .offset = offsetof(guest_input_caps_set, actions_per_run), .count = 1},
    {.name = "runs_per_day", .scalar = EV_U32, .offset = offsetof(guest_input_caps_set, runs_per_day), .count = 1},
    {.name = "submits_per_site_per_day", .scalar = EV_U32,
     .offset = offsetof(guest_input_caps_set, submits_per_site_per_day), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(guest_input_caps_set, reserved),
     .count = 4},
};

static const ev_field guest_input_seed_set_fields[] = {
    {.name = "seed", .scalar = EV_U64, .offset = offsetof(guest_input_seed_set, seed), .count = 1},
};

static const ev_field guest_input_frame_set_fields[] = {
    {.name = "width", .scalar = EV_U32, .offset = offsetof(guest_input_frame_set, width), .count = 1},
    {.name = "height", .scalar = EV_U32, .offset = offsetof(guest_input_frame_set, height), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(guest_input_frame_set, reserved),
     .count = 8},
};

static const ev_field guest_input_run_started_fields[] = {
    {.name = "run_id", .scalar = EV_U64, .offset = offsetof(guest_input_run_started, run_id), .count = 1},
    {.name = "site_id", .scalar = EV_U16, .offset = offsetof(guest_input_run_started, site_id), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(guest_input_run_started, reserved),
     .count = 6},
};

const ev_entry guest_input_click_wanted_entry = {
    .name = "guest.input_click_wanted", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(guest_input_click_wanted), .fields = guest_input_click_wanted_fields,
    .field_count = sizeof guest_input_click_wanted_fields / sizeof guest_input_click_wanted_fields[0]};

const ev_entry guest_input_type_wanted_entry = {
    .name = "guest.input_type_wanted", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(guest_input_type_wanted), .fields = guest_input_type_wanted_fields,
    .field_count = sizeof guest_input_type_wanted_fields / sizeof guest_input_type_wanted_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = GUEST_TEXT_MAX};

const ev_entry guest_input_key_wanted_entry = {
    .name = "guest.input_key_wanted", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(guest_input_key_wanted), .fields = guest_input_key_wanted_fields,
    .field_count = sizeof guest_input_key_wanted_fields / sizeof guest_input_key_wanted_fields[0]};

const ev_entry guest_input_pointer_move_entry = {
    .name = "guest.input_pointer_move", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(guest_input_pointer_move), .fields = guest_input_pointer_move_fields,
    .field_count = sizeof guest_input_pointer_move_fields / sizeof guest_input_pointer_move_fields[0]};

const ev_entry guest_input_button_entry = {
    .name = "guest.input_button", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(guest_input_button), .fields = guest_input_button_fields,
    .field_count = sizeof guest_input_button_fields / sizeof guest_input_button_fields[0]};

const ev_entry guest_input_key_entry = {
    .name = "guest.input_key", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(guest_input_key), .fields = guest_input_key_fields,
    .field_count = sizeof guest_input_key_fields / sizeof guest_input_key_fields[0]};

const ev_entry guest_input_sent_entry = {
    .name = "guest.input_sent", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(guest_input_sent), .fields = guest_input_sent_fields,
    .field_count = sizeof guest_input_sent_fields / sizeof guest_input_sent_fields[0]};

const ev_entry guest_input_failed_entry = {
    .name = "guest.input_failed", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(guest_input_failed), .fields = guest_input_failed_fields,
    .field_count = sizeof guest_input_failed_fields / sizeof guest_input_failed_fields[0]};

const ev_entry guest_input_refused_entry = {
    .name = "guest.input_refused", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(guest_input_refused), .fields = guest_input_refused_fields,
    .field_count = sizeof guest_input_refused_fields / sizeof guest_input_refused_fields[0]};

const ev_entry guest_input_caps_set_entry = {
    .name = "guest.input_caps_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(guest_input_caps_set), .fields = guest_input_caps_set_fields,
    .field_count = sizeof guest_input_caps_set_fields / sizeof guest_input_caps_set_fields[0]};

const ev_entry guest_input_seed_set_entry = {
    .name = "guest.input_seed_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(guest_input_seed_set), .fields = guest_input_seed_set_fields,
    .field_count = sizeof guest_input_seed_set_fields / sizeof guest_input_seed_set_fields[0]};

const ev_entry guest_input_frame_set_entry = {
    .name = "guest.input_frame_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(guest_input_frame_set), .fields = guest_input_frame_set_fields,
    .field_count = sizeof guest_input_frame_set_fields / sizeof guest_input_frame_set_fields[0]};

const ev_entry guest_input_run_started_entry = {
    .name = "guest.input_run_started", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(guest_input_run_started), .fields = guest_input_run_started_fields,
    .field_count = sizeof guest_input_run_started_fields / sizeof guest_input_run_started_fields[0]};
