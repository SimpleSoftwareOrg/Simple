#include <stddef.h>
#include <string.h>

#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/shared/posting_content/src/posting_content_glue.h"

static void posting_content_book_thunk_draft(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_post_drafted event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    posting_content_book_on_draft(state, head, &event, tail);
}

static void posting_content_book_thunk_stale(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_post_stale event;
    memcpy(&event, payload, sizeof event);
    posting_content_book_on_stale(state, head, &event);
}

static void posting_content_book_thunk_appr(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_post_approved event;
    memcpy(&event, payload, sizeof event);
    posting_content_book_on_appr(state, head, &event);
}

static void posting_content_book_thunk_sched(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_post_scheduled event;
    memcpy(&event, payload, sizeof event);
    posting_content_book_on_sched(state, head, &event);
}

static void posting_content_book_thunk_missed(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_post_missed event;
    memcpy(&event, payload, sizeof event);
    posting_content_book_on_missed(state, head, &event);
}

static void posting_content_book_thunk_rej(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_post_rejected event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    posting_content_book_on_rej(state, head, &event, tail);
}

static void posting_content_book_thunk_wdr(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_post_withdrawn event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    posting_content_book_on_wdr(state, head, &event, tail);
}

static void posting_content_book_thunk_pdue(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_pub_due event;
    memcpy(&event, payload, sizeof event);
    posting_content_book_on_pdue(state, head, &event);
}

static void posting_content_book_thunk_pflt(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_pub_in_flight event;
    memcpy(&event, payload, sizeof event);
    posting_content_book_on_pflt(state, head, &event);
}

static void posting_content_book_thunk_plive(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_pub_live event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    posting_content_book_on_plive(state, head, &event, tail);
}

static void posting_content_book_thunk_pfail(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_pub_failed event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    posting_content_book_on_pfail(state, head, &event, tail);
}

static void posting_content_book_thunk_punk(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_pub_unknown event;
    memcpy(&event, payload, sizeof event);
    posting_content_book_on_punk(state, head, &event);
}

static void posting_content_book_thunk_pwait(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_pub_waits_person event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    posting_content_book_on_pwait(state, head, &event, tail);
}

static void posting_content_book_thunk_follow(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_pub_follow_op event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    posting_content_book_on_follow(state, head, &event, tail);
}

static void posting_content_book_thunk_closed(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_pub_follow_closed event;
    memcpy(&event, payload, sizeof event);
    posting_content_book_on_closed(state, head, &event);
}

static void posting_content_book_thunk_alert(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_pub_follow_alert event;
    memcpy(&event, payload, sizeof event);
    posting_content_book_on_alert(state, head, &event);
}

static void posting_content_book_thunk_cset(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_channel_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    posting_content_book_on_cset(state, head, &event, tail);
}

static void posting_content_book_thunk_cdesc(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_channel_desc event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    posting_content_book_on_cdesc(state, head, &event, tail);
}

static void posting_content_book_thunk_rset(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_route_set event;
    memcpy(&event, payload, sizeof event);
    posting_content_book_on_rset(state, head, &event);
}

static void posting_content_book_thunk_rids(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_route_ids_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    posting_content_book_on_rids(state, head, &event, tail);
}

static void posting_content_book_thunk_rstory(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_route_story_set event; memcpy(&event, payload, sizeof event); posting_content_book_on_rstory(state, head, &event);
}

static void posting_content_book_thunk_account(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_channel_account event; memcpy(&event, payload, sizeof event); posting_content_book_on_account(state, head, &event);
}

static void posting_content_book_thunk_rform(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_route_form_set event;
    memcpy(&event, payload, sizeof event);
    posting_content_book_on_rform(state, head, &event);
}

static void posting_content_book_thunk_iform(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_image_form_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    posting_content_book_on_iform(state, head, &event, tail);
}

static void posting_content_book_thunk_names(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_post_names_set event;
    memcpy(&event, payload, sizeof event);
    posting_content_book_on_names(state, head, &event);
}

static void posting_content_book_thunk_ibase(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_image_base_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    posting_content_book_on_ibase(state, head, &event, tail);
}

static void posting_content_book_thunk_zone(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_rule_zone_set event;
    memcpy(&event, payload, sizeof event);
    posting_content_book_on_zone(state, head, &event);
}

static void posting_content_book_thunk_limit(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_missed_limit_set event;
    memcpy(&event, payload, sizeof event);
    posting_content_book_on_limit(state, head, &event);
}

static void posting_content_book_thunk_quiet(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_rule_quiet_date event;
    memcpy(&event, payload, sizeof event);
    posting_content_book_on_quiet(state, head, &event);
}

static void posting_content_book_thunk_unquiet(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_rule_quiet_date event;
    memcpy(&event, payload, sizeof event);
    posting_content_book_on_unquiet(state, head, &event);
}

static void posting_content_book_thunk_cadence(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_rule_cadence_set event;
    memcpy(&event, payload, sizeof event);
    posting_content_book_on_cadence(state, head, &event);
}

static void posting_content_book_thunk_switch(void *state, const ev_head *head, const unsigned char *payload) {
    channels_switch_set event;
    memcpy(&event, payload, sizeof event);
    posting_content_book_on_switch(state, head, &event);
}

static void posting_content_book_thunk_eset(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_event_set event;
    memcpy(&event, payload, sizeof event);
    posting_content_book_on_eset(state, head, &event);
}

static void posting_content_book_thunk_ename(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_put_name event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    posting_content_book_on_ename(state, head, &event, tail);
}

static void posting_content_book_thunk_eslug(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_put_name event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    posting_content_book_on_eslug(state, head, &event, tail);
}

static void posting_content_book_thunk_edrop(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_drop_event event;
    memcpy(&event, payload, sizeof event);
    posting_content_book_on_edrop(state, head, &event);
}

static void posting_content_book_thunk_ebody(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_event_content_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    posting_content_book_on_ebody(state, head, &event, tail);
}

static void posting_content_book_thunk_etix(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_event_tickets_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    posting_content_book_on_etix(state, head, &event, tail);
}

static void posting_content_book_thunk_pics(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_post_images_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    posting_content_book_on_pics(state, head, &event, tail);
}

static void posting_content_book_thunk_eimg(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_event_images_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    posting_content_book_on_eimg(state, head, &event, tail);
}

static void posting_content_book_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    channels_started event;
    memcpy(&event, payload, sizeof event);
    posting_content_book_on_started(state, head, &event);
}

static void posting_content_book_thunk_go(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_go event;
    memcpy(&event, payload, sizeof event);
    posting_content_book_on_go(state, head, &event);
}

static void posting_content_book_thunk_ended(void *state, const ev_head *head, const unsigned char *payload) {
    channels_ended event;
    memcpy(&event, payload, sizeof event);
    posting_content_book_on_ended(state, head, &event);
}

static void posting_content_book_thunk_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    posting_content_book_on_tick(state, head, &event);
}

static void posting_content_book_thunk_role(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_posting_editor_set event;
    memcpy(&event, payload, sizeof event);
    posting_content_book_on_role(state, head, &event);
}

static const ev_fold posting_content_book_folds[] = {
    {.kind = EDITORIAL_POST_DRAFTED, .least = sizeof(editorial_post_drafted),
     .entry = &editorial_post_drafted_entry, .fold = posting_content_book_thunk_draft},
    {.kind = EDITORIAL_POST_STALE, .least = sizeof(editorial_post_stale),
     .entry = &editorial_post_stale_entry, .fold = posting_content_book_thunk_stale},
    {.kind = EDITORIAL_POST_APPROVED, .least = sizeof(editorial_post_approved),
     .entry = &editorial_post_approved_entry, .fold = posting_content_book_thunk_appr},
    {.kind = EDITORIAL_POST_SCHEDULED, .least = sizeof(editorial_post_scheduled),
     .entry = &editorial_post_scheduled_entry, .fold = posting_content_book_thunk_sched},
    {.kind = EDITORIAL_POST_MISSED, .least = sizeof(editorial_post_missed),
     .entry = &editorial_post_missed_entry, .fold = posting_content_book_thunk_missed},
    {.kind = EDITORIAL_POST_REJECTED, .least = sizeof(editorial_post_rejected),
     .entry = &editorial_post_rejected_entry, .fold = posting_content_book_thunk_rej},
    {.kind = EDITORIAL_POST_WITHDRAWN, .least = sizeof(editorial_post_withdrawn),
     .entry = &editorial_post_withdrawn_entry, .fold = posting_content_book_thunk_wdr},
    {.kind = EDITORIAL_PUB_DUE, .least = sizeof(editorial_pub_due),
     .entry = &editorial_pub_due_entry, .fold = posting_content_book_thunk_pdue},
    {.kind = EDITORIAL_PUB_IN_FLIGHT, .least = sizeof(editorial_pub_in_flight),
     .entry = &editorial_pub_in_flight_entry, .fold = posting_content_book_thunk_pflt},
    {.kind = EDITORIAL_PUB_LIVE, .least = sizeof(editorial_pub_live),
     .entry = &editorial_pub_live_entry, .fold = posting_content_book_thunk_plive},
    {.kind = EDITORIAL_PUB_FAILED, .least = sizeof(editorial_pub_failed),
     .entry = &editorial_pub_failed_entry, .fold = posting_content_book_thunk_pfail},
    {.kind = EDITORIAL_PUB_UNKNOWN, .least = sizeof(editorial_pub_unknown),
     .entry = &editorial_pub_unknown_entry, .fold = posting_content_book_thunk_punk},
    {.kind = EDITORIAL_PUB_WAITS_PERSON, .least = sizeof(editorial_pub_waits_person),
     .entry = &editorial_pub_waits_person_entry, .fold = posting_content_book_thunk_pwait},
    {.kind = EDITORIAL_PUB_FOLLOW_OP, .least = sizeof(editorial_pub_follow_op),
     .entry = &editorial_pub_follow_op_entry, .fold = posting_content_book_thunk_follow},
    {.kind = EDITORIAL_PUB_FOLLOW_CLOSED, .least = sizeof(editorial_pub_follow_closed),
     .entry = &editorial_pub_follow_closed_entry, .fold = posting_content_book_thunk_closed},
    {.kind = EDITORIAL_PUB_FOLLOW_ALERT, .least = sizeof(editorial_pub_follow_alert),
     .entry = &editorial_pub_follow_alert_entry, .fold = posting_content_book_thunk_alert},
    {.kind = EDITORIAL_POSTING_EDITOR_SET, .least = sizeof(editorial_posting_editor_set),
     .entry = &editorial_posting_editor_set_entry, .fold = posting_content_book_thunk_role},
    {.kind = EDITORIAL_CHANNEL_SET, .least = sizeof(editorial_channel_set),
     .entry = &editorial_channel_set_entry, .fold = posting_content_book_thunk_cset},
    {.kind = EDITORIAL_CHANNEL_DESC, .least = sizeof(editorial_channel_desc),
     .entry = &editorial_channel_desc_entry, .fold = posting_content_book_thunk_cdesc},
    {.kind = EDITORIAL_ROUTE_SET, .least = sizeof(editorial_route_set),
     .entry = &editorial_route_set_entry, .fold = posting_content_book_thunk_rset},
    {.kind = EDITORIAL_ROUTE_IDS_SET, .least = sizeof(editorial_route_ids_set),
     .entry = &editorial_route_ids_set_entry, .fold = posting_content_book_thunk_rids},
    {.kind = EDITORIAL_ROUTE_STORY_SET, .least = sizeof(editorial_route_story_set),
     .entry = &editorial_route_story_set_entry, .fold = posting_content_book_thunk_rstory},
    {.kind = EDITORIAL_CHANNEL_ACCOUNT, .least = sizeof(editorial_channel_account),
     .entry = &editorial_channel_account_entry, .fold = posting_content_book_thunk_account},
    {.kind = EDITORIAL_POST_IMAGES_SET, .least = sizeof(editorial_post_images_set),
     .entry = &editorial_post_images_set_entry, .fold = posting_content_book_thunk_pics},
    {.kind = EDITORIAL_POST_NAMES_SET, .least = sizeof(editorial_post_names_set),
     .entry = &editorial_post_names_set_entry, .fold = posting_content_book_thunk_names},
    {.kind = EDITORIAL_IMAGE_BASE_SET, .least = sizeof(editorial_image_base_set),
     .entry = &editorial_image_base_set_entry, .fold = posting_content_book_thunk_ibase},
    {.kind = EDITORIAL_ROUTE_FORM_SET, .least = sizeof(editorial_route_form_set),
     .entry = &editorial_route_form_set_entry, .fold = posting_content_book_thunk_rform},
    {.kind = EDITORIAL_IMAGE_FORM_SET, .least = sizeof(editorial_image_form_set),
     .entry = &editorial_image_form_set_entry, .fold = posting_content_book_thunk_iform},
    {.kind = EDITORIAL_RULE_ZONE_SET, .least = sizeof(editorial_rule_zone_set),
     .entry = &editorial_rule_zone_set_entry, .fold = posting_content_book_thunk_zone},
    {.kind = EDITORIAL_MISSED_LIMIT_SET, .least = sizeof(editorial_missed_limit_set), .entry = &editorial_missed_limit_set_entry,
     .fold = posting_content_book_thunk_limit},
    {.kind = EDITORIAL_RULE_QUIET_DATE_SET, .least = sizeof(editorial_rule_quiet_date), .entry = &editorial_rule_quiet_date_set_entry,
     .fold = posting_content_book_thunk_quiet},
    {.kind = EDITORIAL_RULE_QUIET_DATE_REMOVED, .least = sizeof(editorial_rule_quiet_date), .entry = &editorial_rule_quiet_date_removed_entry,
     .fold = posting_content_book_thunk_unquiet},
    {.kind = EDITORIAL_RULE_CADENCE_SET, .least = sizeof(editorial_rule_cadence_set), .entry = &editorial_rule_cadence_set_entry,
     .fold = posting_content_book_thunk_cadence},
    {.kind = CHANNELS_SWITCH_SET, .least = sizeof(channels_switch_set), .entry = &channels_switch_set_entry,
     .fold = posting_content_book_thunk_switch},
    {.kind = CHANNELS_STARTED, .least = sizeof(channels_started), .entry = &channels_started_entry, .fold = posting_content_book_thunk_started},
    {.kind = CHANNELS_ENDED, .least = sizeof(channels_ended), .entry = &channels_ended_entry, .fold = posting_content_book_thunk_ended},
    {.kind = CHANNELS_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .fold = posting_content_book_thunk_tick},
    {.kind = EDITORIAL_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .fold = posting_content_book_thunk_tick},
    {.kind = POSTING_FOREIGN_CALENDAR_EVENT_SET, .least = sizeof(calendar_event_set),
     .entry = &calendar_event_set_entry, .fold = posting_content_book_thunk_eset},
    {.kind = POSTING_FOREIGN_CALENDAR_EVENT_NAMED, .least = sizeof(calendar_put_name),
     .entry = &calendar_event_named_entry, .fold = posting_content_book_thunk_ename},
    {.kind = POSTING_FOREIGN_CALENDAR_EVENT_SLUGGED, .least = sizeof(calendar_put_name),
     .entry = &calendar_event_slugged_entry, .fold = posting_content_book_thunk_eslug},
    {.kind = POSTING_FOREIGN_CALENDAR_EVENT_REMOVED, .least = sizeof(calendar_drop_event),
     .entry = &calendar_event_removed_entry, .fold = posting_content_book_thunk_edrop},
    {.kind = POSTING_FOREIGN_CALENDAR_EVENT_CONTENT_SET, .least = sizeof(calendar_event_content_set),
     .entry = &calendar_event_content_set_entry, .fold = posting_content_book_thunk_ebody},
    {.kind = POSTING_FOREIGN_CALENDAR_EVENT_TICKETS_SET, .least = sizeof(calendar_event_tickets_set),
     .entry = &calendar_event_tickets_set_entry, .fold = posting_content_book_thunk_etix},
    {.kind = POSTING_FOREIGN_CALENDAR_EVENT_IMAGES_SET, .least = sizeof(calendar_event_images_set),
     .entry = &calendar_event_images_set_entry, .fold = posting_content_book_thunk_eimg},
    {.kind = CHANNELS_OUTCALL_GO, .least = sizeof(outcall_go), .entry = &outcall_go_entry, .fold = posting_content_book_thunk_go},
};

static const ev_selector posting_content_selectors[] = {
    {.name = "posting.content", .offset = 0, .bytes = sizeof(posting_content_state),
     .folds = posting_content_book_folds,
     .fold_count = sizeof posting_content_book_folds / sizeof posting_content_book_folds[0]},
};

const ev_module posting_content_module = {
    .name = "posting.content",
    .selectors = posting_content_selectors,
    .selector_count = sizeof posting_content_selectors / sizeof posting_content_selectors[0],
    .state_bytes = sizeof(posting_content_state),
};
