#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <time.h>

#include "ctest/ctest.h"
#include "lib/ds/itemorder/itemorder.h"
#include "lib/ds/itemorder/tests/itemorder_kit.h"
#include "lib/sim/simrng/simrng.h"

enum { SEED = 1174, ROUNDS = 200, ROWS = 64, LEVELS = 6, SMALL = 3, LARGE = 1000, CALLS = 100 };

static const double CALL_SHARE_US = 1e4;

static itemorder_row g_rows[ITEMORDER_KIT_ROWS_MOST];
static uint64_t g_first[ROWS];
static uint64_t g_second[ROWS];
static itemorder_row g_by_number[ROWS + 1];

static double seconds_now(void) {
    struct timespec moment;
    if (timespec_get(&moment, TIME_UTC) != TIME_UTC) return 0;
    return (double)moment.tv_sec + (double)moment.tv_nsec / 1e9;
}

static uint32_t draw(simrng_t *random, uint32_t below) {
    return (uint32_t)simrng_below(random, below);
}

static void fill_rows(simrng_t *random, uint32_t count, uint32_t figures) {
    for (uint32_t index = 0; index < count; index++) {
        g_rows[index] = itemorder_kit_row(index + 1u);
        g_rows[index].person_level = (itemorder_level)draw(random, LEVELS);
        g_rows[index].agent_level = (itemorder_level)draw(random, LEVELS);
        g_rows[index].place = draw(random, figures);
        g_rows[index].frees = draw(random, figures);
        g_rows[index].age_ms = draw(random, figures);
    }
}

static void shuffle(simrng_t *random) {
    for (uint32_t index = ROWS - 1; index > 0; index--) {
        uint32_t other = draw(random, index + 1u);
        itemorder_row kept = g_rows[index];
        g_rows[index] = g_rows[other];
        g_rows[other] = kept;
    }
}

static bool is_ranked(void) {
    bool ranked = true;
    for (uint32_t left = 0; left < ROWS; left++) {
        for (uint32_t right = left + 1u; right < ROWS; right++) {
            const itemorder_row *one = &g_by_number[g_first[left]];
            const itemorder_row *two = &g_by_number[g_first[right]];
            ranked = ranked && itemorder_before(one, two) && !itemorder_before(two, one);
        }
    }
    return ranked;
}

static bool is_same(void) {
    bool same = true;
    for (uint32_t index = 0; index < ROWS; index++) same = same && g_first[index] == g_second[index];
    return same;
}

static void t_the_order_is_the_same_for_every_order_of_the_rows(ctest_t *test) {
    simrng_t random;
    simrng_seed(&random, SEED);
    for (uint32_t round = 0; round < ROUNDS; round++) {
        fill_rows(&random, ROWS, SMALL);
        for (uint32_t index = 0; index < ROWS; index++) g_by_number[g_rows[index].number] = g_rows[index];
        CHECK_EQ_U64(test, itemorder_kit_all(g_rows, ROWS, g_first), ROWS);
        CHECK(test, is_ranked());
        shuffle(&random);
        CHECK_EQ_U64(test, itemorder_kit_all(g_rows, ROWS, g_second), ROWS);
        CHECK(test, is_same());
    }
}

static bool is_best(const itemorder_row *found) {
    bool best = itemorder_ready(found) == ITEMORDER_READY;
    for (uint32_t index = 0; index < ITEMORDER_KIT_ROWS_MOST; index++) {
        bool ready = itemorder_ready(&g_rows[index]) == ITEMORDER_READY;
        if (ready && itemorder_before(&g_rows[index], found)) best = false;
    }
    return best;
}

static void t_four_thousand_rows_are_searched(ctest_t *test) {
    const itemorder_row *found = NULL;
    simrng_t random;
    double start;
    double spent;
    simrng_seed(&random, SEED);
    fill_rows(&random, ITEMORDER_KIT_ROWS_MOST, LARGE);
    for (uint32_t index = 1; index < ITEMORDER_KIT_ROWS_MOST; index += 2) g_rows[index].waits_for_person = true;
    start = seconds_now();
    for (uint32_t call = 0; call < CALLS; call++) found = itemorder_next(g_rows, ITEMORDER_KIT_ROWS_MOST, NULL);
    spent = seconds_now() - start;
    fprintf(stderr, "one search of %u rows: %.1f us\n", (unsigned)ITEMORDER_KIT_ROWS_MOST, spent * CALL_SHARE_US);
    CHECK(test, found != NULL);
    if (found != NULL) CHECK(test, is_best(found));
}

CTEST_SUITE("itemorder_random",
            {"the_order_is_the_same_for_every_order_of_the_rows", t_the_order_is_the_same_for_every_order_of_the_rows},
            {"four_thousand_rows_are_searched", t_four_thousand_rows_are_searched})
