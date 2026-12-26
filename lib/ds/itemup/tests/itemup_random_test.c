#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/itemup/itemup.h"
#include "lib/ds/itemup/tests/itemup_world.h"
#include "lib/sim/simrng/simrng.h"

enum { WORLDS = 3000, BYTES = 480 };

static itemup_world_counts g_counts;
static uint8_t g_data[BYTES];

static void has_seen_all(ctest_t *test) {
    CHECK(test, g_counts.words[ITEMUP_WRONG_DESIGN] > 20 && g_counts.words[ITEMUP_ASKS] > 20);
    for (uint32_t word = ITEMUP_GOES_UP; word <= ITEMUP_SETTLED; word++) CHECK(test, g_counts.words[word] > 20);
    for (uint32_t act = ITEMUP_PAUSES; act <= ITEMUP_IS_GONE; act++) CHECK(test, g_counts.acts[act] > 20);
    CHECK(test, g_counts.most_items > 50);
}

static void t_there_is_always_a_way_on_or_a_question(ctest_t *test) {
    simrng_t random;
    simrng_seed(&random, 16);
    for (uint32_t world = 0; world < WORLDS; world++) {
        const char *fault;
        for (uint32_t index = 0; index < BYTES; index++) g_data[index] = simrng_u64(&random) & UINT8_MAX;
        fault = itemup_world_run(g_data, BYTES, &g_counts);
        CHECK_EQ_STR(test, fault == NULL ? "" : fault, "");
        if (fault != NULL) return;
    }
    has_seen_all(test);
}

CTEST_SUITE("itemup_random", {"there_is_always_a_way_on_or_a_question", t_there_is_always_a_way_on_or_a_question})
