#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/placesim/tests/placesim_kit.h"
#include "lib/sim/simrng/simrng.h"

static placesim_result g_result;

static placerule_answer keeps_an_empty_machine_back(const placerule_question *question) {
    placerule_question others = *question;
    while (others.count > 0 && question->machines[others.count - 1u].running == 0) others.count--;
    return placerule_least_loaded(others.count == 0 ? question : &others);
}

static placerule_answer sees_twice_the_memory(const placerule_question *question) {
    static placerule_machine machines[PLACESIM_MACHINES];
    placerule_question doubled = {machines, question->count, question->job};
    memcpy(machines, question->machines, question->count * sizeof machines[0]);
    for (uint32_t index = 0; index < question->count; index++) machines[index].size.memory_kib *= 2u;
    return placerule_least_loaded(&doubled);
}

static placerule_answer sees_no_held_space(const placerule_question *question) {
    static placerule_machine machines[PLACESIM_MACHINES];
    placerule_question blind = {machines, question->count, question->job};
    memcpy(machines, question->machines, question->count * sizeof machines[0]);
    for (uint32_t index = 0; index < question->count; index++) machines[index].held_space_kib = 0;
    return placerule_least_loaded(&blind);
}

static placerule_answer never_places(const placerule_question *question) {
    (void)question;
    return (placerule_answer){PLACERULE_NO_MACHINE, PLACERULE_NOT_OPEN};
}

static void two_machines_and_two_jobs(void) {
    (void)placesim_kit_begin();
    (void)placesim_kit_machine(1000, 1000);
    (void)placesim_kit_machine(1000, 1000);
    (void)placesim_kit_job(0, 1000, 1500);
    (void)placesim_kit_job(300, 1000, 1500);
}

static void t_a_rule_that_keeps_an_empty_machine_back_is_seen(ctest_t *test) {
    two_machines_and_two_jobs();
    CHECK_EQ_U64(test, placesim_kit_run(&g_result), PLACESIM_OK);
    CHECK_EQ_U64(test, g_result.idle_while_fitting_ms, 0);
    two_machines_and_two_jobs();
    placesim_kit_plan()->rule.place = keeps_an_empty_machine_back;
    CHECK_EQ_U64(test, placesim_kit_run(&g_result), PLACESIM_OK);
    CHECK_EQ_U64(test, placesim_kit_heard()->ended_ms[0], 1305);
    CHECK_EQ_U64(test, g_result.idle_while_fitting_ms, 1005);
}

static void t_a_rule_that_sees_twice_the_memory_books_above_the_size(ctest_t *test) {
    (void)placesim_kit_begin();
    (void)placesim_kit_machine(9000, 1000);
    placesim_kit_job(0, 1000, 1000)->truth.memory_kib = 600;
    placesim_kit_job(0, 1000, 1000)->truth.memory_kib = 401;
    CHECK_EQ_U64(test, placesim_kit_run(&g_result), PLACESIM_OK);
    CHECK_EQ_U64(test, g_result.booked_above_size, 0);
    placesim_kit_plan()->rule.place = sees_twice_the_memory;
    CHECK_EQ_U64(test, placesim_kit_run(&g_result), PLACESIM_OK);
    CHECK_EQ_U64(test, g_result.booked_above_size, 1);
    CHECK_EQ_U64(test, g_result.stopped, 0);
}

static void t_a_rule_that_forgets_held_disk_space_books_above_the_size(ctest_t *test) {
    placesim_kit_begin()->rule.place = sees_no_held_space;
    placesim_kit_machine(9000, 1000)->held_s = 5;
    placesim_kit_job(0, 1000, 1000)->truth.space_kib = 201;
    placesim_kit_job(1000, 1000, 1000)->truth.space_kib = 300;
    CHECK_EQ_U64(test, placesim_kit_run(&g_result), PLACESIM_OK);
    CHECK_EQ_U64(test, g_result.booked_above_size, 1);
}

static void t_a_rule_that_never_places_leaves_the_jobs_waiting(ctest_t *test) {
    two_machines_and_two_jobs();
    placesim_kit_plan()->rule.place = never_places;
    CHECK_EQ_U64(test, placesim_kit_run(&g_result), PLACESIM_OK);
    CHECK_EQ_U64(test, g_result.left_waiting, 2);
    CHECK_EQ_U64(test, g_result.idle_while_fitting_ms, 600);
    CHECK_EQ_U64(test, g_result.ended, 0);
}

static void t_a_prognosis_never_hears_of_an_end_before_it_happened(ctest_t *test) {
    (void)placesim_kit_begin();
    (void)placesim_kit_machine(9000, 1000);
    (void)placesim_kit_job(0, 1000, 1000);
    (void)placesim_kit_job(0, 2000, 2000);
    (void)placesim_kit_job(999, 1000, 1000);
    (void)placesim_kit_job(1000, 1000, 1000);
    CHECK_EQ_U64(test, placesim_kit_run(&g_result), PLACESIM_OK);
    CHECK_EQ_U64(test, placesim_kit_heard()->heard_when_asked[1], 0);
    CHECK_EQ_U64(test, placesim_kit_heard()->heard_when_asked[2], 0);
    CHECK_EQ_U64(test, placesim_kit_heard()->heard_when_asked[3], 1);
    CHECK_EQ_U64(test, placesim_kit_heard()->heard, 4);
    CHECK(test, !placesim_kit_heard()->early);
}

static uint32_t below(simrng_t *random, uint32_t limit) {
    return simrng_below(random, limit) & UINT32_MAX;
}

static uint32_t figure(simrng_t *random, uint32_t limit) {
    return below(random, 8) == 0 ? DEMAND_UNKNOWN : below(random, limit);
}

static void random_list(uint64_t seed) {
    simrng_t random;
    uint32_t machines;
    uint32_t jobs;
    uint64_t asked_ms = 0;
    simrng_seed(&random, seed);
    machines = 1u + below(&random, 4);
    jobs = 1u + below(&random, KIT_JOBS);
    placesim_kit_begin()->prognosis.expect = placesim_kit_expect_100;
    for (uint32_t index = 0; index < machines; index++) {
        placesim_machine *machine = placesim_kit_machine(1000u + below(&random, 9000), 100u + below(&random, 901));
        machine->size.memory_kib = 1u + below(&random, KIT_MEMORY);
        machine->held_s = below(&random, 3);
    }
    for (uint32_t index = 0; index < jobs; index++) {
        placesim_job *job;
        uint32_t run_ms = below(&random, 5000);
        asked_ms += below(&random, 900);
        job = placesim_kit_job(asked_ms, run_ms, below(&random, 12000));
        job->truth.memory_kib = figure(&random, KIT_MEMORY);
        job->truth.space_kib = figure(&random, KIT_SPACE + 50);
    }
}

static bool ends_once(uint32_t jobs) {
    uint64_t ends = 0;
    for (uint32_t job = 0; job < jobs; job++) {
        if (placesim_kit_heard()->ends[job] > 1) return false;
        ends += placesim_kit_heard()->ends[job];
    }
    return ends == g_result.ended && g_result.ended + g_result.never_fits == jobs && !placesim_kit_heard()->early;
}

static void t_every_job_ends_once_or_never_fits_in_100_random_lists(ctest_t *test) {
    uint64_t stopped = 0;
    uint64_t never_fits = 0;
    for (uint64_t seed = 1; seed <= 100; seed++) {
        random_list(seed);
        CHECK_EQ_U64(test, placesim_kit_run(&g_result), PLACESIM_OK);
        CHECK(test, ends_once(placesim_kit_plan()->job_count));
        CHECK_EQ_U64(test, g_result.idle_while_fitting_ms + g_result.booked_above_size + g_result.left_waiting, 0);
        CHECK_EQ_U64(test, g_result.ended + g_result.stopped, placesim_kit_heard()->heard);
        stopped += g_result.stopped;
        never_fits += g_result.never_fits;
    }
    CHECK(test, stopped > 100 && never_fits > 100);
}

static void t_the_same_input_gives_the_same_result(ctest_t *test) {
    placesim_result first;
    random_list(7);
    CHECK_EQ_U64(test, placesim_kit_run(&first), PLACESIM_OK);
    random_list(8);
    CHECK_EQ_U64(test, placesim_kit_run(&g_result), PLACESIM_OK);
    random_list(7);
    CHECK_EQ_U64(test, placesim_kit_run(&g_result), PLACESIM_OK);
    CHECK_EQ_MEM(test, &g_result, sizeof g_result, &first, sizeof first);
}

static placesim_rc one_job_on(uint32_t processor_milli, uint32_t speed_milli, uint32_t run_ms) {
    (void)placesim_kit_begin();
    (void)placesim_kit_machine(processor_milli, speed_milli);
    (void)placesim_kit_job(5, run_ms, 1000);
    return placesim_kit_run(&g_result);
}

static void t_a_plan_outside_the_limits_is_refused(ctest_t *test) {
    CHECK_EQ_U64(test, one_job_on(1000, 100, 1000), PLACESIM_OK);
    CHECK_EQ_U64(test, one_job_on(999, 100, 1000), PLACESIM_E_MACHINE);
    CHECK_EQ_U64(test, one_job_on(1000, 99, 1000), PLACESIM_E_MACHINE);
    CHECK_EQ_U64(test, one_job_on(1000, 100001, 1000), PLACESIM_E_MACHINE);
    CHECK_EQ_U64(test, one_job_on(1000, 100, DEMAND_UNKNOWN), PLACESIM_E_JOB);
    (void)placesim_kit_begin();
    (void)placesim_kit_job(5, 1000, 1000);
    CHECK_EQ_U64(test, placesim_kit_run(&g_result), PLACESIM_OK);
    CHECK_EQ_U64(test, g_result.never_fits, 1);
    (void)placesim_kit_job(4, 1000, 1000);
    CHECK_EQ_U64(test, placesim_kit_run(&g_result), PLACESIM_E_JOB);
    (void)placesim_kit_begin();
    (void)placesim_kit_job(PLACESIM_LATEST_MS, 1000, 1000);
    CHECK_EQ_U64(test, placesim_kit_run(&g_result), PLACESIM_OK);
    (void)placesim_kit_job(PLACESIM_LATEST_MS + 1u, 1000, 1000);
    CHECK_EQ_U64(test, placesim_kit_run(&g_result), PLACESIM_E_JOB);
    (void)placesim_kit_begin();
    CHECK_EQ_U64(test, placesim_kit_run(&g_result), PLACESIM_OK);
    for (uint32_t index = 0; index < 64; index++) (void)placesim_kit_job(5, DEMAND_LARGEST, 0);
    CHECK_EQ_U64(test, placesim_kit_run(&g_result), PLACESIM_OK);
    (void)placesim_kit_job(5, 129, 0);
    CHECK_EQ_U64(test, placesim_kit_run(&g_result), PLACESIM_E_JOB);
}

CTEST_SUITE("placesim_rule",
            {"a_rule_that_keeps_an_empty_machine_back_is_seen", t_a_rule_that_keeps_an_empty_machine_back_is_seen},
            {"a_rule_that_sees_twice_the_memory_books_above_the_size", t_a_rule_that_sees_twice_the_memory_books_above_the_size},
            {"a_rule_that_forgets_held_disk_space_books_above_the_size", t_a_rule_that_forgets_held_disk_space_books_above_the_size},
            {"a_rule_that_never_places_leaves_the_jobs_waiting", t_a_rule_that_never_places_leaves_the_jobs_waiting},
            {"a_prognosis_never_hears_of_an_end_before_it_happened", t_a_prognosis_never_hears_of_an_end_before_it_happened},
            {"every_job_ends_once_or_never_fits_in_100_random_lists", t_every_job_ends_once_or_never_fits_in_100_random_lists},
            {"the_same_input_gives_the_same_result", t_the_same_input_gives_the_same_result},
            {"a_plan_outside_the_limits_is_refused", t_a_plan_outside_the_limits_is_refused})
