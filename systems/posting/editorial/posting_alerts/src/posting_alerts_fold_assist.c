#include <string.h>

#include "systems/posting/editorial/posting_alerts/src/posting_alerts_internal.h"

_Static_assert(POSTING_ALERT_DESK_STOP_MAX == ASSIST_STOP_IO, "the words cover every reason of a stopped desk run");

static bool nonzero_assist_id(const uint8_t *value) {
    return !posting_alerts_zero(value, ASSIST_ID_BYTES);
}

static bool manual_opened_valid(const ev_head *head, const assist_manual_opened *event) {
    if (head->len != ASSIST_MANUAL_OPENED_BYTES) return false;
    if (!nonzero_assist_id(event->pub_id) || !nonzero_assist_id(event->post_id)) return false;
    if (event->channel == 0 || event->channel > ASSIST_CHANNELS_MAX) return false;
    return event->reserved == 0;
}

void posting_alerts_list_on_manual_opened(posting_alerts_state *state, const ev_head *head,
                                                    const assist_manual_opened *event) {
    if (!manual_opened_valid(head, event)) {
        posting_alerts_note_unapplied(state);
        return;
    }
    posting_alerts_link_pub(state, event->pub_id, event->post_id);
}

void posting_alerts_list_on_manual_alerted(posting_alerts_state *state, const ev_head *head,
                                                     const assist_manual_alerted *event) {
    const posting_alert_link *link;
    uint8_t post_id[EDITORIAL_ID_BYTES] = {0};
    posting_alert_raise_req req;
    if (head->len != ASSIST_MANUAL_ALERTED_BYTES || !nonzero_assist_id(event->pub_id) ||
        event->channel == 0 || event->channel > ASSIST_CHANNELS_MAX ||
        !posting_alerts_zero(event->reserved, sizeof event->reserved)) {
        posting_alerts_note_unapplied(state);
        return;
    }
    link = posting_alerts_link_find(state, POSTING_ALERT_LINK_PUB, event->pub_id);
    if (link != NULL) memcpy(post_id, link->post_id, EDITORIAL_ID_BYTES);
    req = (posting_alert_raise_req){.subject = event->pub_id, .post_id = post_id, .time_us = head->time_us,
                                    .kind = POSTING_ALERT_MANUAL_PACK, .channel = event->channel};
    posting_alerts_raise(state, &req);
}

void posting_alerts_list_on_manual_link(posting_alerts_state *state, const ev_head *head,
                                                  const assist_manual_link_recorded *event) {
    if (head->len < ASSIST_MANUAL_LINK_RECORDED_BYTES ||
        head->len > ASSIST_MANUAL_LINK_RECORDED_BYTES + ASSIST_URL_MAX || !nonzero_assist_id(event->pub_id) ||
        event->channel == 0 || event->channel > ASSIST_CHANNELS_MAX || event->reserved != 0) {
        posting_alerts_note_unapplied(state);
        return;
    }
    posting_alerts_close_pub(state, event->pub_id);
}

void posting_alerts_list_on_manual_closed(posting_alerts_state *state, const ev_head *head,
                                                    const assist_manual_closed *event) {
    if (head->len != ASSIST_MANUAL_CLOSED_BYTES || !nonzero_assist_id(event->pub_id) ||
        event->channel == 0 || event->channel > ASSIST_CHANNELS_MAX ||
        !posting_alerts_zero(event->reserved, sizeof event->reserved)) {
        posting_alerts_note_unapplied(state);
        return;
    }
    posting_alerts_close_pub(state, event->pub_id);
}

static bool job_opened_valid(const ev_head *head, const assist_job_opened *event) {
    if (head->len != ASSIST_JOB_OPENED_BYTES) return false;
    if (!nonzero_assist_id(event->job_id) || !nonzero_assist_id(event->pub_id) ||
        !nonzero_assist_id(event->post_id)) return false;
    return event->channel >= 1u && event->channel <= ASSIST_CHANNELS_MAX;
}

void posting_alerts_list_on_job_opened(posting_alerts_state *state, const ev_head *head,
                                                 const assist_job_opened *event) {
    posting_alert_raise_req req;
    if (!job_opened_valid(head, event)) {
        posting_alerts_note_unapplied(state);
        return;
    }
    posting_alerts_link_job(state, event->job_id, event->pub_id, event->post_id);
    req = (posting_alert_raise_req){.subject = event->job_id, .post_id = event->post_id, .time_us = head->time_us,
                                    .kind = POSTING_ALERT_DESK_JOB, .channel = event->channel};
    posting_alerts_raise(state, &req);
}

static bool job_report_header_valid(const ev_head *head) {
    return head->len >= ASSIST_JOB_REPORTED_BYTES &&
           head->len <= ASSIST_JOB_REPORTED_BYTES + ASSIST_REPORT_TAIL_MAX;
}

static bool job_report_ids_valid(const assist_job_reported *event) {
    if (!nonzero_assist_id(event->job_id) || !nonzero_assist_id(event->pub_id)) return false;
    return event->channel >= 1u && event->channel <= ASSIST_CHANNELS_MAX;
}

static bool job_report_values_valid(const assist_job_reported *event) {
    if (event->result < ASSIST_RESULT_LIVE || event->result > ASSIST_RESULT_STOPPED) return false;
    if (event->stop_reason > ASSIST_STOP_IO || event->submitted > 1u) return false;
    if (event->evidence_count > ASSIST_EVIDENCE_MAX) return false;
    return posting_alerts_zero(event->reserved, sizeof event->reserved);
}

static bool job_report_valid(const ev_head *head, const assist_job_reported *event) {
    return job_report_header_valid(head) && job_report_ids_valid(event) &&
           job_report_values_valid(event);
}

static void raise_desk_stopped(posting_alerts_state *state, const ev_head *head,
                               const assist_job_reported *event,
                               const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    uint8_t subject[EDITORIAL_ID_BYTES];
    uint16_t site_id = posting_alerts_site_of(state, event->channel);
    posting_alert_raise_req req;
    if (event->stop_reason < ASSIST_STOP_PLAYBOOK || event->stop_reason > ASSIST_STOP_IO) {
        posting_alerts_note_unapplied(state);
        return;
    }
    posting_alerts_desk_subject(site_id, event->stop_reason, subject);
    req = (posting_alert_raise_req){.subject = subject, .post_id = post_id, .time_us = head->time_us,
                                    .kind = POSTING_ALERT_DESK_STOPPED, .channel = event->channel,
                                    .reason = event->stop_reason, .site_id = site_id};
    posting_alerts_raise(state, &req);
}

void posting_alerts_list_on_job_reported(posting_alerts_state *state, const ev_head *head,
                                                   const assist_job_reported *event) {
    const posting_alert_link *link;
    uint8_t post_id[EDITORIAL_ID_BYTES] = {0};
    if (!job_report_valid(head, event)) {
        posting_alerts_note_unapplied(state);
        return;
    }
    link = posting_alerts_link_find(state, POSTING_ALERT_LINK_JOB, event->job_id);
    if (link != NULL) memcpy(post_id, link->post_id, EDITORIAL_ID_BYTES);
    posting_alerts_close_subject(state, POSTING_ALERT_DESK_JOB, event->job_id);
    if (event->result == ASSIST_RESULT_STOPPED) raise_desk_stopped(state, head, event, post_id);
}

void posting_alerts_list_on_lease_expired(posting_alerts_state *state, const ev_head *head,
                                                    const assist_lease_expired *event) {
    if (head->len != ASSIST_LEASE_EXPIRED_BYTES || !nonzero_assist_id(event->job_id) ||
        !nonzero_assist_id(event->pub_id) || event->channel == 0 || event->channel > ASSIST_CHANNELS_MAX ||
        !posting_alerts_zero(event->reserved, sizeof event->reserved)) {
        posting_alerts_note_unapplied(state);
        return;
    }
    posting_alerts_close_subject(state, POSTING_ALERT_DESK_JOB, event->job_id);
}
