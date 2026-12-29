#include <string.h>

#include "systems/posting/shared/posting_keys/posting_keys.h"
#include "systems/posting/system/posting_system.h"
#include "systems/posting/system/src/posting_key_look.h"
#include "systems/posting/system/src/posting_key_rows.h"
#include "systems/posting/system/src/posting_system_tables.h"

#include "lib/mod/call/call.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/declare.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/outcall/outcall.h"
#include "systems/posting/assist/catalog/assist_catalog.h"
#include "systems/posting/assist/desk_ask/desk_ask.h"
#include "systems/posting/assist/desk_jobs/desk_jobs.h"
#include "systems/posting/assist/desk_setup/desk_setup.h"
#include "systems/posting/assist/manual/manual.h"
#include "systems/posting/assist/manual_ask/manual_ask.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/channels/chan_keys/chan_keys.h"
#include "systems/posting/channels/chan_sends/chan_sends.h"
#include "systems/posting/channels/chan_setup/chan_setup.h"
#include "systems/posting/channels/chan_sync/chan_sync.h"
#include "systems/posting/channels/chan_watch/chan_watch.h"
#include "systems/posting/channels/facebook/facebook.h"
#include "systems/posting/channels/gbp/gbp.h"
#include "systems/posting/channels/instagram/instagram.h"
#include "systems/posting/channels/chan_picture/chan_picture.h"
#include "systems/posting/channels/notice_send/notice_send.h"
#include "systems/posting/channels/telegram/telegram.h"
#include "systems/posting/channels/viber/viber_parse.h"
#include "systems/posting/channels/viber/viber_request.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/drafting/drafting.h"
#include "systems/posting/editorial/editorial_rules/rules.h"
#include "systems/posting/editorial/posting_alerts/posting_alerts.h"
#include "systems/posting/editorial/posting_ask/posting_ask.h"
#include "systems/posting/editorial/posting_compose/posting_compose.h"
#include "systems/posting/editorial/form_setup/form_setup.h"
#include "systems/posting/editorial/notice_setup/notice_setup.h"
#include "systems/posting/editorial/notices/notices.h"
#include "systems/posting/editorial/posting_facts/posting_facts.h"
#include "systems/posting/editorial/posting_setup/posting_setup.h"
#include "systems/posting/editorial/posting_view/posting_view.h"
#include "systems/posting/editorial/posting_watch/posting_watch.h"
#include "systems/posting/editorial/posts/posts.h"
#include "systems/posting/editorial/publications/publications.h"
#include "systems/posting/editorial/pub_follow/pub_follow.h"
#include "systems/posting/editorial/pub_marks/pub_marks.h"
#include "systems/posting/editorial/schedule/schedule.h"
#include "systems/posting/editorial/week_batch/week_batch.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/shared/posting_content/posting_content.h"

static posting_content_state posting_content_shared_state;
static posts_state posting_posts_state;
static publications_state posting_publications_state;
static pub_marks_state posting_pub_marks_state;
static pub_follow_state posting_pub_follow_state;
static schedule_state posting_schedule_state;
static week_batch_state posting_week_batch_state;
static editorial_rules_state posting_rules_state;
static drafting_state posting_drafting_state;
static posting_ask_state posting_tool_ask_state;
static posting_alerts_state posting_alerts_instance_state;
static posting_facts_state posting_facts_instance_state;
static notices_state posting_notices_state;
static posting_setup_state posting_editorial_setup_state;
static declare_state posting_editorial_declare_state;
static call_state posting_editorial_call_state;
static chan_sync_state posting_chan_sync_state;
static chan_watch_state posting_chan_watch_state;
static chan_sends_state posting_chan_sends_state;
static outcall_state posting_outcall_state;
static telegram_state posting_telegram_state;
static viber_state posting_viber_state;
static facebook_state posting_facebook_state;
static instagram_state posting_instagram_state;
static gbp_state posting_gbp_state;
static chan_setup_state posting_channels_setup_state;
static chan_keys_state posting_channels_keys_state;
static notice_send_state posting_notice_send_state;
static chan_picture_state posting_chan_picture_state;
static declare_state posting_channels_declare_state;
static call_state posting_channels_call_state;
static desk_jobs_state posting_desk_jobs_state;
static manual_state posting_manual_state;
static desk_ask_state posting_desk_ask_state;
static manual_ask_state posting_manual_ask_state;
static desk_setup_state posting_assist_setup_state;
static declare_state posting_assist_declare_state;
static call_state posting_assist_call_state;

static const outcall_state posting_outcall_initial = {.blobs = {.system = POSTING_SYSTEM_NUMBER}};

const declare_table posting_editorial_tools_table = {
    .tools = posting_system_ed_tools, .tool_count = POSTING_EDITORIAL_TOOLS};

const declare_table posting_channels_tools_table = {
    .tools = chan_setup_tool_rows, .tool_count = POSTING_CHANNELS_TOOLS};

const declare_table posting_assist_tools_table = {
    .tools = posting_system_as_tools, .tool_count = POSTING_ASSIST_TOOLS};

static const declare_state posting_editorial_declare_initial = {
    .table = {.tools = posting_system_ed_tools, .tool_count = POSTING_EDITORIAL_TOOLS},
    .progress = {.own = {.system = POSTING_SYSTEM_NUMBER, .slot = POSTING_EDITORIAL_SLOT}},
};

static const declare_state posting_channels_declare_initial = {
    .table = {.tools = chan_setup_tool_rows, .tool_count = POSTING_CHANNELS_TOOLS},
    .progress = {.own = {.system = POSTING_SYSTEM_NUMBER, .slot = POSTING_CHANNELS_SLOT}},
};

static const declare_state posting_assist_declare_initial = {
    .table = {.tools = posting_system_as_tools, .tool_count = POSTING_ASSIST_TOOLS},
    .progress = {.own = {.system = POSTING_SYSTEM_NUMBER, .slot = POSTING_ASSIST_SLOT}},
};

static const ev_bind posting_pub_binds[] = {
    {0, CHANNELS_STARTED}, {1, CHANNELS_ENDED}, {2, CHANNELS_ALERT}, {3, CHANNELS_REFUSAL_TEXT},
    {4, ASSIST_JOB_OPENED}, {5, ASSIST_JOB_CLAIMED}, {6, ASSIST_LEASE_EXPIRED}, {7, ASSIST_JOB_REPORTED},
    {8, ASSIST_MANUAL_OPENED}, {9, ASSIST_MANUAL_LINK_RECORDED}, {10, ASSIST_MANUAL_CLOSED},
};

static const ev_bind posting_sync_binds[] = {
    {0, EDITORIAL_PUB_DUE}, {1, EDITORIAL_CHANNEL_DESC}, {2, EDITORIAL_CHANNEL_SET},
    {3, EDITORIAL_PUB_FOLLOW_OP}, {4, EDITORIAL_MISSED_LIMIT_SET}, {5, EDITORIAL_PUB_FOLLOW_ALERT},
    {6, EDITORIAL_CHANNEL_ACCOUNT},
};

static const ev_bind posting_watch_binds[] = {
    {0, EDITORIAL_PUB_LIVE}, {1, EDITORIAL_PUB_FAILED}, {2, EDITORIAL_POST_WITHDRAWN},
    {3, EDITORIAL_PUB_DUE}, {4, EDITORIAL_CHANNEL_DESC}, {5, EDITORIAL_CHANNEL_SET},
};

static const ev_bind posting_assist_binds[] = {{0, EDITORIAL_PUB_DUE}};

static const ev_bind posting_manual_ask_binds[] = {
    {0, EDITORIAL_POSTING_EDITOR_SET},
    {1, EDITORIAL_POSTING_APPROVER_SET},
    {2, EDITORIAL_CHANNEL_SET},
    {3, EDITORIAL_CHANNEL_DESC},
};

static const ev_bind posting_alerts_binds[] = {
    {0, CHANNELS_SWITCH_SET}, {1, CHANNELS_ALERT}, {2, CHANNELS_ENDED}, {3, CHANNELS_CONFIRMED},
    {4, ASSIST_MANUAL_OPENED}, {5, ASSIST_MANUAL_ALERTED}, {6, ASSIST_MANUAL_LINK_RECORDED},
    {7, ASSIST_MANUAL_CLOSED}, {8, ASSIST_JOB_OPENED}, {9, ASSIST_JOB_REPORTED}, {10, ASSIST_LEASE_EXPIRED},
    {11, ASSIST_DESK_SITE_SET}, {12, CHANNELS_STORY_REFUSED}, {13, CHANNELS_NOTICE_ENDED},
    {14, CHANNELS_KEY_CHANGED}, {15, CHANNELS_STORE_SEEN},
};

static const ev_bind posting_notices_binds[] = {
    {0, CHANNELS_ALERT}, {1, CHANNELS_ENDED}, {2, CHANNELS_STORY_REFUSED}, {3, ASSIST_MANUAL_ALERTED},
    {4, ASSIST_JOB_REPORTED}, {5, CHANNELS_NOTICE_ENDED}, {6, CHANNELS_STORE_SEEN},
};

static const ev_bind posting_notice_send_binds[] = {{0, EDITORIAL_NOTICES_SET}, {1, EDITORIAL_NOTICE_WANTED}};

static const ev_instance posting_shared[POSTING_SHARED_INSTANCES] = {
    {.module = &posting_content_module, .state = &posting_content_shared_state,
     .state_bytes = sizeof posting_content_shared_state},
};

static const ev_instance posting_editorial_instances[POSTING_EDITORIAL_INSTANCES] = {
    {.module = &posts_module, .state = &posting_posts_state, .state_bytes = sizeof posting_posts_state},
    {.module = &publications_module, .state = &posting_publications_state,
     .state_bytes = sizeof posting_publications_state, .binds = posting_pub_binds, .bind_count = 11},
    {.module = &schedule_module, .state = &posting_schedule_state, .state_bytes = sizeof posting_schedule_state},
    {.module = &editorial_rules_module, .state = &posting_rules_state, .state_bytes = sizeof posting_rules_state},
    {.module = &drafting_module, .state = &posting_drafting_state, .state_bytes = sizeof posting_drafting_state},
    {.module = &posting_ask_module, .state = &posting_tool_ask_state, .state_bytes = sizeof posting_tool_ask_state},
    {.module = &posting_alerts_module, .state = &posting_alerts_instance_state,
     .state_bytes = sizeof posting_alerts_instance_state, .binds = posting_alerts_binds, .bind_count = 16},
    {.module = &posting_view_module},
    {.module = &posting_watch_module},
    {.module = &declare_module, .state = &posting_editorial_declare_state,
     .initial = &posting_editorial_declare_initial, .state_bytes = sizeof posting_editorial_declare_state},
    {.module = &call_7_module, .state = &posting_editorial_call_state, .state_bytes = sizeof posting_editorial_call_state},
    {.module = &posting_setup_module, .state = &posting_editorial_setup_state,
     .state_bytes = sizeof posting_editorial_setup_state},
    {.module = &pub_marks_module, .state = &posting_pub_marks_state,
     .state_bytes = sizeof posting_pub_marks_state},
    {.module = &pub_follow_module, .state = &posting_pub_follow_state,
     .state_bytes = sizeof posting_pub_follow_state},
    {.module = &week_batch_module, .state = &posting_week_batch_state,
     .state_bytes = sizeof posting_week_batch_state},
    {.module = &form_setup_module},
    {.module = &posting_compose_module},
    {.module = &posting_facts_module, .state = &posting_facts_instance_state,
     .state_bytes = sizeof posting_facts_instance_state},
    {.module = &notices_module, .state = &posting_notices_state, .state_bytes = sizeof posting_notices_state,
     .binds = posting_notices_binds, .bind_count = 7},
    {.module = &notice_setup_module},
};

static const ev_instance posting_channels_instances[POSTING_CHANNELS_INSTANCES] = {
    {.module = &chan_sync_module, .state = &posting_chan_sync_state, .state_bytes = sizeof posting_chan_sync_state,
     .binds = posting_sync_binds, .bind_count = 7},
    {.module = &chan_watch_module, .state = &posting_chan_watch_state, .state_bytes = sizeof posting_chan_watch_state,
     .binds = posting_watch_binds, .bind_count = 6},
    {.module = &outcall_module, .state = &posting_outcall_state, .initial = &posting_outcall_initial,
     .state_bytes = sizeof posting_outcall_state},
    {.module = &telegram_module, .state = &posting_telegram_state, .state_bytes = sizeof posting_telegram_state},
    {.module = &viber_module},
    {.module = &viber_2_module, .state = &posting_viber_state, .state_bytes = sizeof posting_viber_state},
    {.module = &facebook_module, .state = &posting_facebook_state, .state_bytes = sizeof posting_facebook_state},
    {.module = &instagram_module},
    {.module = &instagram_2_module, .state = &posting_instagram_state, .state_bytes = sizeof posting_instagram_state},
    {.module = &gbp_module, .state = &posting_gbp_state, .state_bytes = sizeof posting_gbp_state},
    {.module = &chan_setup_module, .state = &posting_channels_setup_state,
     .state_bytes = sizeof posting_channels_setup_state},
    {.module = &declare_module, .state = &posting_channels_declare_state,
     .initial = &posting_channels_declare_initial, .state_bytes = sizeof posting_channels_declare_state},
    {.module = &call_7_module, .state = &posting_channels_call_state, .state_bytes = sizeof posting_channels_call_state},
    {.module = &chan_keys_module, .state = &posting_channels_keys_state,
     .state_bytes = sizeof posting_channels_keys_state},
    {.module = &chan_sends_module, .state = &posting_chan_sends_state, .state_bytes = sizeof posting_chan_sends_state},
    {.module = &notice_send_module, .state = &posting_notice_send_state, .state_bytes = sizeof posting_notice_send_state,
     .binds = posting_notice_send_binds, .bind_count = 2},
    {.module = &chan_picture_module, .state = &posting_chan_picture_state, .state_bytes = sizeof posting_chan_picture_state},
};

static const ev_instance posting_assist_instances[POSTING_ASSIST_INSTANCES] = {
    {.module = &desk_jobs_module, .state = &posting_desk_jobs_state, .state_bytes = sizeof posting_desk_jobs_state,
     .binds = posting_assist_binds, .bind_count = 1},
    {.module = &manual_module, .state = &posting_manual_state, .state_bytes = sizeof posting_manual_state,
     .binds = posting_assist_binds, .bind_count = 1},
    {.module = &desk_ask_module, .state = &posting_desk_ask_state, .state_bytes = sizeof posting_desk_ask_state},
    {.module = &declare_module, .state = &posting_assist_declare_state,
     .initial = &posting_assist_declare_initial, .state_bytes = sizeof posting_assist_declare_state},
    {.module = &call_7_module, .state = &posting_assist_call_state, .state_bytes = sizeof posting_assist_call_state},
    {.module = &desk_setup_module, .state = &posting_assist_setup_state,
     .state_bytes = sizeof posting_assist_setup_state},
    {.module = &manual_ask_module, .state = &posting_manual_ask_state,
     .state_bytes = sizeof posting_manual_ask_state, .binds = posting_manual_ask_binds, .bind_count = 4},
};

static const ev_subsystem posting_subsystems[] = {
    {.name = "editorial", .catalog = &editorial_catalog, .instances = posting_editorial_instances,
     .instance_count = POSTING_EDITORIAL_INSTANCES},
    {.name = "channels", .catalog = &channels_catalog, .instances = posting_channels_instances,
     .instance_count = POSTING_CHANNELS_INSTANCES},
    {.name = "assist", .catalog = &assist_catalog, .instances = posting_assist_instances,
     .instance_count = POSTING_ASSIST_INSTANCES},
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
    {EDITORIAL_RULE_WEEK_BATCH_SET, &editorial_rule_week_batch_set_entry},
    {EDITORIAL_CHANNEL_SET, &editorial_channel_set_entry},
    {EDITORIAL_CHANNEL_DESC, &editorial_channel_desc_entry},
    {EDITORIAL_ROUTE_SET, &editorial_route_set_entry},
    {EDITORIAL_ROUTE_STORY_SET, &editorial_route_story_set_entry},
    {EDITORIAL_ROUTE_IDS_SET, &editorial_route_ids_set_entry},
    {EDITORIAL_CHANNEL_ACCOUNT, &editorial_channel_account_entry},
    {EDITORIAL_IMAGE_BASE_SET, &editorial_image_base_set_entry},
    {EDITORIAL_POST_IMAGES_SET, &editorial_post_images_set_entry},
    {EDITORIAL_ROUTE_FORM_SET, &editorial_route_form_set_entry},
    {EDITORIAL_IMAGE_FORM_SET, &editorial_image_form_set_entry},
    {EDITORIAL_PLANNING_WINDOW_SET, &editorial_planning_window_set_entry},
    {EDITORIAL_MISSED_LIMIT_SET, &editorial_missed_limit_set_entry},
    {EDITORIAL_POSTING_APPROVER_SET, &editorial_posting_approver_set_entry},
    {EDITORIAL_POSTING_EDITOR_SET, &editorial_posting_editor_set_entry},
    {EDITORIAL_IO_BLOB_STORED, &io_blob_stored_entry},
    {CHANNELS_CLOCK_TICK, &clock_tick_entry},
    {CHANNELS_SWITCH_SET, &channels_switch_set_entry},
    {CHANNELS_OUTCALL_ANSWERED, &outcall_answered_entry},
    {CHANNELS_IO_BLOB_STORED, &io_blob_stored_entry},
    {CHANNELS_WATCH_CONFIG, &channels_watch_config_entry},
    {CHANNELS_WATCH_UNTIL_SET, &channels_watch_until_set_entry},
    {ASSIST_PLAYBOOK_SET, &assist_playbook_set_entry},
    {ASSIST_JOB_CLAIMED, &assist_job_claimed_entry},
    {ASSIST_LEASE_EXPIRED, &assist_lease_expired_entry},
    {ASSIST_JOB_REPORTED, &assist_job_reported_entry},
    {ASSIST_MANUAL_LINK_RECORDED, &assist_manual_link_recorded_entry},
    {ASSIST_MANUAL_CLOSED, &assist_manual_closed_entry},
    {ASSIST_CLOCK_TICK, &clock_tick_entry},
    {ASSIST_DESK_CALLER_SET, &assist_desk_caller_set_entry},
    {ASSIST_DESK_SITE_SET, &assist_desk_site_set_entry},
    {ASSIST_DESK_LEASE_MINUTES_SET, &assist_desk_lease_minutes_set_entry},
    {ASSIST_IO_BLOB_STORED, &io_blob_stored_entry},
    {CHANNELS_OUTCALL_ANSWERED_HEADERS, &outcall_answered_headers_entry},
    {CHANNELS_KEY_CHANGED, &channels_key_changed_entry},
    {CHANNELS_KEY_PAGE, &channels_key_page_entry},
    {CHANNELS_STORE_SEEN, &channels_store_seen_entry},
};

static const ev_kind_ref posting_outlets[] = {
    {EDITORIAL_CLOCK_WAKE, &clock_wake_entry},
    {CHANNELS_CLOCK_WAKE, &clock_wake_entry},
    {CHANNELS_OUTCALL_REQUEST, &outcall_request_entry},
    {ASSIST_CLOCK_WAKE, &clock_wake_entry},
    {EDITORIAL_IO_BLOB_PART, &io_blob_part_entry},
    {EDITORIAL_IO_BLOB_CLOSE, &io_blob_close_entry},
    {ASSIST_IO_BLOB_PART, &io_blob_part_entry},
    {ASSIST_IO_BLOB_CLOSE, &io_blob_close_entry},
    {CHANNELS_OUTCALL_REQUEST_HEADERS, &outcall_request_headers_entry},
};

const ev_system posting_system = {
    .name = "posting",
    .subsystems = posting_subsystems,
    .subsystem_count = 3,
    .foreign = &posting_foreign,
    .shared = posting_shared,
    .shared_count = POSTING_SHARED_INSTANCES,
    .inputs = posting_inputs,
    .input_count = sizeof posting_inputs / sizeof posting_inputs[0],
    .outlets = posting_outlets,
    .outlet_count = sizeof posting_outlets / sizeof posting_outlets[0],
    .step_bytes = POSTING_STEP_BYTES,
    .inbox_bytes = POSTING_INBOX_BYTES,
    .inbox_inputs = POSTING_INBOX_INPUTS,
};

uint32_t posting_key_owner(const void *context, core_str_t email) {
    (void)context;
    return chan_keys_owner_of(&posting_channels_setup_state, email);
}

uint32_t posting_key_change(const void *context, uint32_t number) {
    (void)context;
    return chan_keys_change_of(&posting_channels_keys_state, number);
}

core_str_t posting_key_page(const void *context) {
    (void)context;
    return chan_keys_page_of(&posting_channels_keys_state);
}

_Static_assert((uint32_t)POSTING_KEY_STORE_REFUSES == CHANNELS_STORE_REFUSES, "the page counts the states of the store as the event does");
_Static_assert((uint32_t)POSTING_KEY_HELD_REFUSED == CHANNELS_STORE_KEY_REFUSED, "and those of a key as well");

bool posting_key_look_of(const void *context, uint32_t number, posting_key_look *look) {
    const posting_key_sources sources = {.keys = &posting_channels_keys_state, .book = &posting_chan_sync_state.book,
                                         .content = &posting_content_shared_state, .notices = &posting_notices_state};
    (void)context;
    return posting_key_look_from(&sources, number, look);
}

const keybook_rule *posting_key_rules(size_t *count) {
    if (count == NULL) return NULL;
    *count = POSTING_KEYS_ROWS;
    return posting_keys_rules;
}

bool posting_key_screen(const void *context, const posting_key_ask *ask, core_buf_t *text) {
    (void)context;
    return posting_key_write(ask, posting_content_shared_state.has_zone != 0u ? &posting_content_shared_state.zone : NULL, text);
}
