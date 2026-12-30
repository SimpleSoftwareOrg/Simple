#include <stddef.h>
#include <string.h>

#include "systems/posting/editorial/drafting/src/drafting_internal.h"
#include "systems/posting/foreign/posting_foreign.h"

static void drafting_state_thunk_cal_set(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_event_set event; memcpy(&event, payload, sizeof event); drafting_state_on_cal_set(state, head, &event);
}
static void drafting_state_thunk_cal_name(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_put_name event; memcpy(&event, payload, sizeof event); uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed}; drafting_state_on_cal_name(state, head, &event, tail);
}
static void drafting_state_thunk_cal_slug(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_put_name event; memcpy(&event, payload, sizeof event); uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed}; drafting_state_on_cal_slug(state, head, &event, tail);
}
static void drafting_state_thunk_cal_drop(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_drop_event event; memcpy(&event, payload, sizeof event); drafting_state_on_cal_drop(state, head, &event);
}
static void drafting_state_thunk_cal_body(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_event_content_set event; memcpy(&event, payload, sizeof event); uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed}; drafting_state_on_cal_body(state, head, &event, tail);
}
static void drafting_state_thunk_cal_tix(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_event_tickets_set event; memcpy(&event, payload, sizeof event); uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed}; drafting_state_on_cal_tix(state, head, &event, tail);
}
static void drafting_state_thunk_cal_img(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_event_images_set event; memcpy(&event, payload, sizeof event); uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed}; drafting_state_on_cal_img(state, head, &event, tail);
}
static void drafting_state_thunk_route(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_route_set event; memcpy(&event, payload, sizeof event); drafting_state_on_route(state, head, &event);
}
static void drafting_state_thunk_channel(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_channel_set event; memcpy(&event, payload, sizeof event); uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed}; drafting_state_on_channel(state, head, &event, tail);
}
static void drafting_state_thunk_window(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_planning_window_set event; memcpy(&event, payload, sizeof event); drafting_state_on_window(state, head, &event);
}
static void drafting_state_thunk_zone(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_rule_zone_set event; memcpy(&event, payload, sizeof event); drafting_state_on_zone(state, head, &event);
}
static void drafting_state_thunk_post_draft(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_post_drafted event; memcpy(&event, payload, sizeof event); uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed}; drafting_state_on_post_draft(state, head, &event, tail);
}
static void drafting_state_thunk_post_stale(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_post_stale event; memcpy(&event, payload, sizeof event); drafting_state_on_post_stale(state, head, &event);
}
static void drafting_state_thunk_post_appr(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_post_approved event; memcpy(&event, payload, sizeof event); drafting_state_on_post_appr(state, head, &event);
}
static void drafting_state_thunk_post_sched(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_post_scheduled event; memcpy(&event, payload, sizeof event); drafting_state_on_post_sched(state, head, &event);
}
static void drafting_state_thunk_post_rej(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_post_rejected event; memcpy(&event, payload, sizeof event); uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed}; drafting_state_on_post_rej(state, head, &event, tail);
}
static void drafting_state_thunk_post_wdr(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_post_withdrawn event; memcpy(&event, payload, sizeof event); uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed}; drafting_state_on_post_wdr(state, head, &event, tail);
}
static void drafting_state_thunk_pub_due(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_pub_due event; memcpy(&event, payload, sizeof event); drafting_state_on_pub_due(state, head, &event);
}
static void drafting_state_thunk_pub_live(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_pub_live event; memcpy(&event, payload, sizeof event); uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed}; drafting_state_on_pub_live(state, head, &event, tail);
}
static void drafting_state_thunk_pub_closed(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_pub_follow_closed event; memcpy(&event, payload, sizeof event); drafting_state_on_pub_closed(state, head, &event);
}
static void drafting_state_thunk_pub_attn(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_pub_attention event; memcpy(&event, payload, sizeof event); drafting_state_on_pub_attn(state, head, &event);
}
static void drafting_state_thunk_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event; memcpy(&event, payload, sizeof event); drafting_state_on_tick(state, head, &event);
}
static void drafting_state_thunk_wake(void *state, const ev_head *head, const unsigned char *payload) {
    clock_wake event; memcpy(&event, payload, sizeof event); drafting_state_on_wake(state, head, &event);
}
static void drafting_thunk_cal_set(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    calendar_event_set event; memcpy(&event, payload, sizeof event); drafting_on_cal_set(view, head, &event, out);
}
static void drafting_thunk_cal_name(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    calendar_put_name event; memcpy(&event, payload, sizeof event); drafting_on_cal_name(view, head, &event, out);
}
static void drafting_thunk_cal_slug(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    calendar_put_name event; memcpy(&event, payload, sizeof event); drafting_on_cal_slug(view, head, &event, out);
}
static void drafting_thunk_cal_drop(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    calendar_drop_event event; memcpy(&event, payload, sizeof event); drafting_on_cal_drop(view, head, &event, out);
}
static void drafting_thunk_cal_body(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    calendar_event_content_set event; memcpy(&event, payload, sizeof event); drafting_on_cal_body(view, head, &event, out);
}
static void drafting_thunk_cal_tix(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    calendar_event_tickets_set event; memcpy(&event, payload, sizeof event); drafting_on_cal_tix(view, head, &event, out);
}
static void drafting_thunk_cal_img(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    calendar_event_images_set event; memcpy(&event, payload, sizeof event); drafting_on_cal_img(view, head, &event, out);
}
static void drafting_thunk_route(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    editorial_route_set event; memcpy(&event, payload, sizeof event); drafting_on_route(view, head, &event, out);
}
static void drafting_thunk_channel(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    editorial_channel_set event; memcpy(&event, payload, sizeof event); drafting_on_channel(view, head, &event, out);
}
static void drafting_thunk_window(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    editorial_planning_window_set event; memcpy(&event, payload, sizeof event); drafting_on_window(view, head, &event, out);
}
static void drafting_thunk_ids(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    editorial_route_ids_set event; memcpy(&event, payload, sizeof event); drafting_on_ids(view, head, &event, out);
}
static void drafting_thunk_account(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    editorial_channel_account event; memcpy(&event, payload, sizeof event); drafting_on_account(view, head, &event, out);
}
static void drafting_thunk_desc(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    editorial_channel_desc event; memcpy(&event, payload, sizeof event); drafting_on_desc(view, head, &event, out);
}
static void drafting_thunk_story(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    editorial_route_story_set event; memcpy(&event, payload, sizeof event); drafting_on_story(view, head, &event, out);
}
static void drafting_thunk_base(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    editorial_image_base_set event; memcpy(&event, payload, sizeof event); drafting_on_base(view, head, &event, out);
}
static void drafting_thunk_prefix(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    editorial_image_form_set event; memcpy(&event, payload, sizeof event); drafting_on_prefix(view, head, &event, out);
}
static void drafting_thunk_term_added(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    editorial_rule_term event; memcpy(&event, payload, sizeof event); drafting_on_term_added(view, head, &event, out);
}
static void drafting_thunk_cadence(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    editorial_rule_cadence_set event; memcpy(&event, payload, sizeof event); drafting_on_cadence(view, head, &event, out);
}
static void drafting_thunk_started(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    ev_started event; memcpy(&event, payload, sizeof event); drafting_on_started(view, head, &event, out);
}
static void drafting_thunk_form(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    editorial_route_form_set event; memcpy(&event, payload, sizeof event); drafting_on_form(view, head, &event, out);
}
static void drafting_thunk_zone(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    editorial_rule_zone_set event; memcpy(&event, payload, sizeof event); drafting_on_zone(view, head, &event, out);
}
static void drafting_thunk_pub_live(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    editorial_pub_live event; memcpy(&event, payload, sizeof event); drafting_on_pub_live(view, head, &event, out);
}
static void drafting_thunk_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    clock_tick event; memcpy(&event, payload, sizeof event); drafting_on_tick(view, head, &event, out);
}

static const ev_emit drafting_set_emits[] = {
    {.kind = EDITORIAL_DRAFT_WANTED, .most = DRAFTING_TICK_BATCH_MAX, .entry = &editorial_draft_wanted_entry},
    {.kind = EDITORIAL_EDIT_WANTED, .most = DRAFTING_TICK_BATCH_MAX, .entry = &editorial_edit_wanted_entry},
    {.kind = EDITORIAL_STALE_WANTED, .most = DRAFTING_ACTION_BATCH_MAX, .entry = &editorial_stale_wanted_entry},
    {.kind = EDITORIAL_WITHDRAW_WANTED, .most = DRAFTING_ACTION_BATCH_MAX, .entry = &editorial_withdraw_wanted_entry},
    {.kind = EDITORIAL_PUB_ATTENTION_NEEDED, .most = DRAFTING_ACTION_BATCH_MAX, .entry = &editorial_pub_attention_needed_entry},
    {.kind = EDITORIAL_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};
static const ev_emit drafting_name_emits[] = {
    {.kind = EDITORIAL_DRAFT_WANTED, .most = DRAFTING_TICK_BATCH_MAX, .entry = &editorial_draft_wanted_entry},
    {.kind = EDITORIAL_EDIT_WANTED, .most = DRAFTING_TICK_BATCH_MAX, .entry = &editorial_edit_wanted_entry},
    {.kind = EDITORIAL_STALE_WANTED, .most = DRAFTING_ACTION_BATCH_MAX, .entry = &editorial_stale_wanted_entry},
    {.kind = EDITORIAL_PUB_ATTENTION_NEEDED, .most = DRAFTING_ACTION_BATCH_MAX,
     .entry = &editorial_pub_attention_needed_entry},
    {.kind = EDITORIAL_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};
static const ev_emit drafting_change_emits[] = {
    {.kind = EDITORIAL_EDIT_WANTED, .most = DRAFTING_TICK_BATCH_MAX, .entry = &editorial_edit_wanted_entry},
    {.kind = EDITORIAL_STALE_WANTED, .most = DRAFTING_ACTION_BATCH_MAX, .entry = &editorial_stale_wanted_entry},
    {.kind = EDITORIAL_PUB_ATTENTION_NEEDED, .most = DRAFTING_ACTION_BATCH_MAX,
     .entry = &editorial_pub_attention_needed_entry},
    {.kind = EDITORIAL_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};
static const ev_emit drafting_drop_emits[] = {
    {.kind = EDITORIAL_WITHDRAW_WANTED, .most = DRAFTING_ACTION_BATCH_MAX, .entry = &editorial_withdraw_wanted_entry},
    {.kind = EDITORIAL_PUB_ATTENTION_NEEDED, .most = DRAFTING_ACTION_BATCH_MAX, .entry = &editorial_pub_attention_needed_entry},
    {.kind = EDITORIAL_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};
static const ev_emit drafting_route_emits[] = {
    {.kind = EDITORIAL_STALE_WANTED, .most = DRAFTING_ACTION_BATCH_MAX, .entry = &editorial_stale_wanted_entry},
    {.kind = EDITORIAL_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};
static const ev_emit drafting_setup_emits[] = {
    {.kind = EDITORIAL_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};
static const ev_emit drafting_tick_emits[] = {
    {.kind = EDITORIAL_DRAFT_WANTED, .most = DRAFTING_TICK_BATCH_MAX, .entry = &editorial_draft_wanted_entry},
    {.kind = EDITORIAL_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
    {.kind = EDITORIAL_STALE_WANTED, .most = DRAFTING_CHECK_BATCH_MAX, .entry = &editorial_stale_wanted_entry},
    {.kind = EDITORIAL_PUB_ATTENTION_NEEDED, .most = DRAFTING_CHECK_BATCH_MAX,
     .entry = &editorial_pub_attention_needed_entry},
    {.kind = EDITORIAL_EDIT_WANTED, .most = DRAFTING_TICK_BATCH_MAX, .entry = &editorial_edit_wanted_entry},
};

static const ev_handler drafting_handlers[] = {
    {.kind = POSTING_FOREIGN_CALENDAR_EVENT_SET, .least = sizeof(calendar_event_set), .entry = &calendar_event_set_entry,
     .handle = drafting_thunk_cal_set, .emits = drafting_set_emits, .emit_count = 6},
    {.kind = POSTING_FOREIGN_CALENDAR_EVENT_NAMED, .least = sizeof(calendar_put_name), .entry = &calendar_event_named_entry,
     .handle = drafting_thunk_cal_name, .emits = drafting_name_emits, .emit_count = 5},
    {.kind = POSTING_FOREIGN_CALENDAR_EVENT_SLUGGED, .least = sizeof(calendar_put_name), .entry = &calendar_event_slugged_entry,
     .handle = drafting_thunk_cal_slug, .emits = drafting_change_emits, .emit_count = 4},
    {.kind = POSTING_FOREIGN_CALENDAR_EVENT_REMOVED, .least = sizeof(calendar_drop_event), .entry = &calendar_event_removed_entry,
     .handle = drafting_thunk_cal_drop, .emits = drafting_drop_emits, .emit_count = 3},
    {.kind = POSTING_FOREIGN_CALENDAR_EVENT_CONTENT_SET, .least = sizeof(calendar_event_content_set),
     .entry = &calendar_event_content_set_entry, .handle = drafting_thunk_cal_body, .emits = drafting_change_emits, .emit_count = 4},
    {.kind = POSTING_FOREIGN_CALENDAR_EVENT_TICKETS_SET, .least = sizeof(calendar_event_tickets_set),
     .entry = &calendar_event_tickets_set_entry, .handle = drafting_thunk_cal_tix, .emits = drafting_change_emits, .emit_count = 4},
    {.kind = POSTING_FOREIGN_CALENDAR_EVENT_IMAGES_SET, .least = sizeof(calendar_event_images_set),
     .entry = &calendar_event_images_set_entry, .handle = drafting_thunk_cal_img, .emits = drafting_change_emits, .emit_count = 4},
    {.kind = EDITORIAL_ROUTE_SET, .least = sizeof(editorial_route_set), .entry = &editorial_route_set_entry,
     .handle = drafting_thunk_route, .emits = drafting_route_emits, .emit_count = 2},
    {.kind = EDITORIAL_CHANNEL_SET, .least = sizeof(editorial_channel_set), .entry = &editorial_channel_set_entry,
     .handle = drafting_thunk_channel, .emits = drafting_route_emits, .emit_count = 2},
    {.kind = EDITORIAL_PLANNING_WINDOW_SET, .least = sizeof(editorial_planning_window_set),
     .entry = &editorial_planning_window_set_entry, .handle = drafting_thunk_window, .emits = drafting_setup_emits, .emit_count = 1},
    {.kind = EDITORIAL_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .handle = drafting_thunk_tick, .emits = drafting_tick_emits, .emit_count = 5},
    {.kind = EDITORIAL_PUB_LIVE, .least = sizeof(editorial_pub_live), .entry = &editorial_pub_live_entry,
     .handle = drafting_thunk_pub_live, .emits = drafting_setup_emits, .emit_count = 1},
    {.kind = EDITORIAL_ROUTE_IDS_SET, .least = sizeof(editorial_route_ids_set), .entry = &editorial_route_ids_set_entry,
     .handle = drafting_thunk_ids, .emits = drafting_setup_emits, .emit_count = 1},
    {.kind = EDITORIAL_CHANNEL_ACCOUNT, .least = sizeof(editorial_channel_account), .entry = &editorial_channel_account_entry,
     .handle = drafting_thunk_account, .emits = drafting_setup_emits, .emit_count = 1},
    {.kind = EDITORIAL_ROUTE_FORM_SET, .least = sizeof(editorial_route_form_set), .entry = &editorial_route_form_set_entry,
     .handle = drafting_thunk_form, .emits = drafting_route_emits, .emit_count = 2},
    {.kind = EDITORIAL_RULE_ZONE_SET, .least = sizeof(editorial_rule_zone_set), .entry = &editorial_rule_zone_set_entry,
     .handle = drafting_thunk_zone, .emits = drafting_route_emits, .emit_count = 2},
    {.kind = EDITORIAL_CHANNEL_DESC, .least = sizeof(editorial_channel_desc), .entry = &editorial_channel_desc_entry,
     .handle = drafting_thunk_desc, .emits = drafting_setup_emits, .emit_count = 1},
    {.kind = EDITORIAL_ROUTE_STORY_SET, .least = sizeof(editorial_route_story_set), .entry = &editorial_route_story_set_entry,
     .handle = drafting_thunk_story, .emits = drafting_setup_emits, .emit_count = 1},
    {.kind = EDITORIAL_IMAGE_BASE_SET, .least = sizeof(editorial_image_base_set), .entry = &editorial_image_base_set_entry,
     .handle = drafting_thunk_base, .emits = drafting_setup_emits, .emit_count = 1},
    {.kind = EDITORIAL_IMAGE_FORM_SET, .least = sizeof(editorial_image_form_set), .entry = &editorial_image_form_set_entry,
     .handle = drafting_thunk_prefix, .emits = drafting_setup_emits, .emit_count = 1},
    {.kind = EDITORIAL_RULE_TERM_ADDED, .least = sizeof(editorial_rule_term), .entry = &editorial_rule_term_added_entry,
     .handle = drafting_thunk_term_added, .emits = drafting_setup_emits, .emit_count = 1},
    {.kind = EDITORIAL_RULE_CADENCE_SET, .least = sizeof(editorial_rule_cadence_set), .entry = &editorial_rule_cadence_set_entry,
     .handle = drafting_thunk_cadence, .emits = drafting_setup_emits, .emit_count = 1},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .handle = drafting_thunk_started, .emits = drafting_setup_emits, .emit_count = 1},
};

static const ev_read drafting_reads[] = {
    {.selector = "editorial.drafting", .bytes = sizeof(drafting_state)},
    {.selector = "posting.content", .bytes = sizeof(posting_content_state)},
    {.selector = "editorial.rules", .bytes = sizeof(rules_state)},
    {.selector = "editorial.posts", .bytes = sizeof(posts_state)},
};

static const ev_fold drafting_state_folds[] = {
    {.kind = POSTING_FOREIGN_CALENDAR_EVENT_SET, .least = sizeof(calendar_event_set),
     .entry = &calendar_event_set_entry, .fold = drafting_state_thunk_cal_set},
    {.kind = POSTING_FOREIGN_CALENDAR_EVENT_NAMED, .least = sizeof(calendar_put_name),
     .entry = &calendar_event_named_entry, .fold = drafting_state_thunk_cal_name},
    {.kind = POSTING_FOREIGN_CALENDAR_EVENT_SLUGGED, .least = sizeof(calendar_put_name),
     .entry = &calendar_event_slugged_entry, .fold = drafting_state_thunk_cal_slug},
    {.kind = POSTING_FOREIGN_CALENDAR_EVENT_REMOVED, .least = sizeof(calendar_drop_event),
     .entry = &calendar_event_removed_entry, .fold = drafting_state_thunk_cal_drop},
    {.kind = POSTING_FOREIGN_CALENDAR_EVENT_CONTENT_SET, .least = sizeof(calendar_event_content_set),
     .entry = &calendar_event_content_set_entry, .fold = drafting_state_thunk_cal_body},
    {.kind = POSTING_FOREIGN_CALENDAR_EVENT_TICKETS_SET, .least = sizeof(calendar_event_tickets_set),
     .entry = &calendar_event_tickets_set_entry, .fold = drafting_state_thunk_cal_tix},
    {.kind = POSTING_FOREIGN_CALENDAR_EVENT_IMAGES_SET, .least = sizeof(calendar_event_images_set),
     .entry = &calendar_event_images_set_entry, .fold = drafting_state_thunk_cal_img},
    {.kind = EDITORIAL_ROUTE_SET, .least = sizeof(editorial_route_set),
     .entry = &editorial_route_set_entry, .fold = drafting_state_thunk_route},
    {.kind = EDITORIAL_CHANNEL_SET, .least = sizeof(editorial_channel_set),
     .entry = &editorial_channel_set_entry, .fold = drafting_state_thunk_channel},
    {.kind = EDITORIAL_PLANNING_WINDOW_SET, .least = sizeof(editorial_planning_window_set),
     .entry = &editorial_planning_window_set_entry, .fold = drafting_state_thunk_window},
    {.kind = EDITORIAL_RULE_ZONE_SET, .least = sizeof(editorial_rule_zone_set),
     .entry = &editorial_rule_zone_set_entry, .fold = drafting_state_thunk_zone},
    {.kind = EDITORIAL_POST_DRAFTED, .least = sizeof(editorial_post_drafted),
     .entry = &editorial_post_drafted_entry, .fold = drafting_state_thunk_post_draft},
    {.kind = EDITORIAL_POST_STALE, .least = sizeof(editorial_post_stale),
     .entry = &editorial_post_stale_entry, .fold = drafting_state_thunk_post_stale},
    {.kind = EDITORIAL_POST_APPROVED, .least = sizeof(editorial_post_approved),
     .entry = &editorial_post_approved_entry, .fold = drafting_state_thunk_post_appr},
    {.kind = EDITORIAL_POST_SCHEDULED, .least = sizeof(editorial_post_scheduled),
     .entry = &editorial_post_scheduled_entry, .fold = drafting_state_thunk_post_sched},
    {.kind = EDITORIAL_POST_REJECTED, .least = sizeof(editorial_post_rejected),
     .entry = &editorial_post_rejected_entry, .fold = drafting_state_thunk_post_rej},
    {.kind = EDITORIAL_POST_WITHDRAWN, .least = sizeof(editorial_post_withdrawn),
     .entry = &editorial_post_withdrawn_entry, .fold = drafting_state_thunk_post_wdr},
    {.kind = EDITORIAL_PUB_DUE, .least = sizeof(editorial_pub_due),
     .entry = &editorial_pub_due_entry, .fold = drafting_state_thunk_pub_due},
    {.kind = EDITORIAL_PUB_LIVE, .least = sizeof(editorial_pub_live),
     .entry = &editorial_pub_live_entry, .fold = drafting_state_thunk_pub_live},
    {.kind = EDITORIAL_PUB_ATTENTION_NEEDED, .least = sizeof(editorial_pub_attention),
     .entry = &editorial_pub_attention_needed_entry, .fold = drafting_state_thunk_pub_attn},
    {.kind = EDITORIAL_PUB_FOLLOW_CLOSED, .least = sizeof(editorial_pub_follow_closed),
     .entry = &editorial_pub_follow_closed_entry, .fold = drafting_state_thunk_pub_closed},
    {.kind = EDITORIAL_CLOCK_TICK, .least = sizeof(clock_tick),
     .entry = &clock_tick_entry, .fold = drafting_state_thunk_tick},
    {.kind = EDITORIAL_CLOCK_WAKE, .least = sizeof(clock_wake),
     .entry = &clock_wake_entry, .fold = drafting_state_thunk_wake},
};

static const ev_selector drafting_selectors[] = {
    {.name = "editorial.drafting", .offset = 0, .bytes = sizeof(drafting_state),
     .folds = drafting_state_folds, .fold_count = sizeof drafting_state_folds / sizeof drafting_state_folds[0]},
};

const ev_module drafting_module = {
    .name = "editorial.drafting",
    .handlers = drafting_handlers,
    .handler_count = sizeof drafting_handlers / sizeof drafting_handlers[0],
    .reads = drafting_reads,
    .read_count = sizeof drafting_reads / sizeof drafting_reads[0],
    .selectors = drafting_selectors,
    .selector_count = sizeof drafting_selectors / sizeof drafting_selectors[0],
    .state_bytes = sizeof(drafting_state),
    .scratch_bytes = sizeof(drafting_scratch),
};

const drafting_state *drafting_read_state(const ev_view *view) { return ev_view_state(view, 0, sizeof(drafting_state)); }

const posting_content_state *drafting_read_content(const ev_view *view) { return ev_view_state(view, 1, sizeof(posting_content_state)); }

const rules_state *drafting_read_rules(const ev_view *view) { enum { row = 2 }; return ev_view_state(view, row, sizeof(rules_state)); }

const posts_state *drafting_read_posts(const ev_view *view) { enum { row = 3 }; return ev_view_state(view, row, sizeof(posts_state)); }

unsigned char *drafting_emit_draft(ev_out *out, const editorial_draft_wanted *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_DRAFT_WANTED, EDITORIAL_DRAFT_WANTED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
unsigned char *drafting_emit_edit(ev_out *out, const editorial_draft_wanted *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_EDIT_WANTED, EDITORIAL_DRAFT_WANTED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
bool drafting_emit_stale(ev_out *out, const editorial_stale_wanted *event) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_STALE_WANTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
unsigned char *drafting_emit_withdraw(ev_out *out, const editorial_note_wanted *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_WITHDRAW_WANTED, EDITORIAL_NOTE_WANTED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
bool drafting_emit_attn(ev_out *out, const editorial_pub_attention *event) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_PUB_ATTENTION_NEEDED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
