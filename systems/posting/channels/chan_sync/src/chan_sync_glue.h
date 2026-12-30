#ifndef SYSTEMS_POSTING_CHANNELS_CHAN_SYNC_SRC_CHAN_SYNC_GLUE_H
#define SYSTEMS_POSTING_CHANNELS_CHAN_SYNC_SRC_CHAN_SYNC_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/posting/channels/chan_sync/chan_sync.h"
#include "systems/posting/channels/chan_sync_fold/chan_sync_fold.h"
#include "systems/posting/shared/posting_content/posting_content.h"

enum {
    CHAN_SYNC_SLOT_PUB_DUE = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    CHAN_SYNC_SLOT_CHANNEL_DESC = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1,
    CHAN_SYNC_SLOT_CHANNEL_SET = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 2,
    CHAN_SYNC_SLOT_PUB_FOLLOW = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 3,
    CHAN_SYNC_SLOT_MISSED_LIMIT = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 4,
    CHAN_SYNC_SLOT_FOLLOW_ALERT = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 5,
    CHAN_SYNC_SLOT_ACCOUNT = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 6
};

typedef struct chan_sync_after {
    chan_sync_book book;
    const posting_content_state *content;
    ev_head head;
    bool begun;
    bool refused_late;
    uint8_t reserved[6];
} chan_sync_after;

typedef struct chan_sync_parsed_done {
    uint8_t result;
    uint8_t reason;
    uint8_t retryable;
    uint8_t verdict;
    uint8_t remote_bytes;
    uint8_t media_count;
    uint8_t reserved[2];
    uint16_t http_status;
    uint16_t pad;
    uint32_t wait_s;
    char remote_id[CHANNELS_DONE_REMOTE_ID_MAX];
} chan_sync_parsed_done;

_Static_assert(CHAN_SYNC_FOLD_CLASS_LISTING == EDITORIAL_CLASS_LISTING, "fold listing class matches editorial");
_Static_assert(CHAN_SYNC_FOLD_TWO_STEP_FLAG == EDITORIAL_CHAN_TWO_STEP, "fold two-step flag matches editorial");
_Static_assert(CHAN_SYNC_MODE_API == EDITORIAL_MODE_API, "api mode matches editorial");

_Static_assert(sizeof(chan_sync_after) <= CHAN_SYNC_SCRATCH_BYTES, "after scratch fits declared bytes");

__attribute__((warn_unused_result)) const chan_sync_book *chan_sync_read_book(const ev_view *view);
__attribute__((warn_unused_result)) const posting_content_state *chan_sync_read_content(const ev_view *view);

__attribute__((warn_unused_result)) bool chan_sync_emit_started(ev_out *out, const channels_started *event);
__attribute__((warn_unused_result)) bool chan_sync_emit_want(ev_out *out, const outcall_want *event);
__attribute__((warn_unused_result)) unsigned char *chan_sync_emit_ended(ev_out *out, const channels_ended *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *chan_sync_emit_carousel_item_ready(ev_out *out, const channels_carousel_item_ready *event,
                                                                                      uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *chan_sync_emit_refusal_text(ev_out *out, const channels_refusal_text *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool chan_sync_emit_quota_read(ev_out *out, const channels_quota_read *event);
__attribute__((warn_unused_result)) bool chan_sync_emit_quota_failed(ev_out *out, const channels_quota_failed *event);
__attribute__((warn_unused_result)) bool chan_sync_emit_check_wanted(ev_out *out, const channels_check_wanted *event);
__attribute__((warn_unused_result)) unsigned char *chan_sync_emit_check_result(ev_out *out, const channels_check_result *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool chan_sync_emit_alert(ev_out *out, const channels_alert *event);
void chan_sync_emit_refused(ev_out *out, const channels_story_refused *event);

void chan_sync_on_clock_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void chan_sync_on_store_seen(const ev_view *view, const ev_head *head, const channels_store_seen *event, ev_out *out);
void chan_sync_on_picture_said(const ev_view *view, const ev_head *head, const channels_picture_said *event, ev_out *out);
void chan_sync_book_on_account(chan_sync_book *book, const ev_head *head, const editorial_channel_account *event);
void chan_sync_book_on_store_seen(chan_sync_book *book, const ev_head *head, const channels_store_seen *event);
void chan_sync_book_on_picture_wanted(chan_sync_book *book, const ev_head *head, const channels_picture_wanted *event);
void chan_sync_book_on_picture_said(chan_sync_book *book, const ev_head *head, const channels_picture_said *event);
void chan_sync_on_outcall_done(const ev_view *view, const ev_head *head, const outcall_done *event, ev_out *out);
void chan_sync_on_rt_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out);
void chan_sync_on_switch_set(const ev_view *view, const ev_head *head, const channels_switch_set *event, ev_out *out);
void chan_sync_on_pub_due(const ev_view *view, const ev_head *head, const editorial_pub_due *event, ev_out *out);
void chan_sync_on_channel_desc(const ev_view *view, const ev_head *head, const editorial_channel_desc *event,
                               ev_out *out);
void chan_sync_on_channel_set(const ev_view *view, const ev_head *head, const editorial_channel_set *event,
                              ev_out *out);
void chan_sync_on_pub_follow(const ev_view *view, const ev_head *head, const editorial_pub_follow_op *event,
                             ev_out *out);

void chan_sync_book_on_clock_tick(chan_sync_book *book, const ev_head *head, const clock_tick *event);
void chan_sync_book_on_clock_wake(chan_sync_book *book, const ev_head *head, const clock_wake *event);
void chan_sync_book_on_outcall_go(chan_sync_book *book, const ev_head *head, const outcall_go *event);
__attribute__((warn_unused_result)) bool chan_sync_ends_at_start(const chan_sync_item *item);
void chan_sync_book_on_rt_started(chan_sync_book *book, const ev_head *head, const ev_started *event);
void chan_sync_book_on_pub_due(chan_sync_book *book, const ev_head *head, const editorial_pub_due *event);
void chan_sync_book_on_channel_desc(chan_sync_book *book, const ev_head *head, const editorial_channel_desc *event);
void chan_sync_book_on_missed_limit(chan_sync_book *book, const ev_head *head, const editorial_missed_limit_set *event);
void chan_sync_book_on_follow_alert(chan_sync_book *book, const ev_head *head, const editorial_pub_follow_alert *event);
void chan_sync_note_no_room(chan_sync_book *book, uint8_t channel, uint8_t kind);
void chan_sync_book_on_channel_set(chan_sync_book *book, const ev_head *head, const editorial_channel_set *event);
void chan_sync_book_on_pub_follow(chan_sync_book *book, const ev_head *head, const editorial_pub_follow_op *event,
                                  ev_bytes tail);

__attribute__((warn_unused_result)) chan_sync_after *chan_sync_begin(const ev_view *view, const ev_head *head, ev_out *out);
__attribute__((warn_unused_result)) chan_sync_after *chan_sync_after_of(ev_out *out);
void chan_sync_wake_after_step(ev_out *out);
void chan_sync_wake_after_tick(ev_out *out, const clock_tick *tick);
void chan_sync_wake_after_start(ev_out *out);

void chan_sync_classify_done(const chan_sync_item *item, const outcall_done *event, chan_sync_parsed_done *out);
__attribute__((warn_unused_result)) bool chan_sync_has_moved(const chan_sync_channel *chan, const outcall_done *event);
__attribute__((warn_unused_result)) bool chan_sync_answer_is_of_before(const chan_sync_channel *chan, const chan_sync_item *item,
                                                                      const outcall_done *event, const chan_sync_parsed_done *parsed);
void chan_sync_quota_on_done(chan_sync_after *after, const outcall_done *event, uint8_t channel, ev_out *out);
__attribute__((warn_unused_result)) bool chan_sync_start_quota(chan_sync_after *after, uint8_t channel, const chan_sync_item *due, ev_out *out);

__attribute__((warn_unused_result)) bool chan_sync_emit_picture_wanted(ev_out *out, const channels_picture_wanted *event);
__attribute__((warn_unused_result)) chan_sync_picture_step chan_sync_picture_of(const chan_sync_after *after, const chan_sync_item *item);
__attribute__((warn_unused_result)) bool chan_sync_refuse_unsent(chan_sync_after *after, uint32_t index, ev_out *out);
__attribute__((warn_unused_result)) bool chan_sync_hand_over(chan_sync_after *after, uint8_t channel, ev_out *out);
void chan_sync_tell_room(chan_sync_after *after, ev_out *out);
__attribute__((warn_unused_result)) uint32_t chan_sync_room_need(const chan_sync_book *book, uint8_t channel, bool *ready);

#endif
