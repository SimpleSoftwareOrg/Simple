#include "lib/mod/landing/catalog/landing_catalog.h"

static const ev_entry *const landing_entries[] = {
    &landing_brought_entry, &landing_offered_entry, &landing_agreed_entry, &landing_not_agreed_entry,
    &landing_wished_entry, &landing_answered_entry, &landing_joined_entry, &landing_put_first_entry,
    &landing_held_entry, &landing_left_entry, &landing_fit_wanted_entry, &landing_run_over_entry, &landing_fitted_entry,
    &landing_check_named_entry, &landing_asked_entry, &landing_answer_came_entry, &landing_listed_entry,
    &landing_told_entry, &landing_dropped_entry, &landing_cleared_entry, &landing_withdrawn_entry,
    &landing_machine_doubted_entry, &landing_opened_entry, &landing_said_entry, &landing_landed_entry,
    &landing_moved_outside_entry, &landing_marked_entry, &landing_owed_entry, &landing_good_entry, &landing_door_entry,
    &landing_copy_wanted_entry, &landing_copied_entry, &landing_task_wanted_entry,
};

const ev_catalog landing_library = {
    .name = "landing",
    .scope = EV_SCOPE_LIBRARY,
    .entries = landing_entries,
    .entry_count = sizeof landing_entries / sizeof landing_entries[0],
};
