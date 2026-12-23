#ifndef SYSTEMS_POSTING_CHANNELS_CHAN_SYNC_FOLD_CHAN_SYNC_FOLD_H
#define SYSTEMS_POSTING_CHANNELS_CHAN_SYNC_FOLD_CHAN_SYNC_FOLD_H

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
void chan_sync_book_on_carousel_item_ready(chan_sync_book *book, const ev_head *head,
                                           const channels_carousel_item_ready *event, ev_bytes tail);
void chan_sync_book_on_switch_set(chan_sync_book *book, const ev_head *head, const channels_switch_set *event);
void chan_sync_book_on_outcall_done(chan_sync_book *book, const ev_head *head, const outcall_done *event);
void chan_sync_book_on_started(chan_sync_book *book, const ev_head *head, const channels_started *event);
void chan_sync_book_on_ended(chan_sync_book *book, const ev_head *head, const channels_ended *event, ev_bytes tail);

#endif
