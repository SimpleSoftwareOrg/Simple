#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_ALERTS_SRC_POSTING_ALERTS_INTERNAL_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_ALERTS_SRC_POSTING_ALERTS_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/editorial/alert_book/alert_book_write.h"
#include "systems/posting/editorial/posting_alerts/posting_alerts.h"
#include "systems/posting/shared/posting_stops/posting_stops.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"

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
    POSTING_ALERTS_SLOT_NOTICE_ENDED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 13,
    POSTING_ALERTS_SLOT_KEY_CHANGED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 14,
    POSTING_ALERTS_SLOT_STORE_SEEN = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 15,
    POSTING_ALERTS_SLOTS = 16
};

void posting_alerts_list_on_post_drafted(posting_alerts_state *state, const ev_head *head,
                                         const editorial_post_drafted *event, ev_bytes tail);
void posting_alerts_drafted_rows(posting_alerts_state *state, const ev_head *head, const editorial_post_drafted *event);
void posting_alerts_list_on_post_stale(posting_alerts_state *state, const ev_head *head,
                                                 const editorial_post_stale *event);
void posting_alerts_list_on_post_names(posting_alerts_state *state, const ev_head *head, const editorial_post_names_set *event);
void posting_alerts_list_on_post_approved(posting_alerts_state *state, const ev_head *head,
                                                    const editorial_post_approved *event);
void posting_alerts_approved_rows(posting_alerts_state *state, const ev_head *head, const editorial_post_approved *event);
void posting_alerts_list_on_post_rejected(posting_alerts_state *state, const ev_head *head,
                                                    const editorial_post_rejected *event);
void posting_alerts_rejected_rows(posting_alerts_state *state, const ev_head *head, const editorial_post_rejected *event);
void posting_alerts_list_on_post_withdrawn(posting_alerts_state *state, const ev_head *head,
                                                     const editorial_post_withdrawn *event);
void posting_alerts_withdrawn_rows(posting_alerts_state *state, const ev_head *head, const editorial_post_withdrawn *event);
void posting_alerts_list_on_pub_due(posting_alerts_state *state, const ev_head *head,
                                              const editorial_pub_due *event);
void posting_alerts_list_on_pub_live(posting_alerts_state *state, const ev_head *head,
                                               const editorial_pub_live *event);
void posting_alerts_live_rows(posting_alerts_state *state, const ev_head *head, const editorial_pub_live *event);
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
void posting_alerts_raise_gone(posting_alerts_state *state, const ev_head *head, const uint8_t pub_id[EDITORIAL_ID_BYTES]);
void posting_alerts_week_held(posting_alerts_state *state, const ev_head *head, const uint8_t *post_id);
void posting_alerts_raise_lost(posting_alerts_state *state, const ev_head *head, const editorial_post_stale *event);
void posting_alerts_list_on_missed_limit(posting_alerts_state *state, const ev_head *head,
                                         const editorial_missed_limit_set *event);
void posting_alerts_list_on_rt_started(posting_alerts_state *state, const ev_head *head, const ev_started *event);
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
__attribute__((warn_unused_result)) uint8_t posting_alerts_missing_key(const posting_alerts_state *state, uint8_t channel);
void posting_alerts_name_stops(posting_alerts_state *state);
void posting_alerts_list_on_desc(posting_alerts_state *state, const ev_head *head, const editorial_channel_desc *event);
void posting_alerts_list_on_account(posting_alerts_state *state, const ev_head *head, const editorial_channel_account *event);
void posting_alerts_list_on_store_seen(posting_alerts_state *state, const ev_head *head, const channels_store_seen *event);
void posting_alerts_chan_ended_rows(posting_alerts_state *state, const ev_head *head, const channels_ended *event);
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
void posting_alerts_list_on_notice_ended(posting_alerts_state *state, const ev_head *head, const channels_notice_ended *event);
void posting_alerts_list_on_key_changed(posting_alerts_state *state, const ev_head *head,
                                        const channels_key_changed *event);
void posting_alerts_list_on_notices_set(posting_alerts_state *state, const ev_head *head, const editorial_notices_set *event);
void posting_alerts_list_on_desk_cleared(posting_alerts_state *state, const ev_head *head,
                                         const editorial_desk_cleared *event);

void posting_alerts_list_on_event_set(posting_alerts_state *state, const ev_head *head, const calendar_event_set *event);
void posting_alerts_list_on_event_named(posting_alerts_state *state, const ev_head *head, const calendar_put_name *event,
                                        ev_bytes tail);
void posting_alerts_list_on_event_removed(posting_alerts_state *state, const ev_head *head,
                                          const calendar_drop_event *event);
void posting_alerts_list_on_zone_set(posting_alerts_state *state, const ev_head *head,
                                     const editorial_rule_zone_set *event);
void posting_alerts_list_on_follow_op(posting_alerts_state *state, const ev_head *head,
                                      const editorial_pub_follow_op *event);

#endif
