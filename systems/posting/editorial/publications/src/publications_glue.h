#ifndef SYSTEMS_POSTING_EDITORIAL_PUBLICATIONS_SRC_PUBLICATIONS_GLUE_H
#define SYSTEMS_POSTING_EDITORIAL_PUBLICATIONS_SRC_PUBLICATIONS_GLUE_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/posting/assist/catalog/assist_catalog.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/pub_fields/pub_fields.h"
#include "systems/posting/editorial/pub_follow_book/pub_follow_book.h"
#include "systems/posting/editorial/publications/publications.h"

enum {
    PUBLICATIONS_OP_FLIGHT = 1,
    PUBLICATIONS_OP_LIVE = 2,
    PUBLICATIONS_OP_FAILED = 3,
    PUBLICATIONS_OP_UNKNOWN = 4,
    PUBLICATIONS_OP_WAIT = 5,
    PUBLICATIONS_OP_DESK_CHECK = 6,
    PUBLICATIONS_SLOT_CHAN_STARTED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    PUBLICATIONS_SLOT_CHAN_ENDED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1,
    PUBLICATIONS_SLOT_CHAN_ALERT = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 2,
    PUBLICATIONS_SLOT_REFUSAL_TEXT = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 3,
    PUBLICATIONS_SLOT_JOB_OPENED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 4,
    PUBLICATIONS_SLOT_JOB_CLAIMED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 5,
    PUBLICATIONS_SLOT_LEASE_EXPIRED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 6,
    PUBLICATIONS_SLOT_JOB_REPORTED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 7,
    PUBLICATIONS_SLOT_MANUAL_OPENED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 8,
    PUBLICATIONS_SLOT_MANUAL_LINK = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 9,
    PUBLICATIONS_SLOT_MANUAL_CLOSED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 10
};

__attribute__((warn_unused_result)) bool publications_index_insert(publications_book *book, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint32_t slot);
void publications_address_put(publications_address_cache *cache, const channels_address *event, const void *url,
                              size_t len);
__attribute__((warn_unused_result)) channels_address_slice publications_address_get(const publications_address_cache *cache,
                                                                                    const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel);
void publications_clear_pending(publications_book *book, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t op_kind);
void publications_queue_desk_check(publications_book *book, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel);
void publications_book_on_pub_due(void *state, const ev_head *head, const editorial_pub_due *event);
void publications_book_on_pub_in_flight(void *state, const ev_head *head, const editorial_pub_in_flight *event);
void publications_book_on_pub_live(void *state, const ev_head *head, const editorial_pub_live *event, ev_bytes tail);
void publications_book_on_pub_failed(void *state, const ev_head *head, const editorial_pub_failed *event, ev_bytes tail);
void publications_book_on_pub_unknown(void *state, const ev_head *head, const editorial_pub_unknown *event);
void publications_book_on_pub_waits_person(void *state, const ev_head *head, const editorial_pub_waits_person *event, ev_bytes tail);
void publications_book_on_rejected(void *state, const ev_head *head, const editorial_rejected *event);
void publications_book_on_channel_set(void *state, const ev_head *head, const editorial_channel_set *event);
void publications_book_on_channel_desc(void *state, const ev_head *head, const editorial_channel_desc *event);
void publications_note_number(publications_book *book, uint32_t slot, uint8_t actor, core_str_t number);
void publications_offer_taken(publications_book *book, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel);
void publications_offer_ended(publications_book *book, const channels_ended *event);
__attribute__((warn_unused_result)) bool publications_offer_room(publications_book *book, const channels_ended *event);
__attribute__((warn_unused_result)) bool publications_offer_made(publications_book *book, uint32_t slot);
void publications_offer_tick(publications_book *book);
__attribute__((warn_unused_result)) uint32_t publications_offer_again(const publications_book *book, ev_out *out);
void publications_book_on_refusal_text(void *state, const ev_head *head, const channels_refusal_text *event, ev_bytes tail);
void publications_book_on_address(void *state, const ev_head *head, const channels_address *event, ev_bytes tail);
void publications_book_on_job_opened(void *state, const ev_head *head, const assist_job_opened *event);
void publications_book_on_chan_started(void *state, const ev_head *head, const channels_started *event);
void publications_book_on_chan_ended(void *state, const ev_head *head, const channels_ended *event, ev_bytes tail);
void publications_book_on_chan_alert(void *state, const ev_head *head, const channels_alert *event);
void publications_book_on_job_claimed(void *state, const ev_head *head, const assist_job_claimed *event);
void publications_book_on_lease_expired(void *state, const ev_head *head, const assist_lease_expired *event);
void publications_book_on_job_reported(void *state, const ev_head *head, const assist_job_reported *event, ev_bytes tail);
void publications_book_on_manual_opened(void *state, const ev_head *head, const assist_manual_opened *event);
void publications_book_on_manual_link(void *state, const ev_head *head, const assist_manual_link_recorded *event, ev_bytes tail);
void publications_book_on_manual_closed(void *state, const ev_head *head, const assist_manual_closed *event);
void publications_book_on_clock_tick(void *state, const ev_head *head, const clock_tick *event);
void publications_book_on_clock_wake(void *state, const ev_head *head, const clock_wake *event);
__attribute__((warn_unused_result)) const publications_book *publications_read_book(const ev_view *view);
__attribute__((warn_unused_result)) const posts_state *publications_read_posts(const ev_view *view);
__attribute__((warn_unused_result)) const drafting_state *publications_read_drafting(const ev_view *view);
__attribute__((warn_unused_result)) const rules_state *publications_read_rules(const ev_view *view);
__attribute__((warn_unused_result)) const pub_follow_state *publications_read_follow(const ev_view *view);
void publications_emit_pub_due(ev_out *out, const editorial_pub_due *event);
void publications_emit_pub_in_flight(ev_out *out, const editorial_pub_in_flight *event);
__attribute__((warn_unused_result)) unsigned char *publications_emit_pub_live(ev_out *out, const editorial_pub_live *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *publications_emit_pub_failed(ev_out *out, const editorial_pub_failed *event, uint32_t tail_bytes);
void publications_emit_pub_unknown(ev_out *out, const editorial_pub_unknown *event);
__attribute__((warn_unused_result)) unsigned char *publications_emit_pub_waits_person(ev_out *out, const editorial_pub_waits_person *event,
                                                                                      uint32_t tail_bytes);
void publications_emit_rejected(ev_out *out, const editorial_rejected *event);
void publications_on_pub_due_checked(const ev_view *view, const ev_head *head, const editorial_pub_due_wanted *event, ev_out *out);
void publications_on_pub_due(const ev_view *view, const ev_head *head, const editorial_pub_due *event, ev_out *out);
void publications_on_pub_flight_report(const ev_view *view, const ev_head *head, const editorial_pub_flight_report *event, ev_out *out);
void publications_on_pub_live_report(const ev_view *view, const ev_head *head, const editorial_pub_live_report *event, ev_out *out);
void publications_on_pub_failed_report(const ev_view *view, const ev_head *head, const editorial_pub_failed_report *event, ev_out *out);
void publications_on_pub_unknown_report(const ev_view *view, const ev_head *head, const editorial_pub_unknown_report *event, ev_out *out);
void publications_on_pub_wait_report(const ev_view *view, const ev_head *head, const editorial_pub_wait_report *event, ev_out *out);
void publications_on_chan_started(const ev_view *view, const ev_head *head, const channels_started *event, ev_out *out);
void publications_on_chan_ended(const ev_view *view, const ev_head *head, const channels_ended *event, ev_out *out);
void publications_on_chan_confirmed(const ev_view *view, const ev_head *head, const channels_confirmed *event,
                                    ev_out *out);
void publications_on_chan_alert(const ev_view *view, const ev_head *head, const channels_alert *event, ev_out *out);
void publications_on_job_claimed(const ev_view *view, const ev_head *head, const assist_job_claimed *event, ev_out *out);
void publications_on_lease_expired(const ev_view *view, const ev_head *head, const assist_lease_expired *event, ev_out *out);
void publications_on_job_reported(const ev_view *view, const ev_head *head, const assist_job_reported *event, ev_out *out);
void publications_on_manual_opened(const ev_view *view, const ev_head *head, const assist_manual_opened *event, ev_out *out);
void publications_on_manual_link(const ev_view *view, const ev_head *head, const assist_manual_link_recorded *event, ev_out *out);
void publications_on_manual_closed(const ev_view *view, const ev_head *head, const assist_manual_closed *event, ev_out *out);
void publications_on_clock_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
#endif
