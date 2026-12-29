#ifndef SYSTEMS_POSTING_SYSTEM_POSTING_ROWS_H
#define SYSTEMS_POSTING_SYSTEM_POSTING_ROWS_H

#include <stddef.h>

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
#include "systems/posting/channels/chan_picture/chan_picture.h"
#include "systems/posting/channels/chan_sends/chan_sends.h"
#include "systems/posting/channels/chan_setup/chan_setup.h"
#include "systems/posting/channels/chan_sync/chan_sync.h"
#include "systems/posting/channels/chan_watch/chan_watch.h"
#include "systems/posting/channels/facebook/facebook.h"
#include "systems/posting/channels/gbp/gbp.h"
#include "systems/posting/channels/instagram/instagram.h"
#include "systems/posting/channels/notice_send/notice_send.h"
#include "systems/posting/channels/telegram/telegram.h"
#include "systems/posting/channels/viber/viber_parse.h"
#include "systems/posting/channels/viber/viber_request.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/drafting/drafting.h"
#include "systems/posting/editorial/editorial_rules/rules.h"
#include "systems/posting/editorial/form_setup/form_setup.h"
#include "systems/posting/editorial/notice_setup/notice_setup.h"
#include "systems/posting/editorial/notices/notices.h"
#include "systems/posting/editorial/posting_alerts/posting_alerts.h"
#include "systems/posting/editorial/posting_ask/posting_ask.h"
#include "systems/posting/editorial/posting_compose/posting_compose.h"
#include "systems/posting/editorial/posting_facts/posting_facts.h"
#include "systems/posting/editorial/posting_setup/posting_setup.h"
#include "systems/posting/editorial/posting_view/posting_view.h"
#include "systems/posting/editorial/posting_watch/posting_watch.h"
#include "systems/posting/editorial/posts/posts.h"
#include "systems/posting/editorial/pub_follow/pub_follow.h"
#include "systems/posting/editorial/pub_marks/pub_marks.h"
#include "systems/posting/editorial/publications/publications.h"
#include "systems/posting/editorial/schedule/schedule.h"
#include "systems/posting/editorial/week_batch/week_batch.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/shared/posting_content/posting_content.h"
#include "systems/posting/system/posting_states.h"
#include "systems/posting/system/posting_system.h"
#include "systems/posting/system/src/posting_system_tables.h"

static const outcall_state posting_outcall_initial = {.blobs = {.system = POSTING_SYSTEM_NUMBER}};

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
    {.module = &posting_content_module, .state = POSTING_LINKED ? &posting_memory.shared_content : NULL,
     .state_bytes = sizeof(posting_content_state)},
};

static const ev_instance posting_editorial_instances[POSTING_EDITORIAL_INSTANCES] = {
    {.module = &posts_module, .state = POSTING_LINKED ? &posting_memory.posts : NULL, .state_bytes = sizeof(posts_state)},
    {.module = &publications_module, .state = POSTING_LINKED ? &posting_memory.publications : NULL,
     .state_bytes = sizeof(publications_state), .binds = posting_pub_binds, .bind_count = 11},
    {.module = &schedule_module, .state = POSTING_LINKED ? &posting_memory.schedule : NULL, .state_bytes = sizeof(schedule_state)},
    {.module = &editorial_rules_module, .state = POSTING_LINKED ? &posting_memory.rules : NULL, .state_bytes = sizeof(editorial_rules_state)},
    {.module = &drafting_module, .state = POSTING_LINKED ? &posting_memory.drafting : NULL, .state_bytes = sizeof(drafting_state)},
    {.module = &posting_ask_module, .state = POSTING_LINKED ? &posting_memory.tool_ask : NULL, .state_bytes = sizeof(posting_ask_state)},
    {.module = &posting_alerts_module, .state = POSTING_LINKED ? &posting_memory.alerts : NULL,
     .state_bytes = sizeof(posting_alerts_state), .binds = posting_alerts_binds, .bind_count = 16},
    {.module = &posting_view_module},
    {.module = &posting_watch_module},
    {.module = &declare_module, .state = POSTING_LINKED ? &posting_memory.editorial_declare : NULL,
     .initial = &posting_editorial_declare_initial, .state_bytes = sizeof(declare_state)},
    {.module = &call_7_module, .state = POSTING_LINKED ? &posting_memory.editorial_call : NULL, .state_bytes = sizeof(call_state)},
    {.module = &posting_setup_module, .state = POSTING_LINKED ? &posting_memory.editorial_setup : NULL,
     .state_bytes = sizeof(posting_setup_state)},
    {.module = &pub_marks_module, .state = POSTING_LINKED ? &posting_memory.pub_marks : NULL,
     .state_bytes = sizeof(pub_marks_state)},
    {.module = &pub_follow_module, .state = POSTING_LINKED ? &posting_memory.pub_follow : NULL,
     .state_bytes = sizeof(pub_follow_state)},
    {.module = &week_batch_module, .state = POSTING_LINKED ? &posting_memory.week_batch : NULL,
     .state_bytes = sizeof(week_batch_state)},
    {.module = &form_setup_module},
    {.module = &posting_compose_module},
    {.module = &posting_facts_module, .state = POSTING_LINKED ? &posting_memory.facts : NULL,
     .state_bytes = sizeof(posting_facts_state)},
    {.module = &notices_module, .state = POSTING_LINKED ? &posting_memory.notices : NULL, .state_bytes = sizeof(notices_state),
     .binds = posting_notices_binds, .bind_count = 7},
    {.module = &notice_setup_module},
};

static const ev_instance posting_channels_instances[POSTING_CHANNELS_INSTANCES] = {
    {.module = &chan_sync_module, .state = POSTING_LINKED ? &posting_memory.chan_sync : NULL, .state_bytes = sizeof(chan_sync_state),
     .binds = posting_sync_binds, .bind_count = 7},
    {.module = &chan_watch_module, .state = POSTING_LINKED ? &posting_memory.chan_watch : NULL, .state_bytes = sizeof(chan_watch_state),
     .binds = posting_watch_binds, .bind_count = 6},
    {.module = &outcall_module, .state = POSTING_LINKED ? &posting_memory.outcall : NULL, .initial = &posting_outcall_initial,
     .state_bytes = sizeof(outcall_state)},
    {.module = &telegram_module, .state = POSTING_LINKED ? &posting_memory.telegram : NULL, .state_bytes = sizeof(telegram_state)},
    {.module = &viber_module},
    {.module = &viber_2_module, .state = POSTING_LINKED ? &posting_memory.viber : NULL, .state_bytes = sizeof(viber_state)},
    {.module = &facebook_module, .state = POSTING_LINKED ? &posting_memory.facebook : NULL, .state_bytes = sizeof(facebook_state)},
    {.module = &instagram_module},
    {.module = &instagram_2_module, .state = POSTING_LINKED ? &posting_memory.instagram : NULL, .state_bytes = sizeof(instagram_state)},
    {.module = &gbp_module, .state = POSTING_LINKED ? &posting_memory.gbp : NULL, .state_bytes = sizeof(gbp_state)},
    {.module = &chan_setup_module, .state = POSTING_LINKED ? &posting_memory.channels_setup : NULL,
     .state_bytes = sizeof(chan_setup_state)},
    {.module = &declare_module, .state = POSTING_LINKED ? &posting_memory.channels_declare : NULL,
     .initial = &posting_channels_declare_initial, .state_bytes = sizeof(declare_state)},
    {.module = &call_7_module, .state = POSTING_LINKED ? &posting_memory.channels_call : NULL, .state_bytes = sizeof(call_state)},
    {.module = &chan_keys_module, .state = POSTING_LINKED ? &posting_memory.channels_keys : NULL,
     .state_bytes = sizeof(chan_keys_state)},
    {.module = &chan_sends_module, .state = POSTING_LINKED ? &posting_memory.chan_sends : NULL, .state_bytes = sizeof(chan_sends_state)},
    {.module = &notice_send_module, .state = POSTING_LINKED ? &posting_memory.notice_send : NULL, .state_bytes = sizeof(notice_send_state),
     .binds = posting_notice_send_binds, .bind_count = 2},
    {.module = &chan_picture_module, .state = POSTING_LINKED ? &posting_memory.chan_picture : NULL, .state_bytes = sizeof(chan_picture_state)},
};

static const ev_instance posting_assist_instances[POSTING_ASSIST_INSTANCES] = {
    {.module = &desk_jobs_module, .state = POSTING_LINKED ? &posting_memory.desk_jobs : NULL, .state_bytes = sizeof(desk_jobs_state),
     .binds = posting_assist_binds, .bind_count = 1},
    {.module = &manual_module, .state = POSTING_LINKED ? &posting_memory.manual : NULL, .state_bytes = sizeof(manual_state),
     .binds = posting_assist_binds, .bind_count = 1},
    {.module = &desk_ask_module, .state = POSTING_LINKED ? &posting_memory.desk_ask : NULL, .state_bytes = sizeof(desk_ask_state)},
    {.module = &declare_module, .state = POSTING_LINKED ? &posting_memory.assist_declare : NULL,
     .initial = &posting_assist_declare_initial, .state_bytes = sizeof(declare_state)},
    {.module = &call_7_module, .state = POSTING_LINKED ? &posting_memory.assist_call : NULL, .state_bytes = sizeof(call_state)},
    {.module = &desk_setup_module, .state = POSTING_LINKED ? &posting_memory.assist_setup : NULL,
     .state_bytes = sizeof(desk_setup_state)},
    {.module = &manual_ask_module, .state = POSTING_LINKED ? &posting_memory.manual_ask : NULL,
     .state_bytes = sizeof(manual_ask_state), .binds = posting_manual_ask_binds, .bind_count = 4},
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

#endif
