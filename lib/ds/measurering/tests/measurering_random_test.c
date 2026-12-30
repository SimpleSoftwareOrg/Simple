#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/measurering/tests/measurering_plain.h"
#include "lib/sim/simrng/simrng.h"

enum { SEED = 1206, RINGS = 40, RECORDS = 400, LOOK_EACH = 50, FIXED = 5, TIMES = 11, ASKED_TIMES = 12, EARLIEST = 5, ENOUGH = 40 };

static const uint16_t lengths[FIXED] = {0, 1, 88, 1008, MEASURERING_RECORD_MOST};
static measurering_plain g_plain;

static int64_t random_time(simrng_t *random, uint64_t choices, int64_t earliest) {
    return (int64_t)simrng_below(random, choices) - earliest;
}

static measurering_plain_row random_row(simrng_t *random) {
    measurering_plain_row row = {.time_ms = random_time(random, TIMES, EARLIEST)};
    uint64_t choice = simrng_below(random, FIXED + 1);
    row.kind = simrng_u64(random) & UINT16_MAX;
    row.first = simrng_u64(random) & UINT8_MAX;
    row.count = choice < FIXED ? lengths[choice] : simrng_below(random, MEASURERING_RECORD_MOST + 1) & UINT16_MAX;
    return row;
}

static bool step(simrng_t *random, uint32_t made) {
    measurering_plain_row row = random_row(random);
    if (!measurering_plain_add(&g_plain, &row)) return false;
    if (simrng_below(random, 2) == 0 && !measurering_plain_read(&g_plain)) return false;
    if (made % LOOK_EACH != 0) return true;
    return measurering_plain_same(&g_plain, simrng_below(random, made + 2), random_time(random, ASKED_TIMES, EARLIEST + 1));
}

static void t_it_is_a_plain_list_cut_to_size(ctest_t *test) {
    simrng_t random;
    uint64_t gone = 0;
    simrng_seed(&random, SEED);
    for (uint32_t index = 0; index < RINGS; index++) {
        uint32_t size = MEASURERING_STORAGE_LEAST + (simrng_below(&random, MEASURERING_PLAIN_SPARE + 1) & UINT16_MAX);
        uint32_t made = 0;
        CHECK(test, measurering_plain_begin(&g_plain, size));
        while (made < RECORDS && step(&random, made + 1)) made++;
        CHECK_EQ_U64(test, made, RECORDS);
        gone += g_plain.gone;
    }
    CHECK(test, gone >= ENOUGH);
}

CTEST_SUITE("measurering_random", {"it_is_a_plain_list_cut_to_size", t_it_is_a_plain_list_cut_to_size})
