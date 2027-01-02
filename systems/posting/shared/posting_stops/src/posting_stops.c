#include "systems/posting/shared/posting_stops/posting_stops.h"

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/units.h"

static posting_stops_channel *stops_of(posting_stops *stops, uint8_t channel) {
    if (channel == 0 || channel > POSTING_STOPS_CHANNELS) return NULL;
    return &stops->channels[channel - 1u];
}

static void stops_keep(posting_stops_channel *slot, int64_t until_us) {
    uint32_t place = slot->next % POSTING_STOPS_KEPT;
    slot->past[place] = (posting_stop){.from_us = slot->since_us, .until_us = until_us, .cause = slot->cause};
    slot->next = place + 1u;
}

static void stops_turn(posting_stops_channel *slot, uint8_t cause, int64_t time_us) {
    if (slot->cause == cause) return;
    if (slot->cause != POSTING_STOPS_NONE) stops_keep(slot, time_us);
    slot->since_us = time_us == INT64_MIN ? INT64_MAX : time_us;
    slot->cause = cause;
}

void posting_stops_switch(posting_stops *stops, uint8_t channel, uint8_t enabled, int64_t time_us) {
    posting_stops_channel *slot = stops_of(stops, channel);
    if (slot != NULL) stops_turn(slot, enabled == 1u ? POSTING_STOPS_NONE : POSTING_STOPS_OFF, time_us);
}

void posting_stops_halt(posting_stops *stops, uint8_t channel, int64_t time_us) {
    posting_stops_channel *slot = stops_of(stops, channel);
    if (slot != NULL && slot->cause == POSTING_STOPS_NONE) stops_turn(slot, POSTING_STOPS_HALTED, time_us);
}

void posting_stops_resume(posting_stops *stops, uint8_t channel, int64_t time_us) {
    posting_stops_channel *slot = stops_of(stops, channel);
    if (slot != NULL && slot->cause == POSTING_STOPS_HALTED) stops_turn(slot, POSTING_STOPS_NONE, time_us);
}

static int64_t stops_us(int64_t utc) {
    if (utc > INT64_MAX / CORE_MICROS_PER_SECOND) return INT64_MAX;
    return utc < 0 ? 0 : utc * CORE_MICROS_PER_SECOND;
}

static bool stop_held(const posting_stop *stop, int64_t time_us) {
    return stop->from_us <= time_us && time_us < stop->until_us;
}

void posting_stops_pause(posting_stops *stops, uint8_t channel, int64_t time_us, uint32_t wait_s) {
    const int64_t wait_us = (int64_t)wait_s * CORE_MICROS_PER_SECOND;
    posting_stops_channel *slot = stops_of(stops, channel);
    if (slot == NULL || time_us < 0 || time_us > INT64_MAX - wait_us) return;
    if (time_us + wait_us > slot->paused_until_us) slot->paused_until_us = time_us + wait_us;
}

void posting_stops_serves(posting_stops *stops, uint8_t channel, uint8_t service) {
    posting_stops_channel *slot = stops_of(stops, channel);
    if (slot == NULL) return;
    if (slot->service != service) slot->paused_until_us = 0;
    slot->service = service;
}

uint8_t posting_stops_service_of(const posting_stops *stops, uint8_t channel) {
    return channel == 0 || channel > POSTING_STOPS_CHANNELS ? 0 : stops->channels[channel - 1u].service;
}

uint64_t posting_stops_pause_left_s(const posting_stops *stops, uint8_t channel, int64_t utc) {
    const int64_t time_us = stops_us(utc);
    if (channel == 0 || channel > POSTING_STOPS_CHANNELS || stops->channels[channel - 1u].paused_until_us <= time_us) return 0;
    return ((uint64_t)(stops->channels[channel - 1u].paused_until_us - time_us) + CORE_MICROS_PER_SECOND - 1) / CORE_MICROS_PER_SECOND;
}

uint8_t posting_stops_at(const posting_stops *stops, uint8_t channel, int64_t utc) {
    const posting_stops_channel *slot;
    int64_t time_us = stops_us(utc);
    if (channel == 0 || channel > POSTING_STOPS_CHANNELS) return POSTING_STOPS_NONE;
    slot = &stops->channels[channel - 1u];
    if (slot->cause != POSTING_STOPS_NONE && slot->since_us <= time_us) return slot->cause;
    for (uint32_t index = 0; index < POSTING_STOPS_KEPT; index++) {
        if (stop_held(&slot->past[index], time_us)) return slot->past[index].cause;
    }
    return POSTING_STOPS_NONE;
}
