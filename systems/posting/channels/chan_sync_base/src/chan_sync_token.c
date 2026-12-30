#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/channels/chan_sync_base/chan_sync_base.h"

bool chan_sync_takes_token(uint8_t service) {
    return service == CHANNELS_SERVICE_BUSINESS;
}

uint8_t chan_sync_send_step(uint8_t service) {
    return service == CHANNELS_SERVICE_PHOTO_NET ? CHANNELS_STEP_CONTAINER : CHANNELS_STEP_SINGLE;
}

uint16_t chan_sync_token_use(uint32_t life_s) {
    uint32_t use_s = CHAN_SYNC_TOKEN_USE_MIN_S;
    uint16_t out = 0;
    if (life_s > CHANNELS_WAIT_MAX_S) use_s = CHANNELS_WAIT_MAX_S - CHAN_SYNC_TOKEN_MARGIN_S;
    else if (life_s > CHAN_SYNC_TOKEN_MARGIN_S + CHAN_SYNC_TOKEN_USE_MIN_S) use_s = life_s - CHAN_SYNC_TOKEN_MARGIN_S;
    memcpy(&out, &use_s, sizeof out);
    return out;
}

bool chan_sync_token_held(const chan_sync_channel *chan, int64_t now_utc) {
    if (!chan_sync_takes_token(chan->service)) return true;
    if (chan->token_use_s == 0 || now_utc < chan->last_refresh_utc) return false;
    return now_utc - chan->last_refresh_utc < chan->token_use_s;
}

uint32_t chan_sync_token_wait(const chan_sync_channel *chan, int64_t now_utc) {
    int64_t passed_s;
    uint32_t left_s = 0;
    if (chan_sync_token_held(chan, now_utc) || chan->refresh_time_set == 0) return 0;
    if (now_utc < chan->last_refresh_utc) return 0;
    passed_s = now_utc - chan->last_refresh_utc;
    if (passed_s >= CHAN_SYNC_TOKEN_ASK_GAP_S) return 0;
    passed_s = CHAN_SYNC_TOKEN_ASK_GAP_S - passed_s;
    memcpy(&left_s, &passed_s, sizeof left_s);
    return left_s;
}

bool chan_sync_refresh_flying(const chan_sync_book *book) {
    static const uint8_t no_pub[CHANNELS_ID_BYTES] = {0};
    return chan_sync_find_by_pub(book, no_pub) < CHAN_SYNC_QUEUE_CAP;
}

bool chan_sync_look_asks(const chan_sync_channel *chan) {
    return chan_sync_takes_token(chan->service) && chan->refresh_pending == CHAN_SYNC_REFRESH_FOR_LOOK;
}
