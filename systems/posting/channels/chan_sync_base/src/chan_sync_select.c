#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/channels/chan_sync_base/chan_sync_base.h"

const chan_sync_channel *chan_sync_channel_of(const chan_sync_book *book, uint8_t channel) {
    if (book == NULL || channel < 1 || channel > CHANNELS_CHANNELS_MAX) return NULL;
    return &book->channels[channel - 1];
}

bool chan_sync_is_shut(const chan_sync_channel *chan) {
    return chan != NULL && chan->has_desc != 0 && (chan->enabled == 0 || chan->mode != CHAN_SYNC_MODE_API);
}

bool chan_sync_setting_shuts(const chan_sync_channel *before, uint8_t mode, uint8_t enabled, uint8_t service) {
    if (enabled == 0 || mode != CHAN_SYNC_MODE_API) return true;
    return before != NULL && before->service != 0 && service != 0 && service != before->service;
}

bool chan_sync_switch_is_on(const chan_sync_book *book, uint8_t channel) {
    const chan_sync_channel *chan = chan_sync_channel_of(book, channel);
    return chan != NULL && chan->switch_on != 0;
}

const chan_sync_item *chan_sync_in_flight(const chan_sync_book *book, uint8_t channel) {
    if (book == NULL || channel < 1 || channel > CHANNELS_CHANNELS_MAX) return NULL;
    for (uint32_t index = 0; index < CHAN_SYNC_QUEUE_CAP; index++) {
        const chan_sync_item *item = &book->items[index];
        if (item->channel != channel) continue;
        if (item->phase == CHAN_PHASE_IN_FLIGHT || item->phase == CHAN_PHASE_CHECK_IN_FLIGHT) return item;
    }
    return NULL;
}

bool chan_sync_last_success(const chan_sync_book *book, uint8_t channel, int64_t *time_utc) {
    const chan_sync_channel *chan = chan_sync_channel_of(book, channel);
    if (chan == NULL || chan->last_ok_set == 0) return false;
    if (time_utc != NULL) *time_utc = chan->last_ok_utc;
    return true;
}

uint16_t chan_sync_last_success_remote(const chan_sync_book *book, uint8_t channel, const char **out_remote) {
    const chan_sync_channel *chan = chan_sync_channel_of(book, channel);
    if (chan == NULL || chan->last_ok_set == 0 || chan->last_ok_remote_bytes > CHANNELS_REMOTE_ID_MAX) {
        if (out_remote != NULL) *out_remote = NULL;
        return 0;
    }
    if (out_remote != NULL) *out_remote = chan->last_ok_remote_id;
    return chan->last_ok_remote_bytes;
}

bool chan_sync_last_failure(const chan_sync_book *book, uint8_t channel, chan_sync_failure *failure) {
    const chan_sync_channel *chan = chan_sync_channel_of(book, channel);
    if (chan == NULL || chan->last_fail_set == 0) return false;
    if (failure != NULL) {
        failure->time_utc = chan->last_fail_utc;
        failure->streak = chan->fail_streak;
        failure->http_status = chan->last_fail_status <= CHANNELS_HTTP_STATUS_MAX ? chan->last_fail_status : 0;
        failure->result = chan->last_fail_result;
        failure->outcall_outcome = chan->last_fail_outcome;
    }
    return true;
}

static void count_open_item(const chan_sync_channel *chan, const chan_sync_item *item, chan_sync_waiting_info *info) {
    if (chan->wait_s == 0 && item->wait_s == 0) info->ready++;
    else if (chan->wait_is_quota != 0) info->quota++;
    else info->rate_limited++;
}

static void count_due_item(const chan_sync_channel *chan, const chan_sync_item *item,
                           bool flying, chan_sync_waiting_info *info) {
    if (chan->has_desc == 0 || chan->mode != CHAN_SYNC_MODE_API || chan->enabled == 0) {
        info->disabled++;
    } else if (chan->halted != 0) {
        info->halted++;
    } else if (chan->switch_on == 0) {
        info->switch_off++;
    } else if (chan->key_hold != CHAN_KEY_FREE) {
        info->key++;
    } else if (flying) {
        info->busy++;
    } else {
        count_open_item(chan, item, info);
    }
}

static bool waits_for_the_key(const chan_sync_channel *chan, const chan_sync_waiting_info *info) {
    return chan->key_hold != CHAN_KEY_FREE && (info->checking > 0 || chan->switch_on != 0);
}

static chan_sync_wait_reason key_reason(const chan_sync_channel *chan) {
    return chan->key_hold == CHAN_KEY_LOCKED ? CHAN_WAIT_KEY_LOCKED : CHAN_WAIT_KEY_AWAY;
}

static chan_sync_wait_reason due_wait_reason(const chan_sync_waiting_info *info) {
    if (info->busy > 0) return CHAN_WAIT_BUSY;
    if (info->quota > 0) return CHAN_WAIT_QUOTA;
    if (info->rate_limited > 0) return CHAN_WAIT_RATE_LIMITED;
    return CHAN_WAIT_READY;
}

static chan_sync_wait_reason primary_reason(const chan_sync_channel *chan, const chan_sync_waiting_info *info) {
    if (info->total == 0) return CHAN_WAIT_NONE;
    if (chan->has_desc == 0) return CHAN_WAIT_NO_DESC;
    if (chan->enabled == 0 || chan->mode != CHAN_SYNC_MODE_API) return CHAN_WAIT_DISABLED;
    if (chan->halted != 0) return CHAN_WAIT_HALTED;
    if (waits_for_the_key(chan, info)) return key_reason(chan);
    if (info->checking > 0) return CHAN_WAIT_CHECKING;
    if (chan->switch_on == 0) return CHAN_WAIT_SWITCH_OFF;
    return due_wait_reason(info);
}

static void count_item_for_channel(const chan_sync_channel *chan, const chan_sync_item *item,
                                   bool flying, chan_sync_waiting_info *info) {
    if (item->phase == CHAN_PHASE_UNKNOWN_WAIT) {
        info->total++;
        info->checking++;
    } else if (item->phase == CHAN_PHASE_DUE) {
        info->total++;
        count_due_item(chan, item, flying, info);
    }
}

chan_sync_waiting_info chan_sync_waiting(const chan_sync_book *book, uint8_t channel) {
    chan_sync_waiting_info info;
    const chan_sync_channel *chan = chan_sync_channel_of(book, channel);
    bool flying;
    memset(&info, 0, sizeof info);
    if (chan == NULL) return info;
    flying = chan_sync_chan_flying(book, channel);
    for (uint32_t index = 0; index < CHAN_SYNC_QUEUE_CAP; index++) {
        const chan_sync_item *item = &book->items[index];
        if (item->channel == channel) count_item_for_channel(chan, item, flying, &info);
    }
    info.reason = primary_reason(chan, &info);
    return info;
}

bool chan_sync_chan_usable(const chan_sync_channel *chan) {
    if (chan == NULL || chan->has_desc == 0) return false;
    if (chan->mode != CHAN_SYNC_MODE_API) return false;
    if (chan->service < 1 || chan->service > CHANNELS_SERVICES_MAX) return false;
    return chan->enabled != 0 && chan->halted == 0;
}

bool chan_sync_is_by_hand(const chan_sync_channel *chan) {
    return chan != NULL && (chan->mode == CHAN_SYNC_MODE_MANUAL || chan->mode == CHAN_SYNC_MODE_DESK);
}

bool chan_sync_is_for_a_hand(const chan_sync_book *book, const chan_sync_item *item) {
    return item->is_for_a_hand != 0 || chan_sync_is_by_hand(&book->channels[item->channel - 1]);
}

bool chan_sync_refresh_due(const chan_sync_channel *chan) {
    if (chan == NULL || chan->has_desc == 0 || chan->mode != CHAN_SYNC_MODE_API) return false;
    if (chan->service < 1 || chan->service > CHANNELS_SERVICES_MAX) return false;
    return chan->halted != 0 && chan->refresh_pending == CHAN_SYNC_REFRESH_AFTER_STOP && chan->refresh_used == 0;
}
