#include "ctest/ctest.h"
#include "lib/sim/placesim/tests/placesim_kit.h"

static placesim_result g_result;

static void t_a_claim_too_low_stops_the_job_also_on_an_empty_machine(ctest_t *test) {
    placesim_kit_begin()->prognosis.expect = placesim_kit_expect_100;
    (void)placesim_kit_machine(2000, 1000);
    placesim_kit_job(0, 1000, 1000)->truth.memory_kib = 150;
    CHECK_EQ_U64(test, placesim_kit_run(&g_result), PLACESIM_OK);
    CHECK_EQ_U64(test, g_result.stopped, 1);
    CHECK_EQ_U64(test, g_result.ended, 1);
    CHECK_EQ_U64(test, g_result.mean_ms, 1500);
    CHECK_EQ_U64(test, placesim_kit_heard()->last_question.now_ms, 500);
    CHECK_EQ_U64(test, placesim_kit_heard()->last_question.allowed_memory_kib, 100);
    CHECK_EQ_U64(test, placesim_kit_heard()->last_question.allowed_space_kib, DEMAND_UNKNOWN);
}

static void t_a_claim_of_too_little_disk_space_stops_the_job(ctest_t *test) {
    placesim_kit_begin()->prognosis.expect = placesim_kit_expect_100;
    (void)placesim_kit_machine(2000, 1000);
    placesim_kit_job(0, 1000, 1000)->truth.space_kib = 201;
    CHECK_EQ_U64(test, placesim_kit_run(&g_result), PLACESIM_OK);
    CHECK_EQ_U64(test, g_result.stopped, 2);
    CHECK_EQ_U64(test, g_result.ended, 1);
    CHECK_EQ_U64(test, g_result.mean_ms, 2000);
    CHECK_EQ_U64(test, placesim_kit_heard()->last_question.allowed_space_kib, 200);
    CHECK_EQ_U64(test, placesim_kit_heard()->last_question.allowed_memory_kib, DEMAND_UNKNOWN);
}

static void t_a_claim_that_is_just_enough_stops_nothing(ctest_t *test) {
    placesim_job *job;
    placesim_kit_begin()->prognosis.expect = placesim_kit_expect_100;
    (void)placesim_kit_machine(2000, 1000);
    job = placesim_kit_job(0, 1000, 1000);
    job->truth.memory_kib = 100;
    job->truth.space_kib = 100;
    CHECK_EQ_U64(test, placesim_kit_run(&g_result), PLACESIM_OK);
    CHECK_EQ_U64(test, g_result.stopped, 0);
}

static void t_a_stop_leaves_other_jobs_and_the_longest_wait_alone(ctest_t *test) {
    placesim_kit_begin()->prognosis.expect = placesim_kit_expect_100;
    (void)placesim_kit_machine(9000, 1000);
    placesim_kit_job(0, 1000, 1000)->truth.memory_kib = 900;
    (void)placesim_kit_job(0, 5000, 5000);
    CHECK_EQ_U64(test, placesim_kit_run(&g_result), PLACESIM_OK);
    CHECK_EQ_U64(test, placesim_kit_heard()->stops[0], 4);
    CHECK_EQ_U64(test, placesim_kit_heard()->stops[1], 0);
    CHECK_EQ_U64(test, placesim_kit_heard()->ended_ms[1], 5000);
    CHECK_EQ_U64(test, placesim_kit_heard()->ended_ms[0], 6000);
    CHECK_EQ_U64(test, g_result.longest_wait_ms, 0);
}

static void t_a_job_stopped_with_the_largest_machine_never_fits(ctest_t *test) {
    placesim_kit_begin()->prognosis.expect = placesim_kit_expect_100;
    (void)placesim_kit_machine(2000, 1000);
    placesim_kit_machine(2000, 1000)->size.memory_kib = 400;
    placesim_kit_job(0, 1000, 1000)->truth.memory_kib = KIT_MEMORY + 1;
    placesim_kit_job(0, 1000, 1000)->truth.space_kib = KIT_SPACE + 1;
    CHECK_EQ_U64(test, placesim_kit_run(&g_result), PLACESIM_OK);
    CHECK_EQ_U64(test, g_result.never_fits, 2);
    CHECK_EQ_U64(test, g_result.ended, 0);
    CHECK_EQ_U64(test, placesim_kit_heard()->stops[0], 5);
    CHECK_EQ_U64(test, placesim_kit_heard()->stops[1], 4);
}

static void t_a_job_that_fits_no_machine_is_never_placed(ctest_t *test) {
    placesim_job *job;
    (void)placesim_kit_begin();
    placesim_kit_machine(2000, 1000)->size.space_kib = 50;
    placesim_kit_machine(2000, 1000)->size.memory_kib = 50;
    job = placesim_kit_job(0, 1000, 1000);
    job->truth.memory_kib = 60;
    job->truth.space_kib = 60;
    (void)placesim_kit_job(0, 1000, 1000);
    CHECK_EQ_U64(test, placesim_kit_run(&g_result), PLACESIM_OK);
    CHECK_EQ_U64(test, g_result.never_fits, 1);
    CHECK_EQ_U64(test, g_result.ended, 1);
    CHECK_EQ_U64(test, g_result.stopped, 0);
}

static void t_an_unknown_figure_uses_what_it_claimed(ctest_t *test) {
    placesim_job *job;
    placesim_kit_begin()->prognosis.expect = placesim_kit_expect_100;
    placesim_kit_machine(9000, 1000)->held_s = 10;
    job = placesim_kit_job(0, 1000, 1000);
    job->truth.memory_kib = DEMAND_UNKNOWN;
    job->truth.space_kib = DEMAND_UNKNOWN;
    for (uint32_t index = 0; index < 5; index++) placesim_kit_job(1000, 1000, 1000)->truth.space_kib = 1;
    CHECK_EQ_U64(test, placesim_kit_run(&g_result), PLACESIM_OK);
    CHECK_EQ_U64(test, g_result.stopped, 0);
    CHECK_EQ_U64(test, placesim_kit_heard()->ended_ms[4], 2000);
    CHECK_EQ_U64(test, placesim_kit_heard()->ended_ms[5], 3000);
}

static void job_of(uint32_t disk_operations, uint32_t network_kib) {
    placesim_job *job = placesim_kit_job(0, 1000, 0);
    job->truth.disk_operations = disk_operations;
    job->truth.network_kib = network_kib;
}

static void ends_are(ctest_t *test, const uint64_t *ended_ms) {
    CHECK_EQ_U64(test, placesim_kit_run(&g_result), PLACESIM_OK);
    for (uint32_t job = 0; job < placesim_kit_plan()->job_count; job++) CHECK_EQ_U64(test, placesim_kit_heard()->ended_ms[job], ended_ms[job]);
}

static void two_jobs_end(ctest_t *test, uint32_t disk_operations, uint32_t network_kib, uint64_t second_ms) {
    const uint64_t ended_ms[] = {1000, second_ms};
    (void)placesim_kit_begin();
    (void)placesim_kit_machine(9000, 1000);
    job_of(disk_operations, network_kib);
    job_of(disk_operations, network_kib);
    ends_are(test, ended_ms);
}

static void t_two_jobs_share_the_disk_and_the_network_only_up_to_the_limit(ctest_t *test) {
    two_jobs_end(test, 50, 0, 1000);
    two_jobs_end(test, 51, 0, 2000);
    two_jobs_end(test, 0, 50, 1000);
    two_jobs_end(test, 0, 51, 2000);
}

static void t_a_claim_above_the_whole_disk_or_network_takes_it_all(ctest_t *test) {
    static const uint64_t ended_ms[] = {1000, 2000, 1000};
    (void)placesim_kit_begin();
    (void)placesim_kit_machine(9000, 1000);
    job_of(300, 0);
    job_of(1, 0);
    job_of(0, 0);
    ends_are(test, ended_ms);
    (void)placesim_kit_begin();
    (void)placesim_kit_machine(9000, 1000);
    job_of(0, 300);
    job_of(0, 1);
    job_of(0, 0);
    ends_are(test, ended_ms);
}

static void t_a_claim_above_all_cores_takes_them_all(ctest_t *test) {
    static const uint64_t ended_ms[] = {3847, 4847, 3848};
    (void)placesim_kit_begin();
    (void)placesim_kit_machine(2000, 1000);
    (void)placesim_kit_job(0, 1000, 10000);
    (void)placesim_kit_job(1, 1000, 1000);
    (void)placesim_kit_job(1, 1000, 0);
    ends_are(test, ended_ms);
}

static void two_jobs_for_one_disk(uint32_t held_s, uint32_t used_kib) {
    (void)placesim_kit_begin();
    placesim_kit_machine(9000, 1000)->held_s = held_s;
    placesim_kit_job(0, 1000, 1000)->truth.space_kib = used_kib;
    placesim_kit_job(1000, 1000, 1000)->truth.space_kib = 300;
}

static void t_disk_space_stays_held_after_the_end(ctest_t *test) {
    two_jobs_for_one_disk(10, 201);
    CHECK_EQ_U64(test, placesim_kit_run(&g_result), PLACESIM_OK);
    CHECK_EQ_U64(test, placesim_kit_heard()->ended_ms[1], 12000);
    CHECK_EQ_U64(test, g_result.idle_while_fitting_ms, 0);
    two_jobs_for_one_disk(10, 200);
    CHECK_EQ_U64(test, placesim_kit_run(&g_result), PLACESIM_OK);
    CHECK_EQ_U64(test, placesim_kit_heard()->ended_ms[1], 2000);
    two_jobs_for_one_disk(0, 201);
    CHECK_EQ_U64(test, placesim_kit_run(&g_result), PLACESIM_OK);
    CHECK_EQ_U64(test, placesim_kit_heard()->ended_ms[1], 2000);
}

static void t_only_the_space_used_is_held_and_nothing_after_a_stop(ctest_t *test) {
    placesim_machine *machine;
    placesim_job *job;
    placesim_kit_begin()->prognosis.expect = placesim_kit_expect_100;
    machine = placesim_kit_machine(9000, 1000);
    machine->held_s = 10;
    machine->size.space_kib = 501;
    job = placesim_kit_job(0, 1000, 1000);
    job->truth.memory_kib = 150;
    job->truth.space_kib = 1;
    for (uint32_t index = 0; index < 5; index++) placesim_kit_job(1500, 1000, 1000)->truth.space_kib = 100;
    CHECK_EQ_U64(test, placesim_kit_run(&g_result), PLACESIM_OK);
    CHECK_EQ_U64(test, placesim_kit_heard()->ended_ms[0], 1500);
    CHECK_EQ_U64(test, placesim_kit_heard()->ended_ms[5], 2500);
}

CTEST_SUITE("placesim_claim",
            {"a_claim_too_low_stops_the_job_also_on_an_empty_machine", t_a_claim_too_low_stops_the_job_also_on_an_empty_machine},
            {"a_claim_of_too_little_disk_space_stops_the_job", t_a_claim_of_too_little_disk_space_stops_the_job},
            {"a_claim_that_is_just_enough_stops_nothing", t_a_claim_that_is_just_enough_stops_nothing},
            {"a_stop_leaves_other_jobs_and_the_longest_wait_alone", t_a_stop_leaves_other_jobs_and_the_longest_wait_alone},
            {"a_job_stopped_with_the_largest_machine_never_fits", t_a_job_stopped_with_the_largest_machine_never_fits},
            {"a_job_that_fits_no_machine_is_never_placed", t_a_job_that_fits_no_machine_is_never_placed},
            {"an_unknown_figure_uses_what_it_claimed", t_an_unknown_figure_uses_what_it_claimed},
            {"two_jobs_share_the_disk_and_the_network_only_up_to_the_limit", t_two_jobs_share_the_disk_and_the_network_only_up_to_the_limit},
            {"a_claim_above_the_whole_disk_or_network_takes_it_all", t_a_claim_above_the_whole_disk_or_network_takes_it_all},
            {"a_claim_above_all_cores_takes_them_all", t_a_claim_above_all_cores_takes_them_all},
            {"disk_space_stays_held_after_the_end", t_disk_space_stays_held_after_the_end},
            {"only_the_space_used_is_held_and_nothing_after_a_stop", t_only_the_space_used_is_held_and_nothing_after_a_stop})
