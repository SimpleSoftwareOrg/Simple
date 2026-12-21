#include "systems/desk/guest/catalog/guest_catalog.h"

#include "lib/mod/clock/catalog/clock_catalog.h"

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
    &guest_driver_pointer_move_entry,
    &guest_driver_button_entry,
    &guest_driver_key_entry,
    &guest_input_move_wanted_entry,
    &guest_input_done_entry,
    &guest_driver_screen_wanted_entry,
    &guest_monitor_up_entry,
    &guest_monitor_down_entry,
    &guest_vm_event_entry,
    &clock_tick_entry,
    &clock_wake_entry,
    &guest_input_blob_type_wanted_entry,
    &guest_input_blob_key_entry,
    &guest_driver_blob_key_entry,
};

static const ev_catalog *const guest_libraries[] = {
    &clock_library,
};

const ev_catalog guest_catalog = {
    .name = "desk.guest",
    .scope = GUEST_SCOPE,
    .entries = guest_entries,
    .entry_count = sizeof guest_entries / sizeof guest_entries[0],
    .libraries = guest_libraries,
    .library_count = sizeof guest_libraries / sizeof guest_libraries[0],
};
