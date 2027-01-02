#ifndef SYSTEMS_POSTING_CHANNELS_CHAN_SYNC_FOLD_CHAN_SYNC_FOLD_H
#define SYSTEMS_POSTING_CHANNELS_CHAN_SYNC_FOLD_CHAN_SYNC_FOLD_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/channels/chan_sync_base/chan_sync_base.h"
#include "systems/posting/shared/posting_media/posting_media.h"

enum {
    CHAN_SYNC_FOLD_CLASS_LISTING = 1,
    CHAN_SYNC_FOLD_TWO_STEP_FLAG = 8
};

void chan_sync_item_set_stage(chan_sync_item *item, uint8_t stage);
void chan_sync_item_leaves_as(chan_sync_item *item, uint8_t step);
void chan_sync_book_on_carousel_item_ready(chan_sync_book *book, const ev_head *head,
                                           const channels_carousel_item_ready *event, ev_bytes tail);
void chan_sync_book_on_switch_set(chan_sync_book *book, const ev_head *head, const channels_switch_set *event);
void chan_sync_book_on_outcall_done(chan_sync_book *book, const ev_head *head, const outcall_done *event);
void chan_sync_book_on_started(chan_sync_book *book, const ev_head *head, const channels_started *event);
void chan_sync_book_on_ended(chan_sync_book *book, const ev_head *head, const channels_ended *event, ev_bytes tail);
void chan_sync_chan_serves(chan_sync_channel *chan, uint8_t service);
void chan_sync_book_on_quota_read(chan_sync_book *book, const ev_head *head, const channels_quota_read *event);
void chan_sync_book_on_quota_failed(chan_sync_book *book, const ev_head *head, const channels_quota_failed *event);
void chan_sync_book_on_check_wanted(chan_sync_book *book, const ev_head *head, const channels_check_wanted *event);
void chan_sync_book_on_check_result(chan_sync_book *book, const ev_head *head, const channels_check_result *event,
                                    ev_bytes tail);
void chan_sync_book_on_alert(chan_sync_book *book, const ev_head *head, const channels_alert *event);
void chan_sync_book_on_outcall_go(chan_sync_book *book, const ev_head *head, const outcall_go *event);
__attribute__((warn_unused_result)) bool chan_sync_ends_at_start(const chan_sync_item *item);
void chan_sync_book_on_picture_wanted(chan_sync_book *book, const ev_head *head, const channels_picture_wanted *event);
void chan_sync_book_on_picture_said(chan_sync_book *book, const ev_head *head, const channels_picture_said *event);

#endif
