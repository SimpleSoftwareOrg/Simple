#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evtest/src/evtest_kit_internal.h"

enum { IDLE_MISSED = 2999, IDLE_SECONDS = IDLE_MISSED + 1 };
enum { ROUND_BEFORE_WAKE = 1, ROUND_OF_WAKE };

typedef struct idle_tick {
    uint32_t missed;
    uint32_t at_s;
    uint32_t asked_s;
    uint32_t reserved;
} idle_tick;

static const int64_t IDLE_SECOND_US = 1000000;

static uint32_t others(const evtest *bench, uint16_t wake_kind) {
    uint32_t count = evtest_output_count(bench);
    uint32_t found = 0;
    for (uint32_t index = 0; index < count; index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (evtest_output(bench, index, &head, &payload) && head.kind != wake_kind) found++;
    }
    return found;
}

static evtest_rc idle_step(evtest_kit *kit, const evtest_idle_clock *clock, uint32_t rounds) {
    idle_tick tick = {.missed = IDLE_MISSED, .at_s = rounds * IDLE_SECONDS, .asked_s = 0, .reserved = 0};
    evtest_event event = {.kind = clock->tick_kind, .len = sizeof tick, .payload = &tick, .stored = false,
                          .time_us = clock->time_us + (int64_t)rounds * IDLE_SECONDS * IDLE_SECOND_US};
    return evtest_kit_step(kit, &event);
}

evtest_idle evtest_kit_idle(evtest_kit *kit, const evtest_idle_clock *clock) {
    if (kit == NULL || clock == NULL) return EVTEST_IDLE_STEP;
    if (idle_step(kit, clock, ROUND_BEFORE_WAKE) != EVTEST_OK) return EVTEST_IDLE_STEP;
    if (others(&kit->bench, clock->wake_kind) > 0u) return EVTEST_IDLE_EARLY;
    if (idle_step(kit, clock, ROUND_OF_WAKE) != EVTEST_OK) return EVTEST_IDLE_STEP;
    return others(&kit->bench, clock->wake_kind) > 0u ? EVTEST_IDLE_OK : EVTEST_IDLE_ENDLESS;
}
