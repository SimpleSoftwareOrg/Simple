#include <stddef.h>
#include <string.h>

#include "systems/posting/editorial/posting_alerts/src/posting_alerts_internal.h"

static void posting_alerts_list_thunk_post_drafted(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_post_drafted event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    posting_alerts_list_on_post_drafted(state, head, &event, tail);
}

static void posting_alerts_list_thunk_post_stale(void *state, const ev_head *head,
                                                           const unsigned char *payload) {
    editorial_post_stale event;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_post_stale(state, head, &event);
}

static void posting_alerts_list_thunk_post_names(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_post_names_set event;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_post_names(state, head, &event);
}

static void posting_alerts_list_thunk_post_approved(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_post_approved event;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_post_approved(state, head, &event);
}

static void posting_alerts_list_thunk_post_rejected(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_post_rejected event;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_post_rejected(state, head, &event);
}

static void posting_alerts_list_thunk_post_withdrawn(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_post_withdrawn event;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_post_withdrawn(state, head, &event);
}

static void posting_alerts_list_thunk_post_scheduled(void *state, const ev_head *head,
                                                     const unsigned char *payload) {
    editorial_post_scheduled event;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_post_scheduled(state, head, &event);
}

static void posting_alerts_list_thunk_post_missed(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_post_missed event;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_post_missed(state, head, &event);
}

static void posting_alerts_list_thunk_missed_limit(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_missed_limit_set event;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_missed_limit(state, head, &event);
}

static void posting_alerts_list_thunk_rt_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_rt_started(state, head, &event);
}

static void posting_alerts_list_thunk_pub_due(void *state, const ev_head *head,
                                                        const unsigned char *payload) {
    editorial_pub_due event;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_pub_due(state, head, &event);
}

static void posting_alerts_list_thunk_pub_live(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_pub_live event;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_pub_live(state, head, &event);
}

static void posting_alerts_list_thunk_pub_failed(void *state, const ev_head *head,
                                                           const unsigned char *payload) {
    editorial_pub_failed event;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_pub_failed(state, head, &event);
}

static void posting_alerts_list_thunk_pub_unknown(void *state, const ev_head *head,
                                                            const unsigned char *payload) {
    editorial_pub_unknown event;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_pub_unknown(state, head, &event);
}

static void posting_alerts_list_thunk_pub_waits(void *state, const ev_head *head,
                                                          const unsigned char *payload) {
    editorial_pub_waits_person event;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_pub_waits(state, head, &event);
}

static void posting_alerts_list_thunk_pub_attention(void *state, const ev_head *head,
                                                              const unsigned char *payload) {
    editorial_pub_attention event;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_pub_attention(state, head, &event);
}

static void posting_alerts_list_thunk_follow_alert(void *state, const ev_head *head,
                                                   const unsigned char *payload) {
    editorial_pub_follow_alert event;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_follow_alert(state, head, &event);
}

static void posting_alerts_list_thunk_follow_closed(void *state, const ev_head *head,
                                                    const unsigned char *payload) {
    editorial_pub_follow_closed event;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_follow_closed(state, head, &event);
}

static void posting_alerts_list_thunk_week_batch_released(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_week_batch_released event;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_week_batch_released(state, head, &event);
}

static void posting_alerts_list_thunk_channel_set(void *state, const ev_head *head,
                                                            const unsigned char *payload) {
    editorial_channel_set event;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_channel_set(state, head, &event);
}

static void posting_alerts_list_thunk_switch_set(void *state, const ev_head *head,
                                                           const unsigned char *payload) {
    channels_switch_set event;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_switch_set(state, head, &event);
}

static void posting_alerts_list_thunk_chan_alert(void *state, const ev_head *head,
                                                           const unsigned char *payload) {
    channels_alert event;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_chan_alert(state, head, &event);
}

static void posting_alerts_list_thunk_story_refused(void *state, const ev_head *head,
                                                    const unsigned char *payload) {
    channels_story_refused event;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_story_refused(state, head, &event);
}

static void posting_alerts_list_thunk_store_seen(void *state, const ev_head *head, const unsigned char *payload) {
    channels_store_seen event;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_store_seen(state, head, &event);
}

static void posting_alerts_list_thunk_chan_ended(void *state, const ev_head *head, const unsigned char *payload) {
    channels_ended event;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_chan_ended(state, head, &event);
}

static void posting_alerts_list_thunk_chan_confirmed(void *state, const ev_head *head,
                                                               const unsigned char *payload) {
    channels_confirmed event;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_chan_confirmed(state, head, &event);
}

static void posting_alerts_list_thunk_notice_ended(void *state, const ev_head *head, const unsigned char *payload) {
    channels_notice_ended event;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_notice_ended(state, head, &event);
}

static void posting_alerts_list_thunk_key_changed(void *state, const ev_head *head, const unsigned char *payload) {
    channels_key_changed event;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_key_changed(state, head, &event);
}

static void posting_alerts_list_thunk_notices_set(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_notices_set event;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_notices_set(state, head, &event);
}

static void posting_alerts_list_thunk_desk_cleared(void *state, const ev_head *head,
                                                  const unsigned char *payload) {
    editorial_desk_cleared event;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_desk_cleared(state, head, &event);
}

static void posting_alerts_list_thunk_desk_site_set(void *state, const ev_head *head,
                                                   const unsigned char *payload) {
    assist_desk_site_set event;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_desk_site_set(state, head, &event);
}

static void posting_alerts_list_thunk_manual_opened(void *state, const ev_head *head,
                                                              const unsigned char *payload) {
    assist_manual_opened event;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_manual_opened(state, head, &event);
}

static void posting_alerts_list_thunk_manual_alerted(void *state, const ev_head *head,
                                                               const unsigned char *payload) {
    assist_manual_alerted event;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_manual_alerted(state, head, &event);
}

static void posting_alerts_list_thunk_manual_link(void *state, const ev_head *head,
                                                            const unsigned char *payload) {
    assist_manual_link_recorded event;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_manual_link(state, head, &event);
}

static void posting_alerts_list_thunk_manual_closed(void *state, const ev_head *head,
                                                              const unsigned char *payload) {
    assist_manual_closed event;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_manual_closed(state, head, &event);
}

static void posting_alerts_list_thunk_job_opened(void *state, const ev_head *head,
                                                           const unsigned char *payload) {
    assist_job_opened event;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_job_opened(state, head, &event);
}

static void posting_alerts_list_thunk_job_reported(void *state, const ev_head *head,
                                                             const unsigned char *payload) {
    assist_job_reported event;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_job_reported(state, head, &event);
}

static void posting_alerts_list_thunk_lease_expired(void *state, const ev_head *head,
                                                              const unsigned char *payload) {
    assist_lease_expired event;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_lease_expired(state, head, &event);
}

static void posting_alerts_list_thunk_event_set(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_event_set event;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_event_set(state, head, &event);
}

static void posting_alerts_list_thunk_event_named(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_put_name event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    posting_alerts_list_on_event_named(state, head, &event, tail);
}

static void posting_alerts_list_thunk_event_removed(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_drop_event event;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_event_removed(state, head, &event);
}

static void posting_alerts_list_thunk_zone_set(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_rule_zone_set event;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_zone_set(state, head, &event);
}

static void posting_alerts_list_thunk_follow_op(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_pub_follow_op event;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_follow_op(state, head, &event);
}

static void posting_alerts_list_thunk_desc(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_channel_desc event;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_desc(state, head, &event);
}

static void posting_alerts_list_thunk_account(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_channel_account event;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_account(state, head, &event);
}

static const ev_fold posting_alerts_list_folds[] = {
    {.kind = EDITORIAL_CHANNEL_DESC, .least = sizeof(editorial_channel_desc),
     .entry = &editorial_channel_desc_entry, .fold = posting_alerts_list_thunk_desc},
    {.kind = EDITORIAL_CHANNEL_ACCOUNT, .least = sizeof(editorial_channel_account),
     .entry = &editorial_channel_account_entry, .fold = posting_alerts_list_thunk_account},
    {.kind = EDITORIAL_PUB_FOLLOW_OP, .least = sizeof(editorial_pub_follow_op),
     .entry = &editorial_pub_follow_op_entry, .fold = posting_alerts_list_thunk_follow_op},
    {.kind = POSTING_FOREIGN_CALENDAR_EVENT_SET, .least = sizeof(calendar_event_set),
     .entry = &calendar_event_set_entry, .fold = posting_alerts_list_thunk_event_set},
    {.kind = POSTING_FOREIGN_CALENDAR_EVENT_NAMED, .least = sizeof(calendar_put_name),
     .entry = &calendar_event_named_entry, .fold = posting_alerts_list_thunk_event_named},
    {.kind = POSTING_FOREIGN_CALENDAR_EVENT_REMOVED, .least = sizeof(calendar_drop_event),
     .entry = &calendar_event_removed_entry, .fold = posting_alerts_list_thunk_event_removed},
    {.kind = EDITORIAL_RULE_ZONE_SET, .least = sizeof(editorial_rule_zone_set),
     .entry = &editorial_rule_zone_set_entry, .fold = posting_alerts_list_thunk_zone_set},
    {.kind = EDITORIAL_POST_DRAFTED, .least = sizeof(editorial_post_drafted),
     .entry = &editorial_post_drafted_entry, .fold = posting_alerts_list_thunk_post_drafted},
    {.kind = EDITORIAL_POST_STALE, .least = sizeof(editorial_post_stale),
     .entry = &editorial_post_stale_entry, .fold = posting_alerts_list_thunk_post_stale},
    {.kind = EDITORIAL_POST_NAMES_SET, .least = sizeof(editorial_post_names_set),
     .entry = &editorial_post_names_set_entry, .fold = posting_alerts_list_thunk_post_names},
    {.kind = EDITORIAL_POST_APPROVED, .least = sizeof(editorial_post_approved),
     .entry = &editorial_post_approved_entry, .fold = posting_alerts_list_thunk_post_approved},
    {.kind = EDITORIAL_POST_REJECTED, .least = sizeof(editorial_post_rejected),
     .entry = &editorial_post_rejected_entry, .fold = posting_alerts_list_thunk_post_rejected},
    {.kind = EDITORIAL_POST_WITHDRAWN, .least = sizeof(editorial_post_withdrawn),
     .entry = &editorial_post_withdrawn_entry, .fold = posting_alerts_list_thunk_post_withdrawn},
    {.kind = EDITORIAL_POST_SCHEDULED, .least = sizeof(editorial_post_scheduled),
     .entry = &editorial_post_scheduled_entry, .fold = posting_alerts_list_thunk_post_scheduled},
    {.kind = EDITORIAL_POST_MISSED, .least = sizeof(editorial_post_missed),
     .entry = &editorial_post_missed_entry, .fold = posting_alerts_list_thunk_post_missed},
    {.kind = EDITORIAL_MISSED_LIMIT_SET, .least = sizeof(editorial_missed_limit_set),
     .entry = &editorial_missed_limit_set_entry, .fold = posting_alerts_list_thunk_missed_limit},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started),
     .entry = &ev_rt_started_entry, .fold = posting_alerts_list_thunk_rt_started},
    {.kind = EDITORIAL_PUB_DUE, .least = sizeof(editorial_pub_due),
     .entry = &editorial_pub_due_entry, .fold = posting_alerts_list_thunk_pub_due},
    {.kind = EDITORIAL_PUB_LIVE, .least = sizeof(editorial_pub_live),
     .entry = &editorial_pub_live_entry, .fold = posting_alerts_list_thunk_pub_live},
    {.kind = EDITORIAL_PUB_FAILED, .least = sizeof(editorial_pub_failed),
     .entry = &editorial_pub_failed_entry, .fold = posting_alerts_list_thunk_pub_failed},
    {.kind = EDITORIAL_PUB_UNKNOWN, .least = sizeof(editorial_pub_unknown),
     .entry = &editorial_pub_unknown_entry, .fold = posting_alerts_list_thunk_pub_unknown},
    {.kind = EDITORIAL_PUB_WAITS_PERSON, .least = sizeof(editorial_pub_waits_person),
     .entry = &editorial_pub_waits_person_entry, .fold = posting_alerts_list_thunk_pub_waits},
    {.kind = EDITORIAL_PUB_ATTENTION_NEEDED, .least = sizeof(editorial_pub_attention),
     .entry = &editorial_pub_attention_needed_entry, .fold = posting_alerts_list_thunk_pub_attention},
    {.kind = EDITORIAL_PUB_FOLLOW_ALERT, .least = sizeof(editorial_pub_follow_alert),
     .entry = &editorial_pub_follow_alert_entry, .fold = posting_alerts_list_thunk_follow_alert},
    {.kind = EDITORIAL_PUB_FOLLOW_CLOSED, .least = sizeof(editorial_pub_follow_closed),
     .entry = &editorial_pub_follow_closed_entry, .fold = posting_alerts_list_thunk_follow_closed},
    {.kind = EDITORIAL_WEEK_BATCH_RELEASED, .least = sizeof(editorial_week_batch_released),
     .entry = &editorial_week_batch_released_entry, .fold = posting_alerts_list_thunk_week_batch_released},
    {.kind = POSTING_ALERTS_SLOT_STORE_SEEN, .least = sizeof(channels_store_seen),
     .entry = &channels_store_seen_entry, .fold = posting_alerts_list_thunk_store_seen},
    {.kind = EDITORIAL_CHANNEL_SET, .least = sizeof(editorial_channel_set),
     .entry = &editorial_channel_set_entry, .fold = posting_alerts_list_thunk_channel_set},
    {.kind = POSTING_ALERTS_SLOT_SWITCH_SET, .least = sizeof(channels_switch_set),
     .entry = &channels_switch_set_entry, .fold = posting_alerts_list_thunk_switch_set},
    {.kind = POSTING_ALERTS_SLOT_ALERT, .least = sizeof(channels_alert),
     .entry = &channels_alert_entry, .fold = posting_alerts_list_thunk_chan_alert},
    {.kind = POSTING_ALERTS_SLOT_STORY_REFUSED, .least = sizeof(channels_story_refused),
     .entry = &channels_story_refused_entry, .fold = posting_alerts_list_thunk_story_refused},
    {.kind = POSTING_ALERTS_SLOT_ENDED, .least = sizeof(channels_ended),
     .entry = &channels_ended_entry, .fold = posting_alerts_list_thunk_chan_ended},
    {.kind = POSTING_ALERTS_SLOT_CONFIRMED, .least = sizeof(channels_confirmed),
     .entry = &channels_confirmed_entry, .fold = posting_alerts_list_thunk_chan_confirmed},
    {.kind = POSTING_ALERTS_SLOT_MANUAL_OPENED, .least = sizeof(assist_manual_opened),
     .entry = &assist_manual_opened_entry, .fold = posting_alerts_list_thunk_manual_opened},
    {.kind = POSTING_ALERTS_SLOT_MANUAL_ALERTED, .least = sizeof(assist_manual_alerted),
     .entry = &assist_manual_alerted_entry, .fold = posting_alerts_list_thunk_manual_alerted},
    {.kind = POSTING_ALERTS_SLOT_MANUAL_LINK, .least = sizeof(assist_manual_link_recorded),
     .entry = &assist_manual_link_recorded_entry, .fold = posting_alerts_list_thunk_manual_link},
    {.kind = POSTING_ALERTS_SLOT_MANUAL_CLOSED, .least = sizeof(assist_manual_closed),
     .entry = &assist_manual_closed_entry, .fold = posting_alerts_list_thunk_manual_closed},
    {.kind = POSTING_ALERTS_SLOT_JOB_OPENED, .least = sizeof(assist_job_opened),
     .entry = &assist_job_opened_entry, .fold = posting_alerts_list_thunk_job_opened},
    {.kind = POSTING_ALERTS_SLOT_JOB_REPORTED, .least = sizeof(assist_job_reported),
     .entry = &assist_job_reported_entry, .fold = posting_alerts_list_thunk_job_reported},
    {.kind = POSTING_ALERTS_SLOT_LEASE_EXPIRED, .least = sizeof(assist_lease_expired),
     .entry = &assist_lease_expired_entry, .fold = posting_alerts_list_thunk_lease_expired},
    {.kind = POSTING_ALERTS_SLOT_DESK_SITE_SET, .least = sizeof(assist_desk_site_set),
     .entry = &assist_desk_site_set_entry, .fold = posting_alerts_list_thunk_desk_site_set},
    {.kind = EDITORIAL_DESK_CLEARED, .least = sizeof(editorial_desk_cleared),
     .entry = &editorial_desk_cleared_entry, .fold = posting_alerts_list_thunk_desk_cleared},
    {.kind = POSTING_ALERTS_SLOT_NOTICE_ENDED, .least = sizeof(channels_notice_ended),
     .entry = &channels_notice_ended_entry, .fold = posting_alerts_list_thunk_notice_ended},
    {.kind = POSTING_ALERTS_SLOT_KEY_CHANGED, .least = sizeof(channels_key_changed),
     .entry = &channels_key_changed_entry, .fold = posting_alerts_list_thunk_key_changed},
    {.kind = EDITORIAL_NOTICES_SET, .least = sizeof(editorial_notices_set),
     .entry = &editorial_notices_set_entry, .fold = posting_alerts_list_thunk_notices_set}
};

static const ev_entry *const posting_alerts_slots[] = {
    &channels_switch_set_entry, &channels_alert_entry, &channels_ended_entry, &channels_confirmed_entry,
    &assist_manual_opened_entry, &assist_manual_alerted_entry, &assist_manual_link_recorded_entry,
    &assist_manual_closed_entry, &assist_job_opened_entry, &assist_job_reported_entry,
    &assist_lease_expired_entry, &assist_desk_site_set_entry, &channels_story_refused_entry,
    &channels_notice_ended_entry, &channels_key_changed_entry, &channels_store_seen_entry
};

static const ev_selector posting_alerts_selectors[] = {
    {.name = "editorial.posting_alerts", .offset = 0, .bytes = sizeof(posting_alerts_state),
     .folds = posting_alerts_list_folds,
     .fold_count = sizeof posting_alerts_list_folds / sizeof posting_alerts_list_folds[0]}
};

const ev_module posting_alerts_module = {
    .name = "editorial.posting_alerts",
    .selectors = posting_alerts_selectors,
    .selector_count = sizeof posting_alerts_selectors / sizeof posting_alerts_selectors[0],
    .slots = posting_alerts_slots,
    .slot_count = POSTING_ALERTS_SLOTS,
    .state_bytes = sizeof(posting_alerts_state)
};
