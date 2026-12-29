#include "systems/posting/system/src/posting_key_look.h"

#include <string.h>

#include "systems/posting/shared/posting_halt/posting_halt.h"
#include "systems/posting/shared/posting_keys/posting_keys.h"
#include "systems/posting/shared/posting_missed/posting_missed.h"
#include "systems/posting/shared/posting_route/posting_route.h"

static uint32_t number_for_channel(const posting_key_sources *sources, uint8_t channel) {
    const chan_sync_channel *chan = chan_sync_channel_of(sources->book, channel);
    if (chan == NULL || chan->has_desc == 0u || chan->mode != CHAN_SYNC_MODE_API || chan->service != CHANNELS_SERVICE_BOT) return 0u;
    if (posting_route_account_of(&sources->content->places, channel) == POSTING_ROUTE_ACCOUNT_TEST) return POSTING_KEYS_TELEGRAM_BOT_TEST;
    return POSTING_KEYS_TELEGRAM_BOT_LIVE;
}

static void look_at_channel(const posting_key_sources *sources, uint8_t channel, posting_key_look *look) {
    const chan_sync_waiting_info waiting = chan_sync_waiting(sources->book, channel);
    look->has_channel = 1u;
    const bool is_on = chan_sync_switch_is_on(sources->book, channel);
    if (is_on) look->channel_on = 1u;
    if (posting_halt_next_of(POSTING_HALT_NOT_IN_STORE, is_on) == POSTING_HALT_NEXT_STAYS_OFF) look->stays_off = 1u;
    if (waiting.total > 0u) look->post_waits = 1u;
}

bool posting_key_look_from(const posting_key_sources *sources, uint32_t number, posting_key_look *look) {
    if (look == NULL) return false;
    memset(look, 0, sizeof *look);
    if (posting_keys_rule(number) == NULL) return false;
    look->late_limit_s = posting_missed_limit(sources->book->missed_limit_s);
    look->seen_utc = sources->keys->store.at_utc;
    look->store = chan_keys_store_of(sources->keys);
    look->held = chan_keys_held_of(sources->keys, number);
    for (uint8_t channel = 1u; channel <= CHANNELS_CHANNELS_MAX; channel++) {
        if (number_for_channel(sources, channel) == number) look_at_channel(sources, channel, look);
    }
    if (number == POSTING_KEYS_TELEGRAM_BOT_STAFF && sources->notices != NULL && notices_uses_its_key(sources->notices)) {
        look->has_channel = 1u;
        look->channel_on = 1u;
    }
    return true;
}
