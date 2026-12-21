#ifndef SYSTEMS_POSTING_CHANNELS_CHAN_SYNC_SRC_CHAN_SYNC_GLUE_H
#define SYSTEMS_POSTING_CHANNELS_CHAN_SYNC_SRC_CHAN_SYNC_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/posting/channels/chan_sync/chan_sync.h"

enum {
    CHAN_SYNC_SLOT_PUB_DUE = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    CHAN_SYNC_SLOT_CHANNEL_DESC = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1,
    CHAN_SYNC_SLOT_CHANNEL_SET = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 2
};

typedef struct chan_sync_after {
    chan_sync_book book;
    ev_head head;
    bool begun;
    uint8_t reserved[7];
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

_Static_assert(sizeof(chan_sync_after) <= CHAN_SYNC_SCRATCH_BYTES, "after scratch fits declared bytes");

const chan_sync_book *chan_sync_read_book(const ev_view *view);

bool chan_sync_emit_started(ev_out *out, const channels_started *event);
bool chan_sync_emit_want(ev_out *out, const outcall_want *event);
unsigned char *chan_sync_emit_ended(ev_out *out, const channels_ended *event, uint32_t tail_bytes);
unsigned char *chan_sync_emit_carousel_item_ready(ev_out *out, const channels_carousel_item_ready *event,
                                                  uint32_t tail_bytes);
bool chan_sync_emit_quota_read(ev_out *out, const channels_quota_read *event);
bool chan_sync_emit_quota_failed(ev_out *out, const channels_quota_failed *event);
bool chan_sync_emit_check_wanted(ev_out *out, const channels_check_wanted *event);
unsigned char *chan_sync_emit_check_result(ev_out *out, const channels_check_result *event, uint32_t tail_bytes);
bool chan_sync_emit_alert(ev_out *out, const channels_alert *event);

void chan_sync_on_clock_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void chan_sync_on_outcall_done(const ev_view *view, const ev_head *head, const outcall_done *event, ev_out *out);
void chan_sync_on_rt_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out);
void chan_sync_on_switch_set(const ev_view *view, const ev_head *head, const channels_switch_set *event, ev_out *out);
void chan_sync_on_pub_due(const ev_view *view, const ev_head *head, const editorial_pub_due *event, ev_out *out);
void chan_sync_on_channel_desc(const ev_view *view, const ev_head *head, const editorial_channel_desc *event,
                               ev_out *out);
void chan_sync_on_channel_set(const ev_view *view, const ev_head *head, const editorial_channel_set *event,
                              ev_out *out);

void chan_sync_book_on_switch_set(chan_sync_book *book, const ev_head *head, const channels_switch_set *event);
void chan_sync_book_on_started(chan_sync_book *book, const ev_head *head, const channels_started *event);
void chan_sync_book_on_ended(chan_sync_book *book, const ev_head *head, const channels_ended *event, ev_bytes tail);
void chan_sync_book_on_carousel_item_ready(chan_sync_book *book, const ev_head *head,
                                           const channels_carousel_item_ready *event, ev_bytes tail);
void chan_sync_book_on_quota_read(chan_sync_book *book, const ev_head *head, const channels_quota_read *event);
void chan_sync_book_on_quota_failed(chan_sync_book *book, const ev_head *head, const channels_quota_failed *event);
void chan_sync_book_on_check_wanted(chan_sync_book *book, const ev_head *head, const channels_check_wanted *event);
void chan_sync_book_on_check_result(chan_sync_book *book, const ev_head *head, const channels_check_result *event,
                                    ev_bytes tail);
void chan_sync_book_on_alert(chan_sync_book *book, const ev_head *head, const channels_alert *event);
void chan_sync_book_on_clock_tick(chan_sync_book *book, const ev_head *head, const clock_tick *event);
void chan_sync_book_on_clock_wake(chan_sync_book *book, const ev_head *head, const clock_wake *event);
void chan_sync_book_on_rt_started(chan_sync_book *book, const ev_head *head, const ev_started *event);
void chan_sync_book_on_pub_due(chan_sync_book *book, const ev_head *head, const editorial_pub_due *event);
void chan_sync_book_on_channel_desc(chan_sync_book *book, const ev_head *head, const editorial_channel_desc *event);
void chan_sync_book_on_channel_set(chan_sync_book *book, const ev_head *head, const editorial_channel_set *event);

chan_sync_after *chan_sync_begin(const ev_view *view, const ev_head *head, ev_out *out);
chan_sync_after *chan_sync_after_of(ev_out *out);
void chan_sync_wake_after_step(ev_out *out);
void chan_sync_wake_after_tick(ev_out *out, const clock_tick *tick);
void chan_sync_wake_after_start(ev_out *out);

uint32_t chan_sync_next_call_of(const chan_sync_book *book);
bool chan_sync_chan_usable(const chan_sync_channel *chan);
bool chan_sync_refresh_due(const chan_sync_channel *chan);
bool chan_sync_refresh_floor_ok(const chan_sync_channel *chan, int64_t now_utc);
bool chan_sync_chan_flying(const chan_sync_book *book, uint8_t channel);
uint32_t chan_sync_find_by_pub(const chan_sync_book *book, const uint8_t pub_id[CHANNELS_ID_BYTES]);
uint32_t chan_sync_find_free(const chan_sync_book *book);
uint32_t chan_sync_pick_check(const chan_sync_book *book, uint8_t channel);
uint32_t chan_sync_pick_due(const chan_sync_book *book, uint8_t channel);
void chan_sync_classify_done(const chan_sync_channel *chan, const chan_sync_item *item, const outcall_done *event,
                             chan_sync_parsed_done *out);
void chan_sync_quota_on_done(chan_sync_after *after, const outcall_done *event, uint8_t channel, ev_out *out);
bool chan_sync_start_quota(chan_sync_after *after, uint8_t channel, const chan_sync_item *due, ev_out *out);
void chan_sync_item_set_stage(chan_sync_item *item, uint8_t stage);

#endif
