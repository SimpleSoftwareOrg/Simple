#include <string.h>

#include "lib/base/core/units.h"
#include "systems/posting/channels/chan_sync_base/chan_sync_base.h"

static const int64_t picture_wait_us = (int64_t)CHAN_SYNC_PICTURE_WAIT_S * CORE_MICROS_PER_SECOND;

static bool picture_is_of(const chan_sync_picture *row, const uint8_t pub_id[CHANNELS_ID_BYTES]) {
    return row->tries != 0 && memcmp(row->pub_id, pub_id, CHANNELS_ID_BYTES) == 0;
}

static chan_sync_picture_step picture_unanswered(const chan_sync_picture *row, int64_t now_us) {
    bool is_spent = row->tries >= CHAN_SYNC_PICTURE_TRIES;
    if (is_spent && row->said == CHANNELS_PICTURE_SILENT) return CHAN_PICTURE_UNCHECKED;
    if (now_us - row->asked_us < picture_wait_us) return CHAN_PICTURE_HOLD;
    return is_spent ? CHAN_PICTURE_UNCHECKED : CHAN_PICTURE_ASK;
}

chan_sync_picture_step chan_sync_picture_gate(const chan_sync_picture *row, const uint8_t pub_id[CHANNELS_ID_BYTES],
                                              int64_t now_us) {
    if (!picture_is_of(row, pub_id)) return CHAN_PICTURE_ASK;
    if (row->said == CHANNELS_PICTURE_REPLACED) return CHAN_PICTURE_REPLACED;
    if (row->said == CHANNELS_PICTURE_MISSING) return CHAN_PICTURE_GONE;
    if (row->said != CHANNELS_PICTURE_SAME) return picture_unanswered(row, now_us);
    return now_us - row->said_us <= picture_wait_us ? CHAN_PICTURE_GO : CHAN_PICTURE_ASK;
}

void chan_sync_picture_on_wanted(chan_sync_picture *row, const ev_head *head, const channels_picture_wanted *event) {
    uint8_t tries = 0;
    if (picture_is_of(row, event->pub_id) && row->said != CHANNELS_PICTURE_SAME) tries = row->tries;
    memset(row, 0, sizeof *row);
    memcpy(row->pub_id, event->pub_id, CHANNELS_ID_BYTES);
    row->asked_us = head->time_us;
    row->tries = tries < CHAN_SYNC_PICTURE_TRIES ? tries + 1u : CHAN_SYNC_PICTURE_TRIES;
}

void chan_sync_picture_on_said(chan_sync_picture *row, const ev_head *head, const channels_picture_said *event) {
    if (!picture_is_of(row, event->pub_id)) return;
    row->said = event->said;
    row->said_us = head->time_us;
}

void chan_sync_picture_on_ended(chan_sync_picture *row, const channels_ended *event) {
    if (event->result == CHANNELS_RESULT_CONTENT_REFUSED && picture_is_of(row, event->pub_id)) memset(row, 0, sizeof *row);
}

uint32_t chan_sync_picture_hold_s(const chan_sync_book *book, uint8_t channel, int64_t now_us) {
    const chan_sync_picture *row = &book->pictures[channel - 1];
    uint32_t index;
    int64_t left_s;
    uint32_t left = 0;
    if (chan_sync_picture_gate(row, row->pub_id, now_us) != CHAN_PICTURE_HOLD) return 0;
    index = chan_sync_find_by_pub(book, row->pub_id);
    if (index == CHAN_SYNC_QUEUE_CAP || book->items[index].phase != CHAN_PHASE_DUE) return 0;
    left_s = (row->asked_us + picture_wait_us - now_us + CORE_MICROS_PER_SECOND - 1) / CORE_MICROS_PER_SECOND;
    if (left_s > CHAN_SYNC_PICTURE_WAIT_S) left_s = CHAN_SYNC_PICTURE_WAIT_S;
    memcpy(&left, &left_s, sizeof left);
    return left;
}

uint32_t chan_sync_pick_follow(const chan_sync_book *book, uint8_t channel) {
    uint32_t best = CHAN_SYNC_QUEUE_CAP;
    for (uint32_t index = 0; index < CHAN_SYNC_QUEUE_CAP; index++) {
        const chan_sync_item *item = &book->items[index];
        if (item->channel != channel || item->phase != CHAN_PHASE_DUE || item->wait_s != 0 || chan_sync_is_send(item)) continue;
        if (best == CHAN_SYNC_QUEUE_CAP || item->order < book->items[best].order) best = index;
    }
    return best;
}
