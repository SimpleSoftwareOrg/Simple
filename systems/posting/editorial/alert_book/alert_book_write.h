#ifndef SYSTEMS_POSTING_EDITORIAL_ALERT_BOOK_ALERT_BOOK_WRITE_H
#define SYSTEMS_POSTING_EDITORIAL_ALERT_BOOK_ALERT_BOOK_WRITE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/posting/editorial/alert_book/alert_book.h"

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
__attribute__((warn_unused_result)) bool posting_alerts_zero(const void *bytes, size_t count);
void posting_alerts_channel_id(uint8_t channel, uint8_t out[EDITORIAL_ID_BYTES]);
void posting_alerts_desk_subject(uint16_t site_id, uint8_t reason, uint8_t out[EDITORIAL_ID_BYTES]);
void posting_alerts_raise(posting_alerts_state *state, const posting_alert_raise_req *req);
__attribute__((warn_unused_result)) const posting_alert_record *posting_alerts_record_of(const posting_alerts_state *state, uint8_t kind,
                                                                                         const uint8_t subject[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) bool posting_alerts_is_open(const posting_alerts_state *state, uint8_t kind, const uint8_t subject[EDITORIAL_ID_BYTES]);
void posting_alerts_close_subject(posting_alerts_state *state, uint8_t kind,
                                  const uint8_t subject[EDITORIAL_ID_BYTES]);
void posting_alerts_close_post(posting_alerts_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]);
void posting_alerts_close_pub(posting_alerts_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES]);
void posting_alerts_close_online(posting_alerts_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES]);
void posting_alerts_close_channel(posting_alerts_state *state, uint8_t channel);
void posting_alerts_close_site_reason(posting_alerts_state *state, uint16_t site_id, uint8_t reason,
                                      uint32_t person);
void posting_alerts_link_pub(posting_alerts_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                             const uint8_t post_id[EDITORIAL_ID_BYTES]);
void posting_alerts_link_job(posting_alerts_state *state, const uint8_t job_id[EDITORIAL_ID_BYTES],
                             const uint8_t pub_id[EDITORIAL_ID_BYTES], const uint8_t post_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) const posting_alert_link *posting_alerts_link_find(const posting_alerts_state *state, uint8_t link_kind,
                                                                                       const uint8_t key[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) bool posting_alerts_linked_pub_is(const posting_alerts_state *state, const uint8_t job_id[EDITORIAL_ID_BYTES],
                                                                      const uint8_t pub_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) bool posting_alerts_linked_post_is(const posting_alerts_state *state, const uint8_t job_id[EDITORIAL_ID_BYTES],
                                                                       const uint8_t post_id[EDITORIAL_ID_BYTES]);
void posting_alerts_note_switch(posting_alerts_state *state, uint8_t channel, bool enabled);

#endif
