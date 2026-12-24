#include "systems/factory_crew/work/catalog/crew_work_catalog.h"

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/proc/catalog/proc_catalog.h"

static const ev_entry *const crew_work_entries[] = {
    &crew_asked_entry,
    &crew_answered_entry,
    &crew_account_added_entry,
    &crew_account_changed_entry,
    &crew_account_lent_entry,
    &crew_account_bound_entry,
    &crew_vendor_rule_entry,
    &crew_limit_seen_entry,
    &crew_pace_changed_entry,
    &crew_reset_held_entry,
    &crew_purse_set_entry,
    &crew_purse_used_entry,
    &crew_purse_shut_entry,
    &crew_role_set_entry,
    &crew_seat_asked_entry,
    &crew_seat_given_entry,
    &crew_seat_waits_entry,
    &crew_seat_still_entry,
    &crew_seat_ended_entry,
    &crew_seat_cost_entry,
    &crew_goal_priced_entry,
    &crew_goal_over_entry,
    &crew_work_judged_entry,
    &crew_exam_done_entry,
    &crew_brief_given_entry,
    &proc_start_wanted_entry,
    &proc_started_entry,
    &proc_output_stored_entry,
    &proc_exited_entry,
    &proc_kill_wanted_entry,
    &proc_killed_entry,
    &proc_timed_out_entry,
    &proc_unknown_entry,
    &proc_start_refused_entry,
    &io_blob_part_entry,
    &io_blob_close_entry,
    &io_blob_stored_entry,
    &clock_tick_entry,
    &clock_wake_entry,
};

static const ev_catalog *const crew_work_libraries[] = {
    &proc_library,
    &io_library,
    &clock_library,
};

const ev_catalog crew_work_catalog = {
    .name = "crew.work",
    .scope = CREW_WORK_SCOPE,
    .entries = crew_work_entries,
    .entry_count = sizeof crew_work_entries / sizeof crew_work_entries[0],
    .libraries = crew_work_libraries,
    .library_count = sizeof crew_work_libraries / sizeof crew_work_libraries[0],
};
