#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/checkfigures/checkfigures.h"
#include "lib/ds/checkfigures/tests/checkfigures_model.h"
#include "lib/sim/simrng/simrng.h"

enum { TOTALS = 100000, SEED = 1155, CAPACITY = 400, LOOK_EVERY = 1000 };

static bool step(simrng_t *random) {
    uint8_t record[CHECKFIGURES_MODEL_RECORD];
    uint64_t bits = simrng_u64(random);
    for (uint32_t index = 0; index < CHECKFIGURES_MODEL_RECORD; index++) record[index] = bits >> 8u * index & UINT8_MAX;
    return checkfigures_model_step(record);
}

static void t_the_table_is_a_plain_list(ctest_t *test) {
    simrng_t random;
    simrng_seed(&random, SEED);
    checkfigures_model_total = (checkfigures_model_sums){0};
    checkfigures_model_begin(CAPACITY);
    for (uint32_t index = 1; checkfigures_model_total.totals < TOTALS; index++) {
        bool good = step(&random) && (index % LOOK_EVERY != 0 || checkfigures_model_same());
        CHECK(test, good);
        if (!good) return;
    }
    CHECK(test, checkfigures_model_same());
    for (uint32_t answer = 0; answer < CHECKFIGURES_MODEL_ANSWERS; answer++) {
        CHECK(test, checkfigures_model_total.answers[answer] > TOTALS / 200);
    }
}

CTEST_SUITE("checkfigures_random", {"the_table_is_a_plain_list", t_the_table_is_a_plain_list})
