#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/parse.h"
#include "lib/drv/alivebeat/alivebeat.h"

enum { HALF_IN_MS = 2000, PLACE_LEAST = 2 };

uint64_t alivebeat_every_ms(core_str_t watchdog_us) {
    uint64_t limit_us = 0;
    if (!core_parse_u64(watchdog_us, &limit_us) || limit_us == 0) return 0;
    return limit_us < HALF_IN_MS ? 1 : limit_us / HALF_IN_MS;
}

static bool place_valid(core_str_t place) {
    return place.ptr != NULL && place.len >= PLACE_LEAST && place.len <= ALIVEBEAT_PLACE_MOST && (place.ptr[0] == '/' || place.ptr[0] == '@');
}

static bool say(const alivebeat *beat, const char *words) {
    return beat->port.send(beat->port.context, beat->place, core_str_from_cstr(words));
}

static bool may_beat(const alivebeat *beat, uint64_t now_ms) {
    if (beat->state != ALIVEBEAT_RUNNING || beat->every_ms == 0) return false;
    if (!beat->turn_done || beat->append_failed) return false;
    return now_ms >= beat->sent_ms && now_ms - beat->sent_ms >= beat->every_ms;
}

void alivebeat_init(alivebeat *beat, const alivebeat_settings *settings) {
    bool good = place_valid(settings->place) && settings->port.send != NULL;
    *beat = (alivebeat){.place = settings->place,
                        .port = settings->port,
                        .every_ms = alivebeat_every_ms(settings->watchdog_us),
                        .state = good ? ALIVEBEAT_STARTING : ALIVEBEAT_OFF};
}

void alivebeat_ready(alivebeat *beat) {
    if (beat->state == ALIVEBEAT_STARTING) beat->state = ALIVEBEAT_READY_WAITS;
}

void alivebeat_turn_done(alivebeat *beat) {
    beat->turn_done = true;
}

void alivebeat_appended(alivebeat *beat, bool good) {
    beat->append_failed = !good;
}

void alivebeat_send(alivebeat *beat, uint64_t now_ms) {
    if (beat->state == ALIVEBEAT_READY_WAITS && say(beat, "READY=1")) {
        beat->state = ALIVEBEAT_RUNNING;
        beat->sent_ms = now_ms;
        beat->turn_done = false;
    }
    if (!may_beat(beat, now_ms) || !say(beat, "WATCHDOG=1")) return;
    beat->sent_ms = now_ms;
    beat->turn_done = false;
}

bool alivebeat_stopping(alivebeat *beat) {
    bool sent;
    if (beat->state == ALIVEBEAT_OFF || beat->state == ALIVEBEAT_STOPPED) return false;
    sent = say(beat, "STOPPING=1");
    beat->state = ALIVEBEAT_STOPPED;
    return sent;
}
