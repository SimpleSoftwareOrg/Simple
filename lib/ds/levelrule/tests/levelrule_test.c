#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/levelrule/levelrule.h"
#include "lib/sim/simrng/simrng.h"

enum { TRIPLES = 100000, SEED = 1221, SIDES = 3, WEIGHTS = 4, FEW = 6, HOUR_MS = 3600000, HOURS = 48, UNKNOWN = 2 };

static const uint32_t g_weights[WEIGHTS] = {1, 0, 1, 2};

static bool larger_number(const void *context, uint32_t left, uint32_t right) {
    (void)context;
    return left > right;
}

static bool nobody(const void *context, uint32_t left, uint32_t right) {
    (void)context;
    (void)left;
    (void)right;
    return false;
}

static bool everybody(const void *context, uint32_t left, uint32_t right) {
    (void)context;
    (void)left;
    (void)right;
    return true;
}

static bool lighter(const void *context, uint32_t left, uint32_t right) {
    const uint32_t *weights = context;
    return weights[left % WEIGHTS] < weights[right % WEIGHTS];
}

static const levelrule_order g_newest = {larger_number, NULL};
static const levelrule_order g_none = {nobody, NULL};
static const levelrule_order g_both = {everybody, NULL};
static const levelrule_order g_lightest = {lighter, g_weights};

static levelrule_job job_of(levelrule_level level, uint32_t wait_ms, uint32_t number) {
    return (levelrule_job){.level = level, .wait_ms = wait_ms, .number = number};
}

static levelrule_job placed(levelrule_level level, uint32_t place, uint32_t number) {
    return (levelrule_job){.level = level, .place = place, .number = number};
}

static void ordered(ctest_t *test, levelrule_job first, levelrule_job second) {
    CHECK(test, levelrule_before(&first, &second, &g_none));
    CHECK(test, !levelrule_before(&second, &first, &g_none));
}

static void t_now_goes_before_everything(ctest_t *test) {
    for (levelrule_level level = LEVELRULE_HIGH; level <= LEVELRULE_LATER; level++) {
        ordered(test, job_of(LEVELRULE_NOW, 0, 2), job_of(level, 0, 1));
        ordered(test, job_of(LEVELRULE_NOW, 0, 2), placed(level, 1, 1));
    }
}

static void t_high_usual_and_later_follow(ctest_t *test) {
    ordered(test, job_of(LEVELRULE_HIGH, 0, 2), placed(LEVELRULE_USUAL, 1, 1));
    ordered(test, job_of(LEVELRULE_USUAL, 0, 2), placed(LEVELRULE_LATER, 1, 1));
}

static void t_a_later_job_becomes_usual_after_4_hours(ctest_t *test) {
    ordered(test, job_of(LEVELRULE_USUAL, 0, 2), job_of(LEVELRULE_LATER, 14399999, 1));
    ordered(test, job_of(LEVELRULE_LATER, 14400000, 1), job_of(LEVELRULE_USUAL, 0, 2));
    ordered(test, job_of(LEVELRULE_USUAL, 0, 1), job_of(LEVELRULE_LATER, 14400000, 2));
    ordered(test, job_of(LEVELRULE_HIGH, 0, 2), job_of(LEVELRULE_LATER, 14400000, 1));
}

static void t_a_later_job_becomes_high_after_8_hours(ctest_t *test) {
    ordered(test, job_of(LEVELRULE_HIGH, 0, 2), job_of(LEVELRULE_LATER, 28799999, 1));
    ordered(test, job_of(LEVELRULE_LATER, 28800000, 1), job_of(LEVELRULE_HIGH, 0, 2));
    ordered(test, job_of(LEVELRULE_HIGH, 0, 1), job_of(LEVELRULE_LATER, 28800000, 2));
}

static void t_a_usual_job_becomes_high_after_4_hours(ctest_t *test) {
    ordered(test, job_of(LEVELRULE_HIGH, 0, 2), job_of(LEVELRULE_USUAL, 14399999, 1));
    ordered(test, job_of(LEVELRULE_USUAL, 14400000, 1), job_of(LEVELRULE_HIGH, 0, 2));
}

static void t_nothing_becomes_now_by_waiting(ctest_t *test) {
    static const uint32_t waits[FEW] = {14400000, 28800000, 43200000, 57600000, 72000000, UINT32_MAX};
    for (levelrule_level level = LEVELRULE_HIGH; level <= LEVELRULE_LATER; level++) {
        for (uint32_t index = 0; index < FEW; index++) {
            ordered(test, job_of(LEVELRULE_NOW, 0, 2), job_of(level, waits[index], 1));
        }
    }
}

static void t_waiting_does_not_order_jobs_that_are_now(ctest_t *test) {
    ordered(test, job_of(LEVELRULE_NOW, 0, 1), job_of(LEVELRULE_NOW, UINT32_MAX, 2));
    ordered(test, job_of(LEVELRULE_NOW, UINT32_MAX, 1), job_of(LEVELRULE_NOW, 0, 2));
    ordered(test, job_of(LEVELRULE_NOW, UINT32_MAX, 2), job_of(LEVELRULE_HIGH, 0, 1));
}

static void t_the_place_given_by_a_person_counts_inside_a_level(ctest_t *test) {
    levelrule_job lifted = {.level = LEVELRULE_LATER, .place = 1, .wait_ms = LEVELRULE_LIFT_MS, .number = 2};
    for (levelrule_level level = LEVELRULE_NOW; level <= LEVELRULE_LATER; level++) {
        ordered(test, placed(level, 1, 2), placed(level, 2, 1));
        ordered(test, placed(level, 1, 2), placed(level, 0, 1));
        ordered(test, placed(level, UINT32_MAX, 2), placed(level, 0, 1));
        ordered(test, placed(level, 3, 1), placed(level, 3, 2));
    }
    ordered(test, lifted, placed(LEVELRULE_USUAL, 2, 1));
}

static void t_the_order_of_the_caller_decides_the_rest(ctest_t *test) {
    levelrule_job first = placed(LEVELRULE_USUAL, 3, 2);
    levelrule_job second = placed(LEVELRULE_USUAL, 3, 1);
    levelrule_job sooner = placed(LEVELRULE_USUAL, 1, 1);
    CHECK(test, levelrule_before(&first, &second, &g_newest));
    CHECK(test, !levelrule_before(&second, &first, &g_newest));
    CHECK(test, levelrule_before(&sooner, &first, &g_newest));
    CHECK(test, levelrule_before(&second, &first, &g_lightest));
    CHECK(test, !levelrule_before(&first, &first, &g_none));
}

static void t_an_order_that_contradicts_itself_says_nothing(ctest_t *test) {
    levelrule_job first = job_of(LEVELRULE_USUAL, 0, 1);
    levelrule_job second = job_of(LEVELRULE_USUAL, 0, 2);
    CHECK(test, levelrule_before(&first, &second, &g_both));
    CHECK(test, !levelrule_before(&second, &first, &g_both));
    CHECK(test, !levelrule_before(&first, &first, &g_both));
}

static void t_an_unknown_level_counts_as_usual(ctest_t *test) {
    static const uint32_t unknown[UNKNOWN] = {0, LEVELRULE_LATER + 1};
    for (uint32_t index = 0; index < UNKNOWN; index++) {
        levelrule_level level = (levelrule_level)unknown[index];
        ordered(test, job_of(LEVELRULE_HIGH, 0, 2), job_of(level, 0, 1));
        ordered(test, job_of(level, 0, 1), job_of(LEVELRULE_USUAL, 0, 2));
        ordered(test, job_of(LEVELRULE_USUAL, 0, 1), job_of(level, 0, 2));
        ordered(test, job_of(level, 0, 2), job_of(LEVELRULE_LATER, 0, 1));
    }
}

static void t_a_later_job_has_its_turn_under_a_steady_load_of_high_ones(ctest_t *test) {
    uint32_t hour = 0;
    for (; hour < HOURS; hour++) {
        levelrule_job old = job_of(LEVELRULE_LATER, hour * HOUR_MS, 0);
        levelrule_job fresh = job_of(LEVELRULE_HIGH, 0, hour + 1);
        if (levelrule_before(&old, &fresh, &g_none)) break;
    }
    CHECK_EQ_U64(test, hour, 8);
}

static levelrule_job random_job(simrng_t *random, uint32_t side) {
    static const uint32_t waits[FEW] = {0, 14399999, 14400000, 28799999, 28800000, UINT32_MAX};
    return (levelrule_job){
        .level = (levelrule_level)simrng_below(random, FEW),
        .place = (uint32_t)simrng_below(random, SIDES),
        .wait_ms = waits[simrng_below(random, FEW)],
        .number = (uint32_t)simrng_below(random, WEIGHTS) * SIDES + side,
    };
}

static void t_the_order_never_goes_in_a_circle(ctest_t *test) {
    simrng_t random;
    uint32_t circles = 0;
    uint32_t undecided = 0;
    simrng_seed(&random, SEED);
    for (uint32_t round = 0; round < TRIPLES; round++) {
        levelrule_job jobs[SIDES];
        uint32_t forward = 0;
        for (uint32_t side = 0; side < SIDES; side++) jobs[side] = random_job(&random, side);
        for (uint32_t side = 0; side < SIDES; side++) {
            const levelrule_job *next = &jobs[(side + 1) % SIDES];
            bool before = levelrule_before(&jobs[side], next, &g_lightest);
            forward += before ? 1u : 0u;
            undecided += before == levelrule_before(next, &jobs[side], &g_lightest) ? 1u : 0u;
        }
        circles += forward % SIDES == 0 ? 1u : 0u;
    }
    CHECK_EQ_U64(test, circles, 0);
    CHECK_EQ_U64(test, undecided, 0);
}

CTEST_SUITE("levelrule",
            {"now_goes_before_everything", t_now_goes_before_everything},
            {"high_usual_and_later_follow", t_high_usual_and_later_follow},
            {"a_later_job_becomes_usual_after_4_hours", t_a_later_job_becomes_usual_after_4_hours},
            {"a_later_job_becomes_high_after_8_hours", t_a_later_job_becomes_high_after_8_hours},
            {"a_usual_job_becomes_high_after_4_hours", t_a_usual_job_becomes_high_after_4_hours},
            {"nothing_becomes_now_by_waiting", t_nothing_becomes_now_by_waiting},
            {"waiting_does_not_order_jobs_that_are_now", t_waiting_does_not_order_jobs_that_are_now},
            {"the_place_given_by_a_person_counts_inside_a_level", t_the_place_given_by_a_person_counts_inside_a_level},
            {"the_order_of_the_caller_decides_the_rest", t_the_order_of_the_caller_decides_the_rest},
            {"an_order_that_contradicts_itself_says_nothing", t_an_order_that_contradicts_itself_says_nothing},
            {"an_unknown_level_counts_as_usual", t_an_unknown_level_counts_as_usual},
            {"a_later_job_has_its_turn_under_a_steady_load_of_high_ones", t_a_later_job_has_its_turn_under_a_steady_load_of_high_ones},
            {"the_order_never_goes_in_a_circle", t_the_order_never_goes_in_a_circle})
