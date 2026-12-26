#include "apps/club/app/tests/club_life_window.h"

#include <stdio.h>

#include "apps/club/app/club_posting.h"
#include "lib/mod/outcall/outcall.h"
#include "systems/posting/channels/chan_sync_base/chan_sync_base.h"

char club_life_window_pub[CLUB_LIFE_POST_CHARS];

static bool window_is_queued(const outcall_calls *calls, uint32_t call, uint16_t operation) {
    for (uint32_t slot = 0; slot < calls->count && slot < OUTCALL_QUEUE_SLOTS; slot++) {
        const outcall_want *want = &calls->slots[slot].want;
        if (calls->slots[slot].phase != OUTCALL_PHASE_QUEUED || want->call != call) continue;
        return operation == CLUB_LIFE_WINDOW_ANY || want->operation == operation;
    }
    return false;
}

static const chan_sync_item *window_item(const chan_sync_book *book, const outcall_calls *calls, uint16_t operation) {
    for (uint32_t index = 0; index < CHAN_SYNC_QUEUE_CAP; index++) {
        const chan_sync_item *item = &book->items[index];
        if (item->phase != CHAN_PHASE_IN_FLIGHT && item->phase != CHAN_PHASE_CHECK_IN_FLIGHT) continue;
        if (window_is_queued(calls, item->call, operation)) return item;
    }
    return NULL;
}

uint32_t club_life_window_call(uint16_t operation) {
    uint32_t bytes = 0;
    const outcall_calls *calls = hostsim_state(&club_sim_host, CLUB_POSTING, "outcall.calls", &bytes);
    const chan_sync_book *book = hostsim_state(&club_sim_host, CLUB_POSTING, "channels.sync", &bytes);
    const chan_sync_item *item = calls == NULL || book == NULL ? NULL : window_item(book, calls, operation);
    if (item == NULL) return 0;
    for (uint32_t place = 0; place < CHANNELS_ID_BYTES; place++) (void)snprintf(club_life_window_pub + 2u * place, 3u, "%02x", (unsigned)item->pub_id[place]);
    return item->call;
}

bool club_life_window_reach(uint16_t operation) {
    const uint64_t until = hostsim_now(&club_sim_host) + CLUB_LIFE_WINDOW_LENGTH_MS;
    while (club_life_window_call(operation) == 0 && hostsim_now(&club_sim_host) < until) {
        if (hostsim_turn(&club_sim_host) != HOSTSIM_RUNNING) return false;
    }
    return club_life_window_call(operation) != 0;
}
