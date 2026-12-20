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
};

const ev_catalog guest_catalog = {
    .name = "desk.guest",
    .scope = GUEST_SCOPE,
    .entries = guest_entries,
    .entry_count = sizeof guest_entries / sizeof guest_entries[0],
};
