#include "systems/posting/system/posting_system.h"

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/drafting/drafting.h"
#include "systems/posting/editorial/posts/posts.h"
#include "systems/posting/editorial/publications/publications.h"
#include "systems/posting/editorial/editorial_rules/rules.h"
#include "systems/posting/editorial/schedule/schedule.h"
#include "systems/posting/foreign/posting_foreign.h"

static posts_state posting_posts_state;
static publications_state posting_publications_state;
static schedule_state posting_schedule_state;
static editorial_rules_state posting_rules_state;
static drafting_state posting_drafting_state;

static const ev_instance posting_editorial_instances[POSTING_EDITORIAL_INSTANCES] = {
    {.module = &posts_module, .state = &posting_posts_state, .state_bytes = sizeof posting_posts_state},
    {.module = &publications_module, .state = &posting_publications_state,
     .state_bytes = sizeof posting_publications_state},
    {.module = &schedule_module, .state = &posting_schedule_state, .state_bytes = sizeof posting_schedule_state},
    {.module = &editorial_rules_module, .state = &posting_rules_state, .state_bytes = sizeof posting_rules_state},
    {.module = &drafting_module, .state = &posting_drafting_state, .state_bytes = sizeof posting_drafting_state},
};

static const ev_subsystem posting_subsystems[] = {
    {.name = "editorial", .catalog = &editorial_catalog, .instances = posting_editorial_instances,
     .instance_count = POSTING_EDITORIAL_INSTANCES},
};

static const ev_kind_ref posting_inputs[] = {
    {EDITORIAL_CLOCK_TICK, &clock_tick_entry},
    {EDITORIAL_DRAFT_WANTED, &editorial_draft_wanted_entry},
    {EDITORIAL_EDIT_WANTED, &editorial_edit_wanted_entry},
    {EDITORIAL_APPROVE_WANTED, &editorial_approve_wanted_entry},
    {EDITORIAL_REJECT_WANTED, &editorial_reject_wanted_entry},
    {EDITORIAL_WITHDRAW_WANTED, &editorial_withdraw_wanted_entry},
    {EDITORIAL_STALE_WANTED, &editorial_stale_wanted_entry},
    {EDITORIAL_SCHEDULE_WANTED, &editorial_schedule_wanted_entry},
    {EDITORIAL_PUB_DUE_WANTED, &editorial_pub_due_wanted_entry},
    {EDITORIAL_PUB_FLIGHT_REPORT, &editorial_pub_flight_report_entry},
    {EDITORIAL_PUB_LIVE_REPORT, &editorial_pub_live_report_entry},
    {EDITORIAL_PUB_FAILED_REPORT, &editorial_pub_failed_report_entry},
    {EDITORIAL_PUB_UNKNOWN_REPORT, &editorial_pub_unknown_report_entry},
    {EDITORIAL_PUB_WAIT_REPORT, &editorial_pub_wait_report_entry},
    {EDITORIAL_RULE_ZONE_SET, &editorial_rule_zone_set_entry},
    {EDITORIAL_RULE_CADENCE_SET, &editorial_rule_cadence_set_entry},
    {EDITORIAL_RULE_QUIET_DATE_SET, &editorial_rule_quiet_date_set_entry},
    {EDITORIAL_RULE_QUIET_DATE_REMOVED, &editorial_rule_quiet_date_removed_entry},
    {EDITORIAL_RULE_TERM_ADDED, &editorial_rule_term_added_entry},
    {EDITORIAL_RULE_TERM_REMOVED, &editorial_rule_term_removed_entry},
    {EDITORIAL_RULE_SLOT_SET, &editorial_rule_slot_set_entry},
    {EDITORIAL_RULE_SLOT_REMOVED, &editorial_rule_slot_removed_entry},
    {EDITORIAL_CHANNEL_SET, &editorial_channel_set_entry},
    {EDITORIAL_CHANNEL_DESC, &editorial_channel_desc_entry},
    {EDITORIAL_ROUTE_SET, &editorial_route_set_entry},
    {EDITORIAL_PLANNING_WINDOW_SET, &editorial_planning_window_set_entry},
    {EDITORIAL_MISSED_LIMIT_SET, &editorial_missed_limit_set_entry},
};

static const ev_kind_ref posting_outlets[] = {
    {EDITORIAL_CLOCK_WAKE, &clock_wake_entry},
};

const ev_system posting_system = {
    .name = "posting",
    .subsystems = posting_subsystems,
    .subsystem_count = sizeof posting_subsystems / sizeof posting_subsystems[0],
    .foreign = &posting_foreign,
    .shared = NULL,
    .shared_count = 0,
    .inputs = posting_inputs,
    .input_count = sizeof posting_inputs / sizeof posting_inputs[0],
    .outlets = posting_outlets,
    .outlet_count = sizeof posting_outlets / sizeof posting_outlets[0],
    .step_bytes = POSTING_STEP_BYTES,
    .inbox_bytes = POSTING_INBOX_BYTES,
    .inbox_inputs = POSTING_INBOX_INPUTS,
};
