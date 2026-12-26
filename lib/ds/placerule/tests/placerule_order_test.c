#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/demand/demand.h"
#include "lib/ds/placerule/tests/placerule_kit.h"
#include "lib/sim/simrng/simrng.h"

enum { JOBS = 1000, SEED = 938, SECOND_MS = 1000, DAY_S = 86400, FEW = 5 };

static placerule_job g_jobs[JOBS];
static uint32_t g_later[JOBS];

static placerule_job job_of(uint32_t number, uint32_t processor_ms, uint32_t wait_ms) {
    return (placerule_job){.number = number, .processor_ms = processor_ms, .wait_ms = wait_ms};
}

static placerule_job guess_of(uint32_t number, uint32_t processor_ms, uint32_t wait_ms) {
    placerule_job job = job_of(number, processor_ms, wait_ms);
    job.guessed = true;
    return job;
}

static void ordered(ctest_t *test, placerule_job first, placerule_job second) {
    CHECK(test, placerule_before(&first, &second));
    CHECK(test, !placerule_before(&second, &first));
}

static void t_less_work_comes_first(ctest_t *test) {
    ordered(test, job_of(2, 999, 0), job_of(1, 1000, 0));
}

static void t_equal_work_goes_by_number(ctest_t *test) {
    ordered(test, job_of(1, 1000, 7), job_of(2, 1000, 7));
    ordered(test, job_of(1, 0, 7), job_of(2, 0, 900));
}

static void t_120_seconds_of_waiting_halve_the_work(ctest_t *test) {
    ordered(test, job_of(1, 2000, 120000), job_of(2, 1000, 0));
    ordered(test, job_of(2, 1000, 0), job_of(1, 2000, 119999));
}

static void t_a_large_job_comes_first_after_waiting(ctest_t *test) {
    uint32_t waited_s = 0;
    placerule_job large = job_of(1, 600 * SECOND_MS, 0);
    for (; waited_s < DAY_S; waited_s++) {
        placerule_job small = job_of(2 + waited_s, 5 * SECOND_MS, 0);
        large.wait_ms = waited_s * SECOND_MS;
        if (placerule_before(&large, &small)) break;
    }
    CHECK_EQ_U64(test, waited_s, 119 * 120);
}

static void t_unknown_work_counts_as_the_largest(ctest_t *test) {
    ordered(test, job_of(2, DEMAND_LARGEST, 0), job_of(1, DEMAND_UNKNOWN, 0));
    ordered(test, job_of(2, DEMAND_UNKNOWN, 1000), job_of(1, DEMAND_UNKNOWN, 0));
}

static void t_the_largest_values_do_not_overflow(ctest_t *test) {
    ordered(test, job_of(2, UINT32_MAX, UINT32_MAX), job_of(1, UINT32_MAX, 0));
    ordered(test, job_of(2, 1, 0), job_of(1, UINT32_MAX, UINT32_MAX));
    ordered(test, job_of(1, UINT32_MAX, PLACERULE_WAIT_MOST_MS), job_of(2, UINT32_MAX, UINT32_MAX));
}

static void t_guessed_jobs_keep_their_order_of_arrival(ctest_t *test) {
    ordered(test, guess_of(1, 9000, 7), guess_of(2, 1000, 7));
    ordered(test, guess_of(2, 9000, 8), guess_of(1, 1000, 7));
    ordered(test, guess_of(1, DEMAND_UNKNOWN, 7), guess_of(2, 0, 7));
}

static void t_a_known_short_job_still_goes_first(ctest_t *test) {
    ordered(test, job_of(2, 5 * SECOND_MS, 0), guess_of(1, 1, 60 * SECOND_MS));
    ordered(test, job_of(2, PLACERULE_GUESS_MS - 1, 0), guess_of(1, 1, 0));
}

static void t_a_guessed_job_goes_before_known_long_work(ctest_t *test) {
    ordered(test, guess_of(2, DEMAND_UNKNOWN, 0), job_of(1, PLACERULE_GUESS_MS + 1, 0));
    ordered(test, guess_of(1, DEMAND_LARGEST, 120000), job_of(2, 60001, 0));
    ordered(test, job_of(2, 59999, 0), guess_of(1, 0, 120000));
}

static uint32_t random_value(simrng_t *random) {
    static const uint32_t edges[FEW] = {0, 1, 1000, UINT32_MAX - 1u, UINT32_MAX};
    if (simrng_below(random, 2) == 0) return edges[simrng_below(random, FEW)];
    return (uint32_t)(simrng_u64(random) >> (32 + simrng_below(random, 32)));
}

static void t_the_order_is_total(ctest_t *test) {
    simrng_t random;
    uint32_t wrong = 0;
    simrng_seed(&random, SEED);
    for (uint32_t index = 0; index < JOBS; index++) {
        g_jobs[index] = job_of(index, random_value(&random), 0);
        g_jobs[index].wait_ms = random_value(&random);
        g_jobs[index].guessed = simrng_below(&random, 2) == 0;
    }
    for (uint32_t left = 0; left < JOBS; left++) {
        uint32_t before = 0;
        for (uint32_t right = 0; right < JOBS; right++) {
            bool forward = placerule_before(&g_jobs[left], &g_jobs[right]);
            before += forward ? 1u : 0u;
            if (left != right && forward == placerule_before(&g_jobs[right], &g_jobs[left])) wrong++;
        }
        g_later[before < JOBS ? before : 0]++;
    }
    for (uint32_t place = 0; place < JOBS; place++) wrong += g_later[place] != 1 ? 1u : 0u;
    CHECK_EQ_U64(test, wrong, 0);
}

CTEST_SUITE("placerule_order",
            {"less_work_comes_first", t_less_work_comes_first},
            {"equal_work_goes_by_number", t_equal_work_goes_by_number},
            {"120_seconds_of_waiting_halve_the_work", t_120_seconds_of_waiting_halve_the_work},
            {"a_large_job_comes_first_after_waiting", t_a_large_job_comes_first_after_waiting},
            {"unknown_work_counts_as_the_largest", t_unknown_work_counts_as_the_largest},
            {"the_largest_values_do_not_overflow", t_the_largest_values_do_not_overflow},
            {"guessed_jobs_keep_their_order_of_arrival", t_guessed_jobs_keep_their_order_of_arrival},
            {"a_known_short_job_still_goes_first", t_a_known_short_job_still_goes_first},
            {"a_guessed_job_goes_before_known_long_work", t_a_guessed_job_goes_before_known_long_work},
            {"the_order_is_total", t_the_order_is_total})
