#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_ALERTS_SRC_POSTING_ALERTS_INTERNAL_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_ALERTS_SRC_POSTING_ALERTS_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "systems/posting/editorial/posting_alerts/posting_alerts.h"

enum {
    POSTING_ALERTS_SLOT_SWITCH_SET = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    POSTING_ALERTS_SLOT_ALERT = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1,
    POSTING_ALERTS_SLOT_ENDED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 2,
    POSTING_ALERTS_SLOT_CONFIRMED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 3,
    POSTING_ALERTS_SLOT_MANUAL_OPENED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 4,
    POSTING_ALERTS_SLOT_MANUAL_ALERTED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 5,
    POSTING_ALERTS_SLOT_MANUAL_LINK = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 6,
    POSTING_ALERTS_SLOT_MANUAL_CLOSED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 7,
    POSTING_ALERTS_SLOT_JOB_OPENED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 8,
    POSTING_ALERTS_SLOT_JOB_REPORTED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 9,
    POSTING_ALERTS_SLOT_LEASE_EXPIRED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 10,
    POSTING_ALERTS_SLOT_DESK_SITE_SET = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 11,
    POSTING_ALERTS_SLOT_STORY_REFUSED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 12,
    POSTING_ALERTS_SLOTS = 13
};

typedef struct posting_alert_raise_req {
    const uint8_t *subject;
    const uint8_t *post_id;
    int64_t time_us;
    int64_t due_utc;
    uint32_t limit_s;
    int32_t week_day;
    uint16_t left_out;
    uint16_t total;
    uint8_t kind;
    uint8_t channel;
    uint8_t reason;
    uint8_t reserved;
    uint16_t site_id;
    uint16_t http_status;
} posting_alert_raise_req;

void posting_alerts_note_unapplied(posting_alerts_state *state);
bool posting_alerts_zero(const void *bytes, size_t count);
void posting_alerts_channel_id(uint8_t channel, uint8_t out[EDITORIAL_ID_BYTES]);
void posting_alerts_desk_subject(uint16_t site_id, uint8_t reason, uint8_t out[EDITORIAL_ID_BYTES]);
uint16_t posting_alerts_site_of(const posting_alerts_state *state, uint8_t channel);
void posting_alerts_close_site_reason(posting_alerts_state *state, uint16_t site_id, uint8_t reason,
                                      uint32_t person);
void posting_alerts_raise(posting_alerts_state *state, const posting_alert_raise_req *req);
const posting_alert_record *posting_alerts_record_of(const posting_alerts_state *state, uint8_t kind,
                                                     const uint8_t subject[EDITORIAL_ID_BYTES]);
bool posting_alerts_is_open(const posting_alerts_state *state, uint8_t kind, const uint8_t subject[EDITORIAL_ID_BYTES]);
void posting_alerts_close_subject(posting_alerts_state *state, uint8_t kind,
                                  const uint8_t subject[EDITORIAL_ID_BYTES]);
void posting_alerts_close_post(posting_alerts_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]);
void posting_alerts_close_pub(posting_alerts_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES]);
void posting_alerts_close_channel(posting_alerts_state *state, uint8_t channel);
void posting_alerts_link_pub(posting_alerts_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                             const uint8_t post_id[EDITORIAL_ID_BYTES]);
void posting_alerts_link_job(posting_alerts_state *state, const uint8_t job_id[EDITORIAL_ID_BYTES],
                             const uint8_t pub_id[EDITORIAL_ID_BYTES], const uint8_t post_id[EDITORIAL_ID_BYTES]);
const posting_alert_link *posting_alerts_link_find(const posting_alerts_state *state, uint8_t link_kind,
                                                   const uint8_t key[EDITORIAL_ID_BYTES]);
bool posting_alerts_linked_pub_is(const posting_alerts_state *state, const uint8_t job_id[EDITORIAL_ID_BYTES],
                                  const uint8_t pub_id[EDITORIAL_ID_BYTES]);
bool posting_alerts_linked_post_is(const posting_alerts_state *state, const uint8_t job_id[EDITORIAL_ID_BYTES],
                                   const uint8_t post_id[EDITORIAL_ID_BYTES]);

void posting_alerts_list_on_post_drafted(posting_alerts_state *state, const ev_head *head,
                                                   const editorial_post_drafted *event);
void posting_alerts_list_on_post_stale(posting_alerts_state *state, const ev_head *head,
                                                 const editorial_post_stale *event);
void posting_alerts_list_on_post_approved(posting_alerts_state *state, const ev_head *head,
                                                    const editorial_post_approved *event);
void posting_alerts_list_on_post_rejected(posting_alerts_state *state, const ev_head *head,
                                                    const editorial_post_rejected *event);
void posting_alerts_list_on_post_withdrawn(posting_alerts_state *state, const ev_head *head,
                                                     const editorial_post_withdrawn *event);
void posting_alerts_list_on_pub_due(posting_alerts_state *state, const ev_head *head,
                                              const editorial_pub_due *event);
void posting_alerts_list_on_pub_live(posting_alerts_state *state, const ev_head *head,
                                               const editorial_pub_live *event);
void posting_alerts_list_on_pub_failed(posting_alerts_state *state, const ev_head *head,
                                                 const editorial_pub_failed *event);
void posting_alerts_list_on_pub_unknown(posting_alerts_state *state, const ev_head *head,
                                                  const editorial_pub_unknown *event);
void posting_alerts_list_on_pub_waits(posting_alerts_state *state, const ev_head *head,
                                                const editorial_pub_waits_person *event);
void posting_alerts_list_on_pub_attention(posting_alerts_state *state, const ev_head *head,
                                                    const editorial_pub_attention *event);
void posting_alerts_list_on_follow_alert(posting_alerts_state *state, const ev_head *head,
                                         const editorial_pub_follow_alert *event);
void posting_alerts_list_on_follow_closed(posting_alerts_state *state, const ev_head *head,
                                          const editorial_pub_follow_closed *event);
void posting_alerts_list_on_week_batch_released(posting_alerts_state *state, const ev_head *head,
                                               const editorial_week_batch_released *event);
void posting_alerts_list_on_post_scheduled(posting_alerts_state *state, const ev_head *head,
                                           const editorial_post_scheduled *event);
void posting_alerts_list_on_post_missed(posting_alerts_state *state, const ev_head *head,
                                        const editorial_post_missed *event);
void posting_alerts_raise_failed(posting_alerts_state *state, const ev_head *head, const editorial_pub_failed *event);
void posting_alerts_raise_lost(posting_alerts_state *state, const ev_head *head, const editorial_post_stale *event);
void posting_alerts_list_on_missed_limit(posting_alerts_state *state, const ev_head *head,
                                         const editorial_missed_limit_set *event);
void posting_alerts_list_on_rt_started(posting_alerts_state *state, const ev_head *head, const ev_started *event);
void posting_alerts_note_switch(posting_alerts_state *state, const channels_switch_set *event);
void posting_alerts_list_on_channel_set(posting_alerts_state *state, const ev_head *head,
                                                  const editorial_channel_set *event);
void posting_alerts_list_on_switch_set(posting_alerts_state *state, const ev_head *head,
                                                 const channels_switch_set *event);
void posting_alerts_list_on_chan_alert(posting_alerts_state *state, const ev_head *head,
                                                 const channels_alert *event);
void posting_alerts_list_on_story_refused(posting_alerts_state *state, const ev_head *head,
                                          const channels_story_refused *event);
void posting_alerts_list_on_chan_ended(posting_alerts_state *state, const ev_head *head,
                                                 const channels_ended *event);
void posting_alerts_list_on_chan_confirmed(posting_alerts_state *state, const ev_head *head,
                                                     const channels_confirmed *event);
void posting_alerts_list_on_manual_opened(posting_alerts_state *state, const ev_head *head,
                                                    const assist_manual_opened *event);
void posting_alerts_list_on_manual_alerted(posting_alerts_state *state, const ev_head *head,
                                                     const assist_manual_alerted *event);
void posting_alerts_list_on_manual_link(posting_alerts_state *state, const ev_head *head,
                                                  const assist_manual_link_recorded *event);
void posting_alerts_list_on_manual_closed(posting_alerts_state *state, const ev_head *head,
                                                    const assist_manual_closed *event);
void posting_alerts_list_on_job_opened(posting_alerts_state *state, const ev_head *head,
                                                 const assist_job_opened *event);
void posting_alerts_list_on_job_reported(posting_alerts_state *state, const ev_head *head,
                                                   const assist_job_reported *event);
void posting_alerts_list_on_lease_expired(posting_alerts_state *state, const ev_head *head,
                                                    const assist_lease_expired *event);
void posting_alerts_list_on_desk_site_set(posting_alerts_state *state, const ev_head *head,
                                          const assist_desk_site_set *event);
void posting_alerts_list_on_desk_cleared(posting_alerts_state *state, const ev_head *head,
                                         const editorial_desk_cleared *event);

#endif
