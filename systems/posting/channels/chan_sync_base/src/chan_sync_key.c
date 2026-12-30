#include <string.h>

#include "systems/posting/channels/chan_sync_base/chan_sync_base.h"

_Static_assert((int)POSTING_KEYS_PLACES == (int)CHANNELS_KEYS_MAX && (int)POSTING_KEYS_THERE == (int)CHANNELS_STORE_KEY_THERE, "held is held");

enum { KEY_MISSES_WITHOUT_WAIT = 2 };

static void hold_channel(chan_sync_channel *chan, chan_sync_key_hold why, uint32_t left_s) {
    chan->key_hold = why == CHAN_KEY_LOCKED ? CHAN_KEY_LOCKED : CHAN_KEY_AWAY;
    memcpy(&chan->key_left_s, &left_s, sizeof chan->key_left_s);
}

static void free_channel(chan_sync_channel *chan) {
    chan->key_hold = CHAN_KEY_FREE;
    chan->key_left_s = 0;
}

static void hold_everything(chan_sync_book *book, chan_sync_key_hold why) {
    for (uint32_t index = 0; index < CHANNELS_CHANNELS_MAX; index++) {
        hold_channel(&book->channels[index], why, CHAN_SYNC_KEY_NET_S);
        book->channels[index].key_misses = 0;
    }
}

static bool ended_with_its_key(const channels_ended *event) {
    if (event->call == 0) return false;
    return event->outcall_outcome == OUTCALL_OUTCOME_OK || event->outcall_outcome == OUTCALL_OUTCOME_NOT_CONFIGURED || event->http_status != 0;
}

static void free_after_misses(chan_sync_channel *chan) {
    uint8_t steps = chan->key_misses;
    uint32_t wait_s;
    if (chan->key_hold == CHAN_KEY_FREE) return;
    if (steps < KEY_MISSES_WITHOUT_WAIT) {
        free_channel(chan);
        return;
    }
    steps -= KEY_MISSES_WITHOUT_WAIT;
    wait_s = posting_media_backoff_s(CHAN_SYNC_KEY_BASE_S, CHAN_SYNC_KEY_NET_S, steps);
    if (wait_s < chan->key_left_s) hold_channel(chan, CHAN_KEY_AWAY, wait_s);
}

bool chan_sync_key_holds(const chan_sync_channel *chan) {
    return chan->key_hold != CHAN_KEY_FREE && chan->key_left_s > 0;
}

bool chan_sync_key_waits(const chan_sync_channel *chan) {
    return chan->key_hold == CHAN_KEY_LOCKED || chan->key_hold == CHAN_KEY_AWAY;
}

bool chan_sync_ended_for_a_key(const channels_ended *event) {
    return event->outcall_outcome == OUTCALL_OUTCOME_KEY_LOCKED || event->outcall_outcome == OUTCALL_OUTCOME_KEY_AWAY;
}

void chan_sync_key_on_ended(chan_sync_book *book, const channels_ended *event) {
    chan_sync_channel *chan = &book->channels[event->channel - 1];
    if (event->outcall_outcome == OUTCALL_OUTCOME_KEY_LOCKED) {
        hold_everything(book, CHAN_KEY_LOCKED);
    } else if (event->outcall_outcome == OUTCALL_OUTCOME_KEY_AWAY) {
        hold_channel(chan, CHAN_KEY_AWAY, CHAN_SYNC_KEY_NET_S);
        if (chan->key_misses < UINT8_MAX) chan->key_misses += 1;
    } else if (ended_with_its_key(event) && !chan_sync_key_holds(chan)) {
        free_channel(chan);
        chan->key_misses = 0;
    }
}

static uint32_t key_bit_of(const chan_sync_channel *chan) {
    return posting_keys_bit(posting_keys_of_channel(chan->service == CHANNELS_SERVICE_BOT, chan->is_test != 0));
}

static void hear_of_the_keys(chan_sync_channel *chan, bool has_come) {
    if (!has_come || chan->halted == 0 || chan->halt_reason != CHANNELS_ALERT_NOT_CONFIGURED) {
        free_after_misses(chan);
        return;
    }
    chan->halted = 0;
    chan->halt_reason = 0;
    chan->key_misses = 0;
    free_channel(chan);
}

void chan_sync_key_on_store(chan_sync_book *book, const channels_store_seen *event) {
    const uint32_t came = posting_keys_hear(&book->keys, event->held, event->version);
    book->store_runs = 1;
    if (event->state == CHANNELS_STORE_REFUSES) posting_keys_refuse(&book->keys);
    if (event->state == CHANNELS_STORE_LOCKED || event->state == CHANNELS_STORE_AWAY) {
        hold_everything(book, event->state == CHANNELS_STORE_LOCKED ? CHAN_KEY_LOCKED : CHAN_KEY_AWAY);
        return;
    }
    for (uint32_t index = 0; index < CHANNELS_CHANNELS_MAX; index++) {
        hear_of_the_keys(&book->channels[index], (came & key_bit_of(&book->channels[index])) != 0);
    }
}

bool chan_sync_stop_ends_with_its_key(const chan_sync_book *book, uint8_t channel) {
    const chan_sync_channel *chan = chan_sync_channel_of(book, channel);
    if (chan == NULL || book->store_runs == 0 || chan->halted == 0 || chan->halt_reason != CHANNELS_ALERT_NOT_CONFIGURED) return false;
    return (book->keys.lacking & key_bit_of(chan)) != 0;
}

void chan_sync_key_tick(chan_sync_channel *chan, uint64_t step_s) {
    uint32_t left_s = posting_media_left_after(chan->key_left_s, 0, step_s);
    memcpy(&chan->key_left_s, &left_s, sizeof chan->key_left_s);
}
