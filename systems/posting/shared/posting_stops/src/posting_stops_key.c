#include "systems/posting/shared/posting_stops/posting_stops.h"

#include <stddef.h>

enum { MISSES_THAT_STAY = 2 };

static posting_stops_channel *slot_of(posting_stops *stops, uint8_t channel) {
    if (channel == 0 || channel > POSTING_STOPS_CHANNELS) return NULL;
    return &stops->channels[channel - 1u];
}

void posting_stops_key_all(posting_stops *stops, posting_stops_key why) {
    for (uint32_t index = 0; index < POSTING_STOPS_CHANNELS; index++) {
        stops->channels[index].key = why == POSTING_STOPS_KEY_LOCKED ? POSTING_STOPS_KEY_LOCKED : POSTING_STOPS_KEY_AWAY;
        stops->channels[index].key_misses = 0;
    }
}

void posting_stops_key_missed(posting_stops *stops, uint8_t channel) {
    posting_stops_channel *slot = slot_of(stops, channel);
    if (slot == NULL) return;
    slot->key = POSTING_STOPS_KEY_AWAY;
    if (slot->key_misses < UINT8_MAX) slot->key_misses += 1;
}

void posting_stops_key_came(posting_stops *stops, uint8_t channel) {
    posting_stops_channel *slot = slot_of(stops, channel);
    if (slot == NULL) return;
    slot->key = POSTING_STOPS_KEY_FREE;
    slot->key_misses = 0;
}

void posting_stops_key_store_open(posting_stops *stops) {
    for (uint32_t index = 0; index < POSTING_STOPS_CHANNELS; index++) {
        if (stops->channels[index].key_misses < MISSES_THAT_STAY) stops->channels[index].key = POSTING_STOPS_KEY_FREE;
    }
}

posting_stops_key posting_stops_key_of(const posting_stops *stops, uint8_t channel) {
    if (channel == 0 || channel > POSTING_STOPS_CHANNELS) return POSTING_STOPS_KEY_FREE;
    if (stops->channels[channel - 1u].key == POSTING_STOPS_KEY_LOCKED) return POSTING_STOPS_KEY_LOCKED;
    return stops->channels[channel - 1u].key == POSTING_STOPS_KEY_AWAY ? POSTING_STOPS_KEY_AWAY : POSTING_STOPS_KEY_FREE;
}
