#include "systems/desk/guest/catalog/guest_catalog.h"

static const ev_entry *const guest_entries[] = {
    &guest_input_click_wanted_entry,
    &guest_input_type_wanted_entry,
    &guest_input_key_wanted_entry,
    &guest_input_pointer_move_entry,
    &guest_input_button_entry,
    &guest_input_key_entry,
    &guest_input_sent_entry,
    &guest_input_failed_entry,
    &guest_input_refused_entry,
    &guest_input_caps_set_entry,
    &guest_input_seed_set_entry,
    &guest_input_frame_set_entry,
    &guest_input_run_started_entry,
    &guest_screen_wanted_entry,
    &guest_screen_captured_entry,
    &guest_screen_failed_entry,
    &guest_screen_frame_entry,
    &guest_screen_refused_entry,
    &guest_screen_size_set_entry,
    &guest_console_locked_entry,
    &guest_console_unlocked_entry,
    &guest_console_probed_entry,
    &guest_console_tick_entry,
    &guest_console_settings_set_entry,
    &guest_console_landmark_set_entry,
    &guest_console_landmark_wanted_entry,
    &guest_console_landmark_checked_entry,
    &guest_console_stop_requested_entry,
};

const ev_catalog guest_catalog = {
    .name = "desk.guest",
    .scope = GUEST_SCOPE,
    .entries = guest_entries,
    .entry_count = sizeof guest_entries / sizeof guest_entries[0],
};
