#ifndef SYSTEMS_POSTING_CHANNELS_CHAN_WATCH_SRC_CHAN_WATCH_GLUE_H
#define SYSTEMS_POSTING_CHANNELS_CHAN_WATCH_SRC_CHAN_WATCH_GLUE_H

#include "systems/posting/channels/chan_sync_base/chan_sync_base.h"
#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/posting/channels/chan_watch/chan_watch.h"
#include "systems/posting/shared/posting_content/posting_content.h"

enum {
    CHAN_WATCH_SLOT_PUB_LIVE = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    CHAN_WATCH_SLOT_PUB_FAILED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1,
    CHAN_WATCH_SLOT_POST_WITHDRAWN = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 2,
    CHAN_WATCH_SLOT_PUB_DUE = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 3,
    CHAN_WATCH_SLOT_CHANNEL_DESC = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 4,
    CHAN_WATCH_SLOT_CHANNEL_SET = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 5
};

enum {
    CHAN_WATCH_ACT_NONE = 0,
    CHAN_WATCH_ACT_CONFIRMED = 1,
    CHAN_WATCH_ACT_ABSENT_FIRST = 2,
    CHAN_WATCH_ACT_GONE = 3,
    CHAN_WATCH_ACT_REJECTED_AFTER = 4,
    CHAN_WATCH_ACT_RATE_LIMITED = 5,
    CHAN_WATCH_ACT_QUEUE_BUSY = 6,
    CHAN_WATCH_ACT_RETRY = 7,
    CHAN_WATCH_ACT_ASK_LIST = 8,
    CHAN_WATCH_HTTP_NOT_FOUND = 404
};

typedef struct chan_watch_after {
    chan_watch_book book;
    ev_head head;
    bool begun;
    uint8_t reserved[7];
} chan_watch_after;

typedef struct chan_watch_parsed_done {
    uint32_t wait_s;
    uint32_t error_code;
    uint16_t http_status;
    uint8_t action;
    uint8_t remote_bytes;
    uint8_t absent_count;
    uint8_t answered;
    uint8_t blind;
    uint8_t reserved;
    char remote_id[CHANNELS_DONE_REMOTE_ID_MAX];
} chan_watch_parsed_done;

_Static_assert(sizeof(chan_watch_after) <= CHAN_WATCH_SCRATCH_BYTES, "after scratch fits declared bytes");

__attribute__((warn_unused_result)) const chan_watch_book *chan_watch_read_book(const ev_view *view);
__attribute__((warn_unused_result)) const posting_content_state *chan_watch_read_content(const ev_view *view);

__attribute__((warn_unused_result)) bool chan_watch_emit_started(ev_out *out, const channels_watch_started *event);
__attribute__((warn_unused_result)) bool chan_watch_emit_want(ev_out *out, const outcall_want *event);
__attribute__((warn_unused_result)) unsigned char *chan_watch_emit_confirmed(ev_out *out, const channels_confirmed *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool chan_watch_emit_gone(ev_out *out, const channels_gone *event);
__attribute__((warn_unused_result)) unsigned char *chan_watch_emit_rejected_after(ev_out *out, const channels_rejected_after *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool chan_watch_emit_alert(ev_out *out, const channels_alert *event);

void chan_watch_on_clock_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void chan_watch_on_outcall_done(const ev_view *view, const ev_head *head, const outcall_done *event, ev_out *out);
void chan_watch_on_rt_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out);
void chan_watch_on_watch_config(const ev_view *view, const ev_head *head, const channels_watch_config *event, ev_out *out);
void chan_watch_on_watch_until_set(const ev_view *view, const ev_head *head, const channels_watch_until_set *event,
                              ev_out *out);
void chan_watch_on_channels_started(const ev_view *view, const ev_head *head, const channels_started *event, ev_out *out);
void chan_watch_on_channels_ended(const ev_view *view, const ev_head *head, const channels_ended *event, ev_out *out);
void chan_watch_on_pub_live(const ev_view *view, const ev_head *head, const editorial_pub_live *event, ev_out *out);
void chan_watch_on_pub_failed(const ev_view *view, const ev_head *head, const editorial_pub_failed *event, ev_out *out);
void chan_watch_on_post_withdrawn(const ev_view *view, const ev_head *head, const editorial_post_withdrawn *event,
                             ev_out *out);
void chan_watch_on_pub_due(const ev_view *view, const ev_head *head, const editorial_pub_due *event, ev_out *out);
void chan_watch_on_channel_desc(const ev_view *view, const ev_head *head, const editorial_channel_desc *event, ev_out *out);
void chan_watch_on_channel_set(const ev_view *view, const ev_head *head, const editorial_channel_set *event, ev_out *out);

void chan_watch_book_on_watch_config(chan_watch_book *book, const ev_head *head, const channels_watch_config *event);
void chan_watch_book_on_watch_started(chan_watch_book *book, const ev_head *head, const channels_watch_started *event);
void chan_watch_book_on_watch_until_set(chan_watch_book *book, const ev_head *head, const channels_watch_until_set *event);
void chan_watch_book_on_confirmed(chan_watch_book *book, const ev_head *head, const channels_confirmed *event, ev_bytes tail);
void chan_watch_book_on_gone(chan_watch_book *book, const ev_head *head, const channels_gone *event);
void chan_watch_book_on_rejected_after(chan_watch_book *book, const ev_head *head, const channels_rejected_after *event,
                                  ev_bytes tail);
void chan_watch_book_on_alert(chan_watch_book *book, const ev_head *head, const channels_alert *event);
void chan_watch_book_on_channels_started(chan_watch_book *book, const ev_head *head, const channels_started *event);
void chan_watch_book_on_channels_ended(chan_watch_book *book, const ev_head *head, const channels_ended *event);
__attribute__((warn_unused_result)) bool chan_watch_free_reactor(chan_watch_book *book, const outcall_done *event);
void chan_watch_book_on_outcall_done(chan_watch_book *book, const ev_head *head, const outcall_done *event);
void chan_watch_book_on_clock_tick(chan_watch_book *book, const ev_head *head, const clock_tick *event);
void chan_watch_book_on_clock_wake(chan_watch_book *book, const ev_head *head, const clock_wake *event);
void chan_watch_book_on_rt_started(chan_watch_book *book, const ev_head *head, const ev_started *event);
void chan_watch_book_on_pub_live(chan_watch_book *book, const ev_head *head, const editorial_pub_live *event, ev_bytes tail);
void chan_watch_book_on_pub_failed(chan_watch_book *book, const ev_head *head, const editorial_pub_failed *event);
void chan_watch_book_on_post_withdrawn(chan_watch_book *book, const ev_head *head, const editorial_post_withdrawn *event);
void chan_watch_book_on_pub_due(chan_watch_book *book, const ev_head *head, const editorial_pub_due *event);
void chan_watch_book_on_channel_desc(chan_watch_book *book, const ev_head *head, const editorial_channel_desc *event);
void chan_watch_book_on_channel_set(chan_watch_book *book, const ev_head *head, const editorial_channel_set *event);

__attribute__((warn_unused_result)) chan_watch_after *chan_watch_begin(const ev_view *view, const ev_head *head, ev_out *out);
__attribute__((warn_unused_result)) chan_watch_after *chan_watch_after_of(ev_out *out);
void chan_watch_wake_after_step(ev_out *out);
void chan_watch_wake_after_tick(ev_out *out, const clock_tick *tick);
void chan_watch_wake_after_start(ev_out *out);

__attribute__((warn_unused_result)) bool chan_watch_valid_channel(uint8_t channel);
__attribute__((warn_unused_result)) bool chan_watch_chan_watchable(const chan_watch_channel *chan);
__attribute__((warn_unused_result)) bool chan_watch_chan_flying(const chan_watch_book *book, uint8_t channel);
__attribute__((warn_unused_result)) int64_t chan_watch_time_utc(const ev_head *head);
__attribute__((warn_unused_result)) int64_t chan_watch_span_end(int64_t live_utc, uint16_t watch_days);
__attribute__((warn_unused_result)) uint32_t chan_watch_clamp_wait(uint32_t wait_s);
__attribute__((warn_unused_result)) uint32_t chan_watch_backoff_s(uint32_t base_s, uint32_t cap_s, uint8_t count);
__attribute__((warn_unused_result)) uint32_t chan_watch_left_after(uint32_t left_s, uint8_t fresh, uint64_t step_s);
__attribute__((warn_unused_result)) uint32_t chan_watch_next_call_of(const chan_watch_book *book);
__attribute__((warn_unused_result)) uint32_t chan_watch_find_item(const chan_watch_book *book, const uint8_t pub_id[CHANNELS_ID_BYTES]);
__attribute__((warn_unused_result)) uint32_t chan_watch_find_unwatched(const chan_watch_book *book, const uint8_t pub_id[CHANNELS_ID_BYTES]);
__attribute__((warn_unused_result)) uint32_t chan_watch_find_link(const chan_watch_book *book, const uint8_t pub_id[CHANNELS_ID_BYTES]);
__attribute__((warn_unused_result)) bool chan_watch_is_channel_answer(const outcall_done *event);
__attribute__((warn_unused_result)) uint32_t chan_watch_find_flying_for_done(const chan_watch_book *book, const outcall_done *event);
__attribute__((warn_unused_result)) uint32_t chan_watch_alloc_item_slot(chan_watch_book *book);
__attribute__((warn_unused_result)) uint32_t chan_watch_alloc_unwatched_slot(chan_watch_book *book);
__attribute__((warn_unused_result)) uint32_t chan_watch_alloc_link_slot(chan_watch_book *book);
__attribute__((warn_unused_result)) uint32_t chan_watch_pick_ready(const chan_watch_book *book, uint8_t channel);
__attribute__((warn_unused_result)) const chan_sync_book *chan_watch_read_sync(const ev_view *view);
void chan_watch_tell_gone_unread(chan_watch_after *after, uint32_t index, ev_out *out);
void chan_watch_classify_done(const chan_watch_policy *policy, const chan_watch_item *item, const outcall_done *event,
                         chan_watch_parsed_done *out);
__attribute__((warn_unused_result)) bool chan_watch_item_active(const chan_watch_item *item);
__attribute__((warn_unused_result)) bool chan_watch_item_expired(const chan_watch_item *item, int64_t now_utc, bool time_known);
void chan_watch_copy_remote_id(chan_watch_item *item, const void *bytes, uint32_t len);
void chan_watch_apply_done_to_book(chan_watch_book *book, const ev_head *head, const outcall_done *event,
                              const chan_watch_parsed_done *parsed);

#endif
