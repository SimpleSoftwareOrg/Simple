#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/channels/chan_sync_fold/chan_sync_fold.h"

static bool valid_channel(uint8_t channel) {
    return channel >= 1 && channel <= CHANNELS_CHANNELS_MAX;
}

static void set_channel_wait(chan_sync_channel *chan, uint32_t wait_s, bool is_quota) {
    if (wait_s > chan->wait_s) {
        chan->wait_s = wait_s;
        chan->fresh = 1;
        chan->wait_is_quota = is_quota ? 1 : 0;
    } else if (wait_s == chan->wait_s && is_quota) {
        chan->wait_is_quota = 1;
    }
}

void chan_sync_chan_serves(chan_sync_channel *chan, uint8_t service) {
    if (chan->service != service) {
        chan->wait_s = 0;
        chan->fresh = 0;
        chan->wait_is_quota = 0;
    }
    chan->service = service;
}

void chan_sync_book_on_quota_read(chan_sync_book *book, const ev_head *head, const channels_quota_read *event) {
    posting_media_quota_reading reading;
    chan_sync_channel *chan;
    uint32_t wait_s;
    (void)head;
    if (book == NULL || event == NULL || !valid_channel(event->channel)) return;
    chan = &book->channels[event->channel - 1];
    reading = (posting_media_quota_reading){event->used, event->total};
    wait_s = posting_media_quota_set_reading(&chan->quota, event->read_utc, &reading);
    if (wait_s > 0) {
        set_channel_wait(chan, wait_s, true);
        return;
    }
    if (chan->wait_is_quota != 0) {
        chan->wait_s = 0;
        chan->fresh = 0;
        chan->wait_is_quota = 0;
    }
}

static void quota_failed_reading(chan_sync_channel *chan, const channels_quota_failed *event) {
    posting_media_quota_clear(&chan->quota);
    if (event->result == CHANNELS_RESULT_AUTH_REFUSED) {
        chan->halted = 1;
        chan->halt_reason = event->outcall_outcome == OUTCALL_OUTCOME_NOT_CONFIGURED
                                ? CHANNELS_ALERT_NOT_CONFIGURED : CHANNELS_ALERT_AUTH_EXPIRED;
        return;
    }
    if (event->result == CHANNELS_RESULT_RATE_LIMITED) {
        set_channel_wait(chan, posting_media_clamp_wait(event->wait_s), false);
        return;
    }
    set_channel_wait(chan, event->wait_s > 0 ? posting_media_clamp_wait(event->wait_s) : CHAN_SYNC_RETRY_BASE_S,
                     true);
}

void chan_sync_book_on_quota_failed(chan_sync_book *book, const ev_head *head, const channels_quota_failed *event) {
    (void)head;
    if (book == NULL || event == NULL || !valid_channel(event->channel)) return;
    quota_failed_reading(&book->channels[event->channel - 1], event);
}

void chan_sync_book_on_check_wanted(chan_sync_book *book, const ev_head *head, const channels_check_wanted *event) {
    (void)head;
    if (!valid_channel(event->channel)) return;
    uint32_t index = chan_sync_find_by_pub(book, event->pub_id);
    if (index == CHAN_SYNC_QUEUE_CAP) return;
    chan_sync_item *item = &book->items[index];
    item->call = 0;
    item->phase = CHAN_PHASE_UNKNOWN_WAIT;
    item->wait_s = posting_media_clamp_wait(event->wait_s);
    item->fresh = item->wait_s > 0 ? 1 : 0;
    item->unknown_reason = event->reason <= CHANNELS_UNKNOWN_MAX ? event->reason : CHANNELS_UNKNOWN_RESTART;
    if (event->check_number == 0 || event->check_number > CHANNELS_CHECKS_MAX) return;
    item->checks_done = event->check_number;
    item->checks_done -= 1;
}

void chan_sync_book_on_check_result(chan_sync_book *book, const ev_head *head, const channels_check_result *event,
                                    ev_bytes tail) {
    (void)head;
    (void)tail;
    if (!valid_channel(event->channel)) return;
    uint32_t index = chan_sync_find_by_pub(book, event->pub_id);
    if (index == CHAN_SYNC_QUEUE_CAP) return;
    chan_sync_item *item = &book->items[index];
    if (event->check_number > item->checks_done && event->check_number <= CHANNELS_CHECKS_MAX) {
        item->checks_done = event->check_number;
    }
    if (event->verdict == CHANNELS_CHECK_ABSENT) {
        item->phase = CHAN_PHASE_DUE;
        item->call = 0;
        item->wait_s = 0;
        item->fresh = 0;
        item->checks_done = 0;
        item->unknown_reason = 0;
        item->operation = item->step == CHANNELS_STEP_PUBLISH ? CHANNELS_OP_PUBLISH_STEP : CHANNELS_OP_SEND;
    }
}

void chan_sync_book_on_alert(chan_sync_book *book, const ev_head *head, const channels_alert *event) {
    (void)head;
    if (!valid_channel(event->channel)) return;
    chan_sync_channel *chan = &book->channels[event->channel - 1];
    if (event->stopped != 0) {
        chan->halted = 1;
        chan->halt_reason = event->reason <= CHANNELS_ALERT_MAX ? event->reason : CHANNELS_ALERT_REPEATED_FAILURE;
    }
    if (event->reason == CHANNELS_ALERT_UNKNOWN_GAVE_UP) {
        uint32_t index = chan_sync_find_by_pub(book, event->pub_id);
        if (index < CHAN_SYNC_QUEUE_CAP) memset(&book->items[index], 0, sizeof book->items[index]);
    }
}

void chan_sync_book_on_picture_wanted(chan_sync_book *book, const ev_head *head, const channels_picture_wanted *event) {
    if (event->channel < 1 || event->channel > CHANNELS_CHANNELS_MAX) return;
    chan_sync_picture_on_wanted(&book->pictures[event->channel - 1], head, event);
}

void chan_sync_book_on_picture_said(chan_sync_book *book, const ev_head *head, const channels_picture_said *event) {
    if (event->channel < 1 || event->channel > CHANNELS_CHANNELS_MAX) return;
    chan_sync_picture_on_said(&book->pictures[event->channel - 1], head, event);
}
