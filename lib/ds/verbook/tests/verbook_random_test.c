#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/verbook/tests/verbook_model.h"
#include "lib/sim/simrng/simrng.h"

enum { ORDERS = 100000, STEPS = 512, SEED = 1576, TEXT_EVERY = 16 };

static bool step(simrng_t *random) {
    uint8_t record[VERBOOK_MODEL_RECORD];
    uint64_t bits = simrng_u64(random);
    for (uint32_t index = 0; index < VERBOOK_MODEL_RECORD; index++) record[index] = bits >> 8u * index & UINT8_MAX;
    return verbook_model_step(record) && verbook_model_can_go_back();
}

static uint32_t good_steps(simrng_t *random) {
    uint32_t good = 0;
    verbook_model_begin();
    while (good < STEPS && step(random)) good++;
    return good;
}

static void t_one_can_always_go_back(ctest_t *test) {
    simrng_t random;
    simrng_seed(&random, SEED);
    verbook_model_total = (verbook_model_sums){0};
    while (verbook_model_total.orders < ORDERS) {
        uint32_t good = good_steps(&random);
        CHECK_EQ_U64(test, good, STEPS);
        if (good < STEPS) return;
    }
    CHECK(test, verbook_model_total.taken > ORDERS / 10);
    CHECK(test, verbook_model_total.started > ORDERS / 20);
    CHECK(test, verbook_model_total.gone_back > ORDERS / 50);
    CHECK(test, verbook_model_total.barred > ORDERS / 200);
    CHECK(test, verbook_model_total.with_two > ORDERS);
}

static void t_the_text_of_every_table_comes_back(ctest_t *test) {
    simrng_t random;
    simrng_seed(&random, SEED + 1);
    verbook_model_begin();
    for (uint32_t index = 0; index < ORDERS / TEXT_EVERY; index++) {
        bool good = step(&random) && verbook_model_text_holds();
        CHECK(test, good);
        if (!good) return;
        if (index % STEPS == 0) verbook_model_begin();
    }
}

CTEST_SUITE("verbook_random",
            {"one_can_always_go_back", t_one_can_always_go_back},
            {"the_text_of_every_table_comes_back", t_the_text_of_every_table_comes_back})
