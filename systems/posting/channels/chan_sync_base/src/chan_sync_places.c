#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/channels/chan_sync_base/chan_sync_base.h"

typedef struct place_use {
    uint32_t first;
    uint32_t total;
    uint32_t most;
    uint32_t share;
    uint32_t held[CHANNELS_CHANNELS_MAX];
} place_use;

static uint8_t place_kind(const chan_sync_item *item) {
    if (item->phase == CHAN_PHASE_FREE || item->operation == CHANNELS_OP_TOKEN_REFRESH) return 0;
    if (item->operation == CHANNELS_OP_EDIT || item->operation == CHANNELS_OP_DELETE) return CHAN_NO_ROOM_FOLLOW;
    return item->operation == CHANNELS_OP_SEND && item->due_utc == 0 ? CHAN_NO_ROOM_FOLLOW : CHAN_NO_ROOM_SEND;
}

static void place_count(const chan_sync_book *book, uint8_t kind, place_use *use) {
    memset(use, 0, sizeof *use);
    use->first = CHAN_SYNC_QUEUE_CAP;
    use->most = kind == CHAN_NO_ROOM_SEND ? CHAN_SYNC_QUEUE_CAP - CHAN_SYNC_FOLLOW_PLACES : CHAN_SYNC_FOLLOW_PLACES;
    use->share = use->most / CHANNELS_CHANNELS_MAX;
    for (uint32_t index = CHAN_SYNC_QUEUE_CAP; index > 0; index--) {
        const chan_sync_item *item = &book->items[index - 1u];
        if (item->phase == CHAN_PHASE_FREE) use->first = index - 1u;
        if (place_kind(item) != kind || item->channel < 1 || item->channel > CHANNELS_CHANNELS_MAX) continue;
        use->total++;
        use->held[item->channel - 1]++;
    }
}

static uint32_t place_owed(const chan_sync_book *book, uint8_t channel, const place_use *use) {
    uint32_t owed = 0;
    for (uint32_t index = 0; index < CHANNELS_CHANNELS_MAX; index++) {
        const chan_sync_channel *chan = &book->channels[index];
        if (index + 1u == channel || chan->has_desc == 0 || chan->mode != CHAN_SYNC_MODE_API) continue;
        if (use->held[index] < use->share) owed += use->share - use->held[index];
    }
    return owed;
}

uint32_t chan_sync_find_place(const chan_sync_book *book, uint8_t channel, uint8_t kind) {
    place_use use;
    place_count(book, kind, &use);
    if (channel < 1 || channel > CHANNELS_CHANNELS_MAX) return use.first;
    if (use.total >= use.most) return CHAN_SYNC_QUEUE_CAP;
    if (kind == CHAN_NO_ROOM_FOLLOW && use.held[channel - 1] >= CHAN_SYNC_FOLLOW_MOST) return CHAN_SYNC_QUEUE_CAP;
    if (use.held[channel - 1] < use.share) return use.first;
    return use.most - use.total > place_owed(book, channel, &use) ? use.first : CHAN_SYNC_QUEUE_CAP;
}

uint8_t chan_sync_room_for(const chan_sync_book *book, uint8_t channel) {
    static const uint8_t kinds[2] = {CHAN_NO_ROOM_FOLLOW, CHAN_NO_ROOM_SEND};
    if (book == NULL || channel < 1 || channel > CHANNELS_CHANNELS_MAX) return 0;
    for (uint32_t index = 0; index < 2u; index++) {
        if ((book->channels[channel - 1].no_room & kinds[index]) == 0) continue;
        if (chan_sync_find_place(book, channel, kinds[index]) < CHAN_SYNC_QUEUE_CAP) return kinds[index];
    }
    return 0;
}
