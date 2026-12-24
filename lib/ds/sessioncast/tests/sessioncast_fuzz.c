#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/sessioncast/tests/sessioncast_kit.h"

enum { RECORD = 8, ROLES = 3, MODELS = 2, SIZES = 5, LINES_STEP = 500, CAPACITIES = 24, SHIFT_MASK = 31, ASKED = 3, MIXED = 3 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static sessioncast_answer g_before[ASKED];

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t wide(uint8_t low, uint8_t shift) {
    uint32_t value = (uint32_t)low << (shift & SHIFT_MASK);
    return shift > SHIFT_MASK * 7 ? DEMAND_UNKNOWN - low : value;
}

static sessioncast_who who_of(uint8_t number) {
    uint32_t size = number % SIZES;
    sessioncast_who who = {.role = (number / SIZES) % ROLES, .model = (number / (SIZES * ROLES)) % MODELS};
    who.lines = size == SIZES - 1 ? DEMAND_UNKNOWN : size * size * LINES_STEP / 2;
    return who;
}

static sessioncast_answer ask(uint8_t number, uint32_t first) {
    return sessioncast_kit_ask(who_of(number), sessioncast_kit_all(first));
}

static void check(const sessioncast_forecast *forecast, uint32_t first) {
    bool learned = forecast->from >= SESSIONCAST_FROM_SIZE && forecast->from <= SESSIONCAST_FROM_ROLE;
    require(learned == (forecast->runs >= SESSIONCAST_ENOUGH) && forecast->runs <= SESSIONCAST_RUNS);
    require(learned || (forecast->runs == 0 && forecast->middle == first));
    require(forecast->middle == DEMAND_UNKNOWN || (forecast->careful != DEMAND_UNKNOWN && forecast->careful >= forecast->middle));
}

static void check_not_lower(const sessioncast_answer *before, const sessioncast_answer *after) {
    for (uint32_t figure = 0; figure < SESSIONCAST_FIGURES; figure++) {
        const sessioncast_forecast *old = &before->of[figure];
        const sessioncast_forecast *now = &after->of[figure];
        require(old->middle == now->middle && old->from == now->from && old->runs == now->runs);
        require(old->careful == DEMAND_UNKNOWN || (now->careful != DEMAND_UNKNOWN && now->careful >= old->careful));
    }
}

static void add(const uint8_t *record) {
    bool stopped = record[1] % 4 == 0;
    uint32_t first = wide(record[2], record[3]);
    sessioncast_figures used;
    bool pushed_out;
    for (uint32_t figure = 0; figure < SESSIONCAST_FIGURES; figure++) used.of[figure] = wide(record[2 + figure], record[7 - figure]);
    for (uint32_t index = 0; index < ASKED; index++) g_before[index] = ask(record[index], first);
    pushed_out = sessioncast_kit_add(who_of(record[0]), used, stopped);
    require(!stopped || !pushed_out);
    for (uint32_t index = 0; index < ASKED; index++) {
        sessioncast_answer after = ask(record[index], first);
        for (uint32_t figure = 0; figure < SESSIONCAST_FIGURES; figure++) check(&after.of[figure], first);
        if (stopped) check_not_lower(&g_before[index], &after);
    }
}

static void fit(const uint8_t *record) {
    demand_session sessions[MIXED];
    sessioncast_mix mix = {.sessions = sessions, .count = 1u + record[0] % MIXED, .most = record[1]};
    memset(sessions, 0xff, sizeof sessions);
    mix.memory_kib = wide(record[2], record[3]);
    for (uint32_t index = 0; index < MIXED; index++) {
        sessions[index].rest.safe_memory_kib = (uint32_t)record[index + 2] << (record[7] & SHIFT_MASK) % 24;
        sessions[index].safe_peak_kib = (uint32_t)record[index + 5] << (record[6] & SHIFT_MASK) % 24;
    }
    require(sessioncast_fit(&mix) == sessioncast_kit_plain_fit(&mix));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    sessioncast_kit_begin(size == 0 ? 1 : data[0] % CAPACITIES);
    for (size_t offset = 1; offset + RECORD <= size; offset += RECORD) {
        add(data + offset);
        fit(data + offset);
    }
    require(sessioncast_kit_outside_untouched());
    return 0;
}
