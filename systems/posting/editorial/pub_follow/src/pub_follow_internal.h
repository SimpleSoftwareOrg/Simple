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
#include "systems/posting/editorial/week_batch/week_batch.h"
#include "systems/posting/editorial/pub_follow/pub_follow.h"
#include "systems/posting/shared/posting_content/posting_content.h"

typedef struct pub_follow_scratch {
    draft_form_room room;
    draft_form_draft draft;
    editorial_draft_wanted request;
} pub_follow_scratch;

const publications_book *pub_follow_read_publications(const ev_view *view);
const posts_state *pub_follow_read_posts(const ev_view *view);
const drafting_state *pub_follow_read_drafting(const ev_view *view);
const posting_content_state *pub_follow_read_content(const ev_view *view);
const rules_state *pub_follow_read_rules(const ev_view *view);
const week_batch_state *pub_follow_read_week_batch(const ev_view *view);
const pub_follow_state *pub_follow_read_follow(const ev_view *view);

bool pub_follow_is_found(const pub_follow_state *state, const editorial_pub_live *event);
bool pub_follow_emit_post_stale(ev_out *out, const editorial_post_stale *event);
unsigned char *pub_follow_emit_edit(ev_out *out, const editorial_draft_wanted *event, uint32_t tail_bytes);
bool pub_follow_emit_pub_due(ev_out *out, const editorial_pub_due *event);
unsigned char *pub_follow_emit_pub_follow_op(ev_out *out, const editorial_pub_follow_op *event,
                                             uint32_t tail_bytes);
bool pub_follow_emit_pub_follow_alert(ev_out *out, const editorial_pub_follow_alert *event);
unsigned char *pub_follow_emit_pub_failed_report(ev_out *out, const editorial_pub_failed_report *event, uint32_t tail_bytes);
bool pub_follow_emit_pub_follow_closed(ev_out *out, const editorial_pub_follow_closed *event);
unsigned char *pub_follow_emit_address(ev_out *out, const channels_address *event, uint32_t tail_bytes);

uint32_t pub_follow_find_action_key(const pub_follow_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                                    uint8_t channel);
uint32_t pub_follow_find_action_old(const pub_follow_state *state, const uint8_t old_pub_id[EDITORIAL_ID_BYTES],
                                    uint8_t channel);
uint32_t pub_follow_find_mark(const pub_follow_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                              uint8_t channel);
pub_follow_action *pub_follow_alloc_action(pub_follow_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                                           uint8_t channel);
typedef struct pub_follow_mark_value {
    int64_t changed_us;
    uint8_t state;
} pub_follow_mark_value;

void pub_follow_set_mark(pub_follow_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel,
                         pub_follow_mark_value value);
void pub_follow_bump_dropped(pub_follow_state *state);

void pub_follow_book_on_op(void *state, const ev_head *head, const editorial_pub_follow_op *event, ev_bytes tail);
void pub_follow_book_on_alert(void *state, const ev_head *head, const editorial_pub_follow_alert *event);
void pub_follow_book_on_closed(void *state, const ev_head *head, const editorial_pub_follow_closed *event);
void pub_follow_book_on_pub_live(void *state, const ev_head *head, const editorial_pub_live *event);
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
void pub_follow_withdraw_late(const ev_view *view, const editorial_pub_live *event, const posts_entry *post, ev_out *out);
void pub_follow_tell_late(const ev_view *view, const ev_head *head, const editorial_pub_live *event, ev_out *out);
void pub_follow_on_pub_live(const ev_view *view, const ev_head *head, const editorial_pub_live *event, ev_out *out);
void pub_follow_on_chan_ended(const ev_view *view, const ev_head *head, const channels_ended *event, ev_out *out);
void pub_follow_offer_again(const ev_view *view, uint8_t channel, ev_out *out);
bool pub_follow_place_holds(const ev_view *view, const pub_follow_action *action);
bool pub_follow_channel_can(const ev_view *view, const pub_follow_action *action);
bool pub_follow_is_replaced_or_withdrawn(const ev_view *view, const pub_follow_action *action);
uint8_t pub_follow_reason_of(uint8_t operation, pub_follow_hold hold);
bool pub_follow_ends_deletion(uint8_t reason);
bool pub_follow_is_settled(const pub_follow_action *action);
bool pub_follow_left_to_person(const pub_follow_action *action);
void pub_follow_give_up_change(ev_out *out, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel, const char *words);

#endif
