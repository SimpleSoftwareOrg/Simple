#include <string.h>

#include "systems/posting/editorial/posting_alerts/src/posting_alerts_internal.h"

static bool short_payload(const ev_head *head, uint32_t fixed) {
    return head->len < fixed;
}

static bool copy_post_drafted(posting_alerts_state *state, const ev_head *head, const unsigned char *payload) {
    editorial_post_drafted event;
    if (short_payload(head, sizeof event)) return false;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_post_drafted(state, head, &event);
    return true;
}

static bool copy_post_stale(posting_alerts_state *state, const ev_head *head, const unsigned char *payload) {
    editorial_post_stale event;
    if (short_payload(head, sizeof event)) return false;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_post_stale(state, head, &event);
    return true;
}

static bool copy_post_approved(posting_alerts_state *state, const ev_head *head, const unsigned char *payload) {
    editorial_post_approved event;
    if (short_payload(head, sizeof event)) return false;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_post_approved(state, head, &event);
    return true;
}

static bool copy_post_rejected(posting_alerts_state *state, const ev_head *head, const unsigned char *payload) {
    editorial_post_rejected event;
    if (short_payload(head, sizeof event)) return false;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_post_rejected(state, head, &event);
    return true;
}

static bool copy_post_withdrawn(posting_alerts_state *state, const ev_head *head, const unsigned char *payload) {
    editorial_post_withdrawn event;
    if (short_payload(head, sizeof event)) return false;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_post_withdrawn(state, head, &event);
    return true;
}

static bool copy_pub_due(posting_alerts_state *state, const ev_head *head, const unsigned char *payload) {
    editorial_pub_due event;
    if (short_payload(head, sizeof event)) return false;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_pub_due(state, head, &event);
    return true;
}

static bool copy_pub_live(posting_alerts_state *state, const ev_head *head, const unsigned char *payload) {
    editorial_pub_live event;
    if (short_payload(head, sizeof event)) return false;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_pub_live(state, head, &event);
    return true;
}

static bool copy_pub_failed(posting_alerts_state *state, const ev_head *head, const unsigned char *payload) {
    editorial_pub_failed event;
    if (short_payload(head, sizeof event)) return false;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_pub_failed(state, head, &event);
    return true;
}

static bool copy_pub_unknown(posting_alerts_state *state, const ev_head *head, const unsigned char *payload) {
    editorial_pub_unknown event;
    if (short_payload(head, sizeof event)) return false;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_pub_unknown(state, head, &event);
    return true;
}

static bool copy_pub_waits(posting_alerts_state *state, const ev_head *head, const unsigned char *payload) {
    editorial_pub_waits_person event;
    if (short_payload(head, sizeof event)) return false;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_pub_waits(state, head, &event);
    return true;
}

static bool copy_pub_attention(posting_alerts_state *state, const ev_head *head, const unsigned char *payload) {
    editorial_pub_attention event;
    if (short_payload(head, sizeof event)) return false;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_pub_attention(state, head, &event);
    return true;
}

static bool copy_week_batch(posting_alerts_state *state, const ev_head *head, const unsigned char *payload) {
    editorial_week_batch_released event;
    if (short_payload(head, sizeof event)) return false;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_week_batch_released(state, head, &event);
    return true;
}

static bool copy_desk_cleared(posting_alerts_state *state, const ev_head *head, const unsigned char *payload) {
    editorial_desk_cleared event;
    if (short_payload(head, sizeof event)) return false;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_desk_cleared(state, head, &event);
    return true;
}

static bool copy_follow_alert(posting_alerts_state *state, const ev_head *head, const unsigned char *payload) {
    editorial_pub_follow_alert event;
    if (short_payload(head, sizeof event)) return false;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_follow_alert(state, head, &event);
    return true;
}

static bool copy_follow_closed(posting_alerts_state *state, const ev_head *head, const unsigned char *payload) {
    editorial_pub_follow_closed event;
    if (short_payload(head, sizeof event)) return false;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_follow_closed(state, head, &event);
    return true;
}

static bool copy_channel_set(posting_alerts_state *state, const ev_head *head, const unsigned char *payload) {
    editorial_channel_set event;
    if (short_payload(head, sizeof event)) return false;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_channel_set(state, head, &event);
    return true;
}

static bool copy_post_scheduled(posting_alerts_state *state, const ev_head *head, const unsigned char *payload) {
    editorial_post_scheduled event;
    if (short_payload(head, sizeof event)) return false;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_post_scheduled(state, head, &event);
    return true;
}

static bool copy_post_missed(posting_alerts_state *state, const ev_head *head, const unsigned char *payload) {
    editorial_post_missed event;
    if (short_payload(head, sizeof event)) return false;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_post_missed(state, head, &event);
    return true;
}

static bool copy_missed_limit(posting_alerts_state *state, const ev_head *head, const unsigned char *payload) {
    editorial_missed_limit_set event;
    if (short_payload(head, sizeof event)) return false;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_missed_limit(state, head, &event);
    return true;
}

static bool copy_rt_started(posting_alerts_state *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    if (short_payload(head, sizeof event)) return false;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_rt_started(state, head, &event);
    return true;
}

static bool dispatch_missed(posting_alerts_state *state, const ev_head *head, const unsigned char *payload) {
    switch (head->kind) {
    case EDITORIAL_POST_SCHEDULED: return copy_post_scheduled(state, head, payload);
    case EDITORIAL_POST_MISSED: return copy_post_missed(state, head, payload);
    case EDITORIAL_MISSED_LIMIT_SET: return copy_missed_limit(state, head, payload);
    case EV_KIND_STARTED: return copy_rt_started(state, head, payload);
    default: return false;
    }
}

static bool dispatch_posts(posting_alerts_state *state, const ev_head *head, const unsigned char *payload) {
    switch (head->kind) {
    case EDITORIAL_POST_DRAFTED: return copy_post_drafted(state, head, payload);
    case EDITORIAL_POST_STALE: return copy_post_stale(state, head, payload);
    case EDITORIAL_POST_APPROVED: return copy_post_approved(state, head, payload);
    case EDITORIAL_POST_REJECTED: return copy_post_rejected(state, head, payload);
    case EDITORIAL_POST_WITHDRAWN: return copy_post_withdrawn(state, head, payload);
    default: return dispatch_missed(state, head, payload);
    }
}

static bool dispatch_editorial_control(posting_alerts_state *state, const ev_head *head,
                                       const unsigned char *payload) {
    switch (head->kind) {
    case EDITORIAL_WEEK_BATCH_RELEASED: return copy_week_batch(state, head, payload);
    case EDITORIAL_CHANNEL_SET: return copy_channel_set(state, head, payload);
    case EDITORIAL_DESK_CLEARED: return copy_desk_cleared(state, head, payload);
    default: return false;
    }
}

static bool dispatch_pubs(posting_alerts_state *state, const ev_head *head, const unsigned char *payload) {
    switch (head->kind) {
    case EDITORIAL_PUB_DUE: return copy_pub_due(state, head, payload);
    case EDITORIAL_PUB_LIVE: return copy_pub_live(state, head, payload);
    case EDITORIAL_PUB_FAILED: return copy_pub_failed(state, head, payload);
    case EDITORIAL_PUB_UNKNOWN: return copy_pub_unknown(state, head, payload);
    case EDITORIAL_PUB_WAITS_PERSON: return copy_pub_waits(state, head, payload);
    case EDITORIAL_PUB_ATTENTION_NEEDED: return copy_pub_attention(state, head, payload);
    default: return dispatch_editorial_control(state, head, payload);
    }
}

static bool dispatch_follow(posting_alerts_state *state, const ev_head *head, const unsigned char *payload) {
    if (head->kind == EDITORIAL_PUB_FOLLOW_ALERT) return copy_follow_alert(state, head, payload);
    if (head->kind == EDITORIAL_PUB_FOLLOW_CLOSED) return copy_follow_closed(state, head, payload);
    return false;
}

static bool copy_switch_set(posting_alerts_state *state, const ev_head *head, const unsigned char *payload) {
    channels_switch_set event;
    if (short_payload(head, sizeof event)) return false;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_switch_set(state, head, &event);
    return true;
}

static bool copy_chan_alert(posting_alerts_state *state, const ev_head *head, const unsigned char *payload) {
    channels_alert event;
    if (short_payload(head, sizeof event)) return false;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_chan_alert(state, head, &event);
    return true;
}

static bool copy_chan_story_refused(posting_alerts_state *state, const ev_head *head,
                                    const unsigned char *payload) {
    channels_story_refused event;
    if (short_payload(head, sizeof event)) return false;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_story_refused(state, head, &event);
    return true;
}

static bool copy_chan_ended(posting_alerts_state *state, const ev_head *head, const unsigned char *payload) {
    channels_ended event;
    if (short_payload(head, sizeof event)) return false;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_chan_ended(state, head, &event);
    return true;
}

static bool copy_chan_confirmed(posting_alerts_state *state, const ev_head *head, const unsigned char *payload) {
    channels_confirmed event;
    if (short_payload(head, sizeof event)) return false;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_chan_confirmed(state, head, &event);
    return true;
}

static bool dispatch_channels(posting_alerts_state *state, const ev_head *head, const unsigned char *payload) {
    switch (head->kind) {
    case CHANNELS_SWITCH_SET: return copy_switch_set(state, head, payload);
    case CHANNELS_ALERT: return copy_chan_alert(state, head, payload);
    case CHANNELS_STORY_REFUSED: return copy_chan_story_refused(state, head, payload);
    case CHANNELS_ENDED: return copy_chan_ended(state, head, payload);
    case CHANNELS_CONFIRMED: return copy_chan_confirmed(state, head, payload);
    default: return false;
    }
}

static bool copy_manual_opened(posting_alerts_state *state, const ev_head *head, const unsigned char *payload) {
    assist_manual_opened event;
    if (short_payload(head, sizeof event)) return false;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_manual_opened(state, head, &event);
    return true;
}

static bool copy_manual_alerted(posting_alerts_state *state, const ev_head *head, const unsigned char *payload) {
    assist_manual_alerted event;
    if (short_payload(head, sizeof event)) return false;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_manual_alerted(state, head, &event);
    return true;
}

static bool copy_manual_link(posting_alerts_state *state, const ev_head *head, const unsigned char *payload) {
    assist_manual_link_recorded event;
    if (short_payload(head, sizeof event)) return false;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_manual_link(state, head, &event);
    return true;
}

static bool copy_manual_closed(posting_alerts_state *state, const ev_head *head, const unsigned char *payload) {
    assist_manual_closed event;
    if (short_payload(head, sizeof event)) return false;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_manual_closed(state, head, &event);
    return true;
}

static bool copy_job_opened(posting_alerts_state *state, const ev_head *head, const unsigned char *payload) {
    assist_job_opened event;
    if (short_payload(head, sizeof event)) return false;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_job_opened(state, head, &event);
    return true;
}

static bool copy_job_reported(posting_alerts_state *state, const ev_head *head, const unsigned char *payload) {
    assist_job_reported event;
    if (short_payload(head, sizeof event)) return false;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_job_reported(state, head, &event);
    return true;
}

static bool copy_desk_site_set(posting_alerts_state *state, const ev_head *head, const unsigned char *payload) {
    assist_desk_site_set event;
    if (short_payload(head, sizeof event)) return false;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_desk_site_set(state, head, &event);
    return true;
}

static bool copy_lease_expired(posting_alerts_state *state, const ev_head *head, const unsigned char *payload) {
    assist_lease_expired event;
    if (short_payload(head, sizeof event)) return false;
    memcpy(&event, payload, sizeof event);
    posting_alerts_list_on_lease_expired(state, head, &event);
    return true;
}

static bool dispatch_assist(posting_alerts_state *state, const ev_head *head, const unsigned char *payload) {
    switch (head->kind) {
    case ASSIST_MANUAL_OPENED: return copy_manual_opened(state, head, payload);
    case ASSIST_MANUAL_ALERTED: return copy_manual_alerted(state, head, payload);
    case ASSIST_MANUAL_LINK_RECORDED: return copy_manual_link(state, head, payload);
    case ASSIST_MANUAL_CLOSED: return copy_manual_closed(state, head, payload);
    case ASSIST_JOB_OPENED: return copy_job_opened(state, head, payload);
    case ASSIST_JOB_REPORTED: return copy_job_reported(state, head, payload);
    case ASSIST_LEASE_EXPIRED: return copy_lease_expired(state, head, payload);
    case ASSIST_DESK_SITE_SET: return copy_desk_site_set(state, head, payload);
    default: return false;
    }
}

bool posting_alerts_fold(posting_alerts_state *state, const ev_head *head, const void *payload) {
    const unsigned char *bytes = payload;
    if (state == NULL || head == NULL) return false;
    if (head->len > 0 && bytes == NULL) {
        posting_alerts_note_unapplied(state);
        return false;
    }
    if (dispatch_posts(state, head, bytes)) return true;
    if (dispatch_pubs(state, head, bytes)) return true;
    if (dispatch_follow(state, head, bytes)) return true;
    if (dispatch_channels(state, head, bytes)) return true;
    if (dispatch_assist(state, head, bytes)) return true;
    posting_alerts_note_unapplied(state);
    return false;
}
