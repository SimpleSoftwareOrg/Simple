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

static const ev_field guest_screen_wanted_fields[] = {
    {.name = "step_num", .scalar = EV_U32, .offset = offsetof(guest_screen_wanted, step_num), .count = 1},
    {.name = "short_lived", .scalar = EV_U8, .offset = offsetof(guest_screen_wanted, short_lived), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(guest_screen_wanted, reserved),
     .count = 3},
};

static const ev_field guest_screen_captured_fields[] = {
    {.name = "hash", .scalar = EV_U8, .offset = offsetof(guest_screen_captured, hash), .count = EV_BLOB_HASH_BYTES},
    {.name = "byte_len", .scalar = EV_U32, .offset = offsetof(guest_screen_captured, byte_len), .count = 1},
    {.name = "width", .scalar = EV_U32, .offset = offsetof(guest_screen_captured, width), .count = 1},
    {.name = "height", .scalar = EV_U32, .offset = offsetof(guest_screen_captured, height), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(guest_screen_captured, reserved),
     .count = 4},
};

static const ev_field guest_screen_failed_fields[] = {
    {.name = "reason", .scalar = EV_U32, .offset = offsetof(guest_screen_failed, reason), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(guest_screen_failed, reserved),
     .count = 4},
};

static const ev_field guest_screen_frame_fields[] = {
    {.name = "frame_seq", .scalar = EV_U64, .offset = offsetof(guest_screen_frame, frame_seq), .count = 1},
    {.name = "step_num", .scalar = EV_U32, .offset = offsetof(guest_screen_frame, step_num), .count = 1},
    {.name = "byte_len", .scalar = EV_U32, .offset = offsetof(guest_screen_frame, byte_len), .count = 1,
     .bounded = true, .low = 1, .high = GUEST_SCREEN_MAX_BYTES},
    {.name = "width", .scalar = EV_U32, .offset = offsetof(guest_screen_frame, width), .count = 1,
     .bounded = true, .low = 1, .high = GUEST_FRAME_DIM_MAX},
    {.name = "height", .scalar = EV_U32, .offset = offsetof(guest_screen_frame, height), .count = 1,
     .bounded = true, .low = 1, .high = GUEST_FRAME_DIM_MAX},
    {.name = "hash", .scalar = EV_U8, .offset = offsetof(guest_screen_frame, hash), .count = EV_BLOB_HASH_BYTES},
    {.name = "short_lived", .scalar = EV_U8, .offset = offsetof(guest_screen_frame, short_lived), .count = 1,
     .bounded = true, .low = 0, .high = GUEST_SCREEN_FLAG_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(guest_screen_frame, reserved),
     .count = 7},
};

static const ev_field guest_screen_refused_fields[] = {
    {.name = "reason", .scalar = EV_U16, .offset = offsetof(guest_screen_refused, reason), .count = 1,
     .bounded = true, .low = GUEST_SCREEN_REFUSE_LOCKED, .high = GUEST_SCREEN_REFUSE_MAX},
    {.name = "detail", .scalar = EV_U16, .offset = offsetof(guest_screen_refused, detail), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(guest_screen_refused, reserved),
     .count = 4},
};

static const ev_field guest_screen_size_set_fields[] = {
    {.name = "width", .scalar = EV_U32, .offset = offsetof(guest_screen_size_set, width), .count = 1},
    {.name = "height", .scalar = EV_U32, .offset = offsetof(guest_screen_size_set, height), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(guest_screen_size_set, reserved),
     .count = 8},
};

static const ev_field guest_console_locked_fields[] = {
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(guest_console_locked, reserved),
     .count = 8},
};

static const ev_field guest_console_unlocked_fields[] = {
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(guest_console_unlocked, reserved),
     .count = 8},
};

static const ev_field guest_console_probed_fields[] = {
    {.name = "probe_time_us", .scalar = EV_I64, .offset = offsetof(guest_console_probed, probe_time_us), .count = 1},
    {.name = "status", .scalar = EV_U8, .offset = offsetof(guest_console_probed, status), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(guest_console_probed, reserved),
     .count = 7},
};

static const ev_field guest_console_tick_fields[] = {
    {.name = "missed", .scalar = EV_U32, .offset = offsetof(guest_console_tick, missed), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(guest_console_tick, reserved),
     .count = 4},
};

static const ev_field guest_console_settings_set_fields[] = {
    {.name = "probe_limit_ticks", .scalar = EV_U32,
     .offset = offsetof(guest_console_settings_set, probe_limit_ticks), .count = 1},
    {.name = "rest_ticks", .scalar = EV_U32,
     .offset = offsetof(guest_console_settings_set, rest_ticks), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(guest_console_settings_set, reserved), .count = 8},
};

static const ev_field guest_console_landmark_set_fields[] = {
    {.name = "playbook_hash", .scalar = EV_U8,
     .offset = offsetof(guest_console_landmark_set, playbook_hash), .count = EV_BLOB_HASH_BYTES},
    {.name = "landmark_code", .scalar = EV_U32,
     .offset = offsetof(guest_console_landmark_set, landmark_code), .count = 1},
    {.name = "site_id", .scalar = EV_U16,
     .offset = offsetof(guest_console_landmark_set, site_id), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(guest_console_landmark_set, reserved), .count = 2},
};

static const ev_field guest_console_landmark_wanted_fields[] = {
    {.name = "check_id", .scalar = EV_U64,
     .offset = offsetof(guest_console_landmark_wanted, check_id), .count = 1},
    {.name = "playbook_hash", .scalar = EV_U8,
     .offset = offsetof(guest_console_landmark_wanted, playbook_hash), .count = EV_BLOB_HASH_BYTES},
    {.name = "landmark_code", .scalar = EV_U32,
     .offset = offsetof(guest_console_landmark_wanted, landmark_code), .count = 1},
    {.name = "site_id", .scalar = EV_U16,
     .offset = offsetof(guest_console_landmark_wanted, site_id), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(guest_console_landmark_wanted, reserved), .count = 2},
};

static const ev_field guest_console_landmark_checked_fields[] = {
    {.name = "check_id", .scalar = EV_U64,
     .offset = offsetof(guest_console_landmark_checked, check_id), .count = 1},
    {.name = "site_id", .scalar = EV_U16,
     .offset = offsetof(guest_console_landmark_checked, site_id), .count = 1},
    {.name = "passed", .scalar = EV_U8,
     .offset = offsetof(guest_console_landmark_checked, passed), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(guest_console_landmark_checked, reserved), .count = 5},
};

static const ev_field guest_console_stop_requested_fields[] = {
    {.name = "reason", .scalar = EV_U16,
     .offset = offsetof(guest_console_stop_requested, reason), .count = 1,
     .bounded = true, .low = GUEST_STOP_SIGNIN, .high = GUEST_STOP_MAX},
    {.name = "site_id", .scalar = EV_U16,
     .offset = offsetof(guest_console_stop_requested, site_id), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(guest_console_stop_requested, reserved), .count = 4},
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

const ev_entry guest_screen_wanted_entry = {
    .name = "guest.screen_wanted", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(guest_screen_wanted), .fields = guest_screen_wanted_fields,
    .field_count = sizeof guest_screen_wanted_fields / sizeof guest_screen_wanted_fields[0]};

const ev_entry guest_screen_captured_entry = {
    .name = "guest.screen_captured", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(guest_screen_captured), .fields = guest_screen_captured_fields,
    .field_count = sizeof guest_screen_captured_fields / sizeof guest_screen_captured_fields[0]};

const ev_entry guest_screen_failed_entry = {
    .name = "guest.screen_failed", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(guest_screen_failed), .fields = guest_screen_failed_fields,
    .field_count = sizeof guest_screen_failed_fields / sizeof guest_screen_failed_fields[0]};

const ev_entry guest_screen_frame_entry = {
    .name = "guest.screen_frame", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(guest_screen_frame), .fields = guest_screen_frame_fields,
    .field_count = sizeof guest_screen_frame_fields / sizeof guest_screen_frame_fields[0]};

const ev_entry guest_screen_refused_entry = {
    .name = "guest.screen_refused", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(guest_screen_refused), .fields = guest_screen_refused_fields,
    .field_count = sizeof guest_screen_refused_fields / sizeof guest_screen_refused_fields[0]};

const ev_entry guest_screen_size_set_entry = {
    .name = "guest.screen_size_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(guest_screen_size_set), .fields = guest_screen_size_set_fields,
    .field_count = sizeof guest_screen_size_set_fields / sizeof guest_screen_size_set_fields[0]};

const ev_entry guest_console_locked_entry = {
    .name = "guest.console_locked", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(guest_console_locked), .fields = guest_console_locked_fields,
    .field_count = sizeof guest_console_locked_fields / sizeof guest_console_locked_fields[0]};

const ev_entry guest_console_unlocked_entry = {
    .name = "guest.console_unlocked", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(guest_console_unlocked), .fields = guest_console_unlocked_fields,
    .field_count = sizeof guest_console_unlocked_fields / sizeof guest_console_unlocked_fields[0]};

const ev_entry guest_console_probed_entry = {
    .name = "guest.console_probed", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(guest_console_probed), .fields = guest_console_probed_fields,
    .field_count = sizeof guest_console_probed_fields / sizeof guest_console_probed_fields[0]};

const ev_entry guest_console_tick_entry = {
    .name = "guest.console_tick", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(guest_console_tick), .fields = guest_console_tick_fields,
    .field_count = sizeof guest_console_tick_fields / sizeof guest_console_tick_fields[0]};

const ev_entry guest_console_settings_set_entry = {
    .name = "guest.console_settings_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(guest_console_settings_set), .fields = guest_console_settings_set_fields,
    .field_count = sizeof guest_console_settings_set_fields / sizeof guest_console_settings_set_fields[0]};

const ev_entry guest_console_landmark_set_entry = {
    .name = "guest.console_landmark_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(guest_console_landmark_set), .fields = guest_console_landmark_set_fields,
    .field_count = sizeof guest_console_landmark_set_fields / sizeof guest_console_landmark_set_fields[0]};

const ev_entry guest_console_landmark_wanted_entry = {
    .name = "guest.console_landmark_wanted", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(guest_console_landmark_wanted), .fields = guest_console_landmark_wanted_fields,
    .field_count = sizeof guest_console_landmark_wanted_fields / sizeof guest_console_landmark_wanted_fields[0]};

const ev_entry guest_console_landmark_checked_entry = {
    .name = "guest.console_landmark_checked", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(guest_console_landmark_checked), .fields = guest_console_landmark_checked_fields,
    .field_count = sizeof guest_console_landmark_checked_fields / sizeof guest_console_landmark_checked_fields[0]};

const ev_entry guest_console_stop_requested_entry = {
    .name = "guest.console_stop_requested", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(guest_console_stop_requested), .fields = guest_console_stop_requested_fields,
    .field_count = sizeof guest_console_stop_requested_fields / sizeof guest_console_stop_requested_fields[0]};
