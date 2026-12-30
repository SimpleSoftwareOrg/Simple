#include "systems/posting/editorial/catalog/editorial_catalog.h"

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"

static const ev_entry *const editorial_entries[] = {
    &editorial_post_drafted_entry, &editorial_post_stale_entry, &editorial_post_approved_entry,
    &editorial_post_scheduled_entry, &editorial_post_rejected_entry, &editorial_post_withdrawn_entry,
    &editorial_pub_due_entry, &editorial_pub_in_flight_entry, &editorial_pub_live_entry,
    &editorial_pub_failed_entry, &editorial_pub_unknown_entry, &editorial_pub_waits_person_entry,
    &editorial_channel_set_entry, &editorial_route_set_entry, &editorial_channel_desc_entry,
    &editorial_rejected_entry, &editorial_draft_wanted_entry, &editorial_edit_wanted_entry,
    &editorial_approve_wanted_entry, &editorial_reject_wanted_entry, &editorial_withdraw_wanted_entry,
    &editorial_stale_wanted_entry, &editorial_schedule_wanted_entry, &editorial_pub_due_wanted_entry,
    &editorial_pub_flight_report_entry, &editorial_pub_live_report_entry, &editorial_pub_failed_report_entry,
    &editorial_pub_unknown_report_entry, &editorial_pub_wait_report_entry, &editorial_rule_zone_set_entry,
    &editorial_rule_cadence_set_entry, &editorial_rule_quiet_date_set_entry, &editorial_rule_quiet_date_removed_entry,
    &editorial_rule_term_added_entry, &editorial_rule_term_removed_entry, &editorial_rule_slot_set_entry,
    &editorial_rule_slot_removed_entry, &editorial_post_missed_entry, &editorial_missed_limit_set_entry,
    &editorial_schedule_checked_entry, &editorial_pub_due_checked_entry, &clock_tick_entry,
    &clock_wake_entry, &editorial_planning_window_set_entry, &editorial_pub_attention_needed_entry,
    &editorial_route_ids_set_entry, &editorial_image_base_set_entry, &call_asked_entry,
    &call_reply_entry, &declare_row_entry, &io_blob_part_entry,
    &io_blob_close_entry, &editorial_posting_approver_set_entry, &editorial_posting_editor_set_entry,
    &editorial_posting_audited_entry, &editorial_posting_answered_entry, &editorial_posting_edit_blob_entry,
    &editorial_setup_audited_entry, &editorial_setup_show_wanted_entry, &io_blob_stored_entry,
    &editorial_desk_cleared_entry,
    &editorial_rule_week_batch_set_entry, &editorial_week_batch_released_entry,
    &editorial_pub_follow_op_entry, &editorial_pub_follow_alert_entry,
    &editorial_pub_follow_closed_entry,
    &editorial_route_story_set_entry,
    &editorial_route_form_set_entry,
    &editorial_image_form_set_entry,
    &editorial_post_images_set_entry,
    &editorial_notices_set_entry, &editorial_notice_wanted_entry, &editorial_notices_told_entry,
    &editorial_channel_account_entry,
    &editorial_switch_agreed_entry,
    &editorial_post_names_set_entry,
};

static const ev_catalog *const editorial_libraries[] = {
    &clock_library,
    &call_library,
    &declare_library,
    &io_library,
};

const ev_catalog editorial_catalog = {
    .name = "posting.editorial",
    .scope = EDITORIAL_SCOPE,
    .entries = editorial_entries,
    .entry_count = sizeof editorial_entries / sizeof editorial_entries[0],
    .libraries = editorial_libraries,
    .library_count = sizeof editorial_libraries / sizeof editorial_libraries[0],
};
