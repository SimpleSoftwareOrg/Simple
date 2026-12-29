#ifndef SYSTEMS_POSTING_EDITORIAL_PUB_FOLLOW_SRC_PUB_FOLLOW_INTERNAL_H
#define SYSTEMS_POSTING_EDITORIAL_PUB_FOLLOW_SRC_PUB_FOLLOW_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/drafting/drafting.h"
#include "systems/posting/editorial/posts/posts.h"
#include "systems/posting/editorial/publications/publications.h"
#include "systems/posting/editorial/pub_follow/pub_follow.h"
#include "systems/posting/editorial/pub_follow_book/pub_follow_book_write.h"
#include "systems/posting/shared/posting_content/posting_content.h"

typedef struct pub_follow_scratch {
    draft_form_room room;
    draft_form_draft draft;
    editorial_draft_wanted request;
} pub_follow_scratch;

typedef struct pub_follow_before {
    uint32_t revision;
    uint8_t channel;
    uint8_t reserved[3];
} pub_follow_before;

__attribute__((warn_unused_result)) uint8_t pub_follow_event_reason(const ev_view *view, const uint8_t post_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) const publications_record *pub_follow_live_before(const pub_follow_state *follow, const publications_book *book,
                                                                                      const uint8_t post_id[EDITORIAL_ID_BYTES], pub_follow_before before);
__attribute__((warn_unused_result)) const publications_book *pub_follow_read_publications(const ev_view *view);
__attribute__((warn_unused_result)) const posts_state *pub_follow_read_posts(const ev_view *view);
__attribute__((warn_unused_result)) const drafting_state *pub_follow_read_drafting(const ev_view *view);
__attribute__((warn_unused_result)) const posting_content_state *pub_follow_read_content(const ev_view *view);
__attribute__((warn_unused_result)) const pub_follow_state *pub_follow_read_follow(const ev_view *view);

__attribute__((warn_unused_result)) bool pub_follow_is_found(const pub_follow_state *state, const editorial_pub_live *event);
__attribute__((warn_unused_result)) bool pub_follow_emit_post_stale(ev_out *out, const editorial_post_stale *event);
__attribute__((warn_unused_result)) unsigned char *pub_follow_emit_edit(ev_out *out, const editorial_draft_wanted *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool pub_follow_emit_pub_due(ev_out *out, const editorial_pub_due *event);
__attribute__((warn_unused_result)) unsigned char *pub_follow_emit_pub_follow_op(ev_out *out, const editorial_pub_follow_op *event,
                                                                                 uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool pub_follow_emit_pub_follow_alert(ev_out *out, const editorial_pub_follow_alert *event);
__attribute__((warn_unused_result)) unsigned char *pub_follow_emit_pub_failed_report(ev_out *out, const editorial_pub_failed_report *event,
                                                                                     uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool pub_follow_emit_pub_follow_closed(ev_out *out, const editorial_pub_follow_closed *event);
__attribute__((warn_unused_result)) unsigned char *pub_follow_emit_address(ev_out *out, const channels_address *event, uint32_t tail_bytes);

void pub_follow_book_on_pub_live(void *state, const ev_head *head, const editorial_pub_live *event, ev_bytes tail);
void pub_follow_book_on_pub_failed(void *state, const ev_head *head, const editorial_pub_failed *event);
void pub_follow_book_on_pub_unknown(void *state, const ev_head *head, const editorial_pub_unknown *event);
void pub_follow_book_on_chan_started(void *state, const ev_head *head, const channels_started *event);
void pub_follow_book_on_chan_ended(void *state, const ev_head *head, const channels_ended *event);

void pub_follow_on_attention(const ev_view *view, const ev_head *head, const editorial_pub_attention *event,
                             ev_out *out);
void pub_follow_on_post_approved(const ev_view *view, const ev_head *head, const editorial_post_approved *event,
                                 ev_out *out);
void pub_follow_on_week_batch_released(const ev_view *view, const ev_head *head,
                                       const editorial_week_batch_released *event, ev_out *out);
void pub_follow_on_clock_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void pub_follow_on_post_withdrawn(const ev_view *view, const ev_head *head, const editorial_post_withdrawn *event,
                                  ev_out *out);
__attribute__((warn_unused_result)) bool pub_follow_stays_withdrawn(const ev_view *view, const editorial_pub_live *event, const publications_record *record,
                                                                    ev_out *out);
__attribute__((warn_unused_result)) bool pub_follow_withdraw_late(const ev_view *view, const editorial_pub_live *event,
                                                                  const editorial_post_withdrawn *withdrawn, ev_out *out);
void pub_follow_tell_late(const ev_view *view, const ev_head *head, const editorial_pub_live *event, ev_out *out);
void pub_follow_on_pub_live(const ev_view *view, const ev_head *head, const editorial_pub_live *event, ev_out *out);
void pub_follow_on_chan_ended(const ev_view *view, const ev_head *head, const channels_ended *event, ev_out *out);
void pub_follow_offer_again(const ev_view *view, uint8_t channel, ev_out *out);
__attribute__((warn_unused_result)) bool pub_follow_place_holds(const ev_view *view, const pub_follow_action *action);
__attribute__((warn_unused_result)) bool pub_follow_channel_can(const ev_view *view, const pub_follow_action *action);
__attribute__((warn_unused_result)) bool pub_follow_text_is_late(const ev_view *view, const uint8_t post_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) bool pub_follow_is_replaced_or_withdrawn(const ev_view *view, const pub_follow_action *action);
__attribute__((warn_unused_result)) bool pub_follow_left_to_a_hand(pub_follow_hold hold);
__attribute__((warn_unused_result)) const char *pub_follow_words_of_hold(pub_follow_hold hold);
__attribute__((warn_unused_result)) uint8_t pub_follow_reason_of(uint8_t operation, pub_follow_hold hold);
__attribute__((warn_unused_result)) bool pub_follow_missed_but_seen(const pub_follow_state *state, const channels_ended *event);
__attribute__((warn_unused_result)) bool pub_follow_is_settled(const pub_follow_action *action);
void pub_follow_give_up_change(ev_out *out, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel, const char *words);
void pub_follow_on_gone(const ev_view *view, const ev_head *head, const channels_gone *event, ev_out *out);

#endif
