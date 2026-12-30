#include "lib/base/core/narrow.h"
#include "lib/sim/checksim/src/checksim_internal.h"

enum {
    DEAR_ONE_IN = 40,
    DEAR_LEAST_MS = 2000,
    DEAR_SPREAD_MS = 18000,
    CHEAP_LEAST_MS = 20,
    CHEAP_SPREAD_MS = 480,
    CHANCE_LEAST = 500,
    CHANCE_SPREAD = 2500,
    BLIND_CHANCE = 5000,
    USEFUL_CHANCE = 30000,
    SEEN_BY = 3,
    SEEING_PLACES = 18,
    NOISY_PLACES = 5,
    EARLY_NOISE = 2000,
    TRIAL_NOISE = 100000,
    MEMORY_PLACE = 17,
    BLIND_ONE_IN = 10,
    NEW_CORNERS = 80
};

static const uint32_t planted_wait_ms[CHECKSIM_PLANTED] = {30000, 10000, 5000, 5000, 20000, 25000, 5000};
static const uint32_t planted_noise[CHECKSIM_PLANTED] = {0, 0, 20000, 10000, 0, 0, 0};

uint32_t checksim_index(uint32_t corner, uint32_t place) {
    return place * CHECKSIM_CORNERS + corner;
}

static uint32_t drawn_wait_ms(simrng_t *random) {
    bool dear = simrng_below(random, DEAR_ONE_IN) == 0;
    uint32_t size = core_at_most_u32(simrng_below(random, DEAR_SPREAD_MS), DEAR_SPREAD_MS);
    return dear ? DEAR_LEAST_MS + size : CHEAP_LEAST_MS + size % CHEAP_SPREAD_MS;
}

static void lay_check(checksim *sim, uint32_t corner, uint32_t place, simrng_t *random) {
    checksim_check *check = &sim->checks[checksim_index(corner, place)];
    *check = (checksim_check){.version = 1, .share = CHECKRULE_EVERY_EDIT, .first_day = 1, .state = CHECKRULE_ALWAYS};
    check->wait_ms = drawn_wait_ms(random);
    check->group = place == MEMORY_PLACE ? CHECKRULE_MEMORY : CHECKRULE_NO_GROUP;
    if (place % NOISY_PLACES == 1) check->noise = EARLY_NOISE;
    if (place == CHECKSIM_NEW_PLACE && corner >= NEW_CORNERS) check->state = CHECKRULE_REMOVED;
    if (place == CHECKSIM_NEW_PLACE && corner == NEW_CORNERS) check->noise = TRIAL_NOISE;
    if (place != 0 || corner >= CHECKSIM_PLANTED) return;
    check->wait_ms = planted_wait_ms[corner];
    check->noise = planted_noise[corner];
    if (corner == CHECKSIM_GUARDED) check->group = CHECKRULE_SECURITY;
}

static void lay_kind(checksim *sim, uint32_t corner, uint32_t kind, simrng_t *random) {
    uint32_t first = corner < CHECKSIM_PLANTED ? 1u : 0u;
    checksim_kind *made = &sim->kinds[corner][kind];
    made->chance = CHANCE_LEAST + core_at_most_u32(simrng_below(random, CHANCE_SPREAD), CHANCE_SPREAD);
    for (uint32_t index = 0; index < SEEN_BY; index++) {
        made->sees |= 1u << (first + simrng_below(random, SEEING_PLACES - first));
    }
    if (kind == 0) made->sees |= 1u << CHECKSIM_NEW_PLACE;
}

void checksim_lay(checksim *sim, simrng_t *random) {
    for (uint32_t corner = 0; corner < CHECKSIM_CORNERS; corner++) {
        for (uint32_t place = 0; place < CHECKSIM_PLACES; place++) lay_check(sim, corner, place, random);
        for (uint32_t kind = 0; kind < CHECKSIM_PLANTED_KIND; kind++) lay_kind(sim, corner, kind, random);
        if (corner % BLIND_ONE_IN == BLIND_ONE_IN - 1) sim->kinds[corner][1] = (checksim_kind){.chance = BLIND_CHANCE};
    }
    sim->kinds[CHECKSIM_LATE][CHECKSIM_PLANTED_KIND].sees = 1;
    sim->kinds[CHECKSIM_USEFUL][CHECKSIM_PLANTED_KIND] = (checksim_kind){.sees = 1, .chance = USEFUL_CHANCE};
}
