#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/sessioncast/tests/sessioncast_kit.h"
#include "lib/sim/simrng/simrng.h"

enum { RUNS = 1000, DAYS = 100, ROLES = 3, MODELS = 2, LARGEST_MODULE = 4000, SEED = 1222, DOUBLINGS = 3, PARTS = 1024 };

typedef struct tally {
    uint32_t asked;
    uint32_t below[SESSIONCAST_FIGURES];
} tally;

static simrng_t g_random;

static uint32_t draw(uint32_t below) {
    return (uint32_t)simrng_below(&g_random, below);
}

static uint32_t spread(uint32_t typical) {
    uint64_t value = typical;
    for (uint32_t index = 0; index < DOUBLINGS; index++) value = value * (PARTS / 2 + draw(PARTS)) / PARTS;
    return (uint32_t)value;
}

static sessioncast_figures invented(const sessioncast_who *who) {
    uint32_t work = (who->role + 2) * (who->model + 3) * (who->lines + 400);
    sessioncast_figures used;
    used.of[SESSIONCAST_TIME_MS] = spread(work * 60);
    used.of[SESSIONCAST_PROCESSOR_MS] = spread(work * 25);
    used.of[SESSIONCAST_REST_KIB] = spread(350000 + who->model * 40000);
    used.of[SESSIONCAST_PEAK_KIB] = spread(2000000 + who->lines * 500);
    used.of[SESSIONCAST_SPACE_KIB] = spread(90000 + work);
    used.of[SESSIONCAST_WRITTEN_KIB] = spread(400000 + work * 8);
    return used;
}

static void one_run(tally *result) {
    sessioncast_who who = {.role = draw(ROLES), .model = draw(MODELS), .lines = draw(LARGEST_MODULE)};
    sessioncast_answer answer = sessioncast_kit_ask(who, sessioncast_kit_all(DEMAND_UNKNOWN));
    sessioncast_figures truth = invented(&who);
    (void)sessioncast_kit_add(who, truth, false);
    if (answer.of[SESSIONCAST_TIME_MS].from == SESSIONCAST_FROM_NOTHING) return;
    result->asked++;
    for (uint32_t figure = 0; figure < SESSIONCAST_FIGURES; figure++) {
        result->below[figure] += truth.of[figure] <= answer.of[figure].careful ? 1u : 0u;
    }
}

static void one_day(tally *result) {
    sessioncast_kit_begin(SESSIONCAST_KIT_ROWS);
    for (uint32_t index = 0; index < RUNS; index++) one_run(result);
}

static void counts_are(ctest_t *test, const tally *result, const tally *wanted) {
    CHECK_EQ_U64(test, result->asked, wanted->asked);
    for (uint32_t figure = 0; figure < SESSIONCAST_FIGURES; figure++) {
        CHECK(test, result->below[figure] * 10 >= result->asked * 8);
        CHECK_EQ_U64(test, result->below[figure], wanted->below[figure]);
    }
}

static void t_the_truth_lies_below_the_careful_value_in_eight_of_ten(ctest_t *test) {
    const tally wanted = {991, {823, 834, 824, 958, 819, 805}};
    tally result = {0};
    simrng_seed(&g_random, SEED);
    one_day(&result);
    counts_are(test, &result, &wanted);
}

static void t_a_hundred_other_days_agree(ctest_t *test) {
    const tally wanted = {99100, {82289, 82326, 81649, 95896, 81848, 81856}};
    tally result = {0};
    simrng_seed(&g_random, SEED + 1);
    for (uint32_t day = 0; day < DAYS; day++) one_day(&result);
    counts_are(test, &result, &wanted);
}

CTEST_SUITE("sessioncast_truth",
            {"the_truth_lies_below_the_careful_value_in_eight_of_ten",
             t_the_truth_lies_below_the_careful_value_in_eight_of_ten},
            {"a_hundred_other_days_agree", t_a_hundred_other_days_agree})
