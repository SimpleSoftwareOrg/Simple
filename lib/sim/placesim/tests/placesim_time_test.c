#include "ctest/ctest.h"
#include "lib/sim/placesim/tests/placesim_kit.h"

static placesim_result g_result;

static void t_one_job(ctest_t *test) {
    static const placesim_result wanted = {.mean_ms = 1000,
                                           .ninety_ms = 1000,
                                           .ninety_nine_ms = 1000,
                                           .short_ninety_ms = 1000,
                                           .ended = 1,
                                           .processor_permille = 500};
    (void)placesim_kit_begin();
    (void)placesim_kit_machine(2000, 1000);
    (void)placesim_kit_job(700, 1000, 1000);
    CHECK_EQ_U64(test, placesim_kit_run(&g_result), PLACESIM_OK);
    CHECK_EQ_MEM(test, &g_result, sizeof g_result, &wanted, sizeof wanted);
    CHECK_EQ_U64(test, placesim_kit_heard()->ended_ms[0], 1700);
}

static void t_two_jobs_share_the_cores(ctest_t *test) {
    (void)placesim_kit_begin();
    (void)placesim_kit_machine(2000, 1000);
    (void)placesim_kit_job(0, 1000, 1000);
    (void)placesim_kit_job(0, 2000, 2000);
    CHECK_EQ_U64(test, placesim_kit_run(&g_result), PLACESIM_OK);
    CHECK_EQ_U64(test, placesim_kit_heard()->ended_ms[0], 1000);
    CHECK_EQ_U64(test, placesim_kit_heard()->ended_ms[1], 2000);
    CHECK_EQ_U64(test, g_result.mean_ms, 1500);
    CHECK_EQ_U64(test, g_result.processor_permille, 750);
}

static void t_one_thread_too_many(ctest_t *test) {
    (void)placesim_kit_begin();
    (void)placesim_kit_machine(2000, 1000);
    for (uint32_t index = 0; index < 3; index++) (void)placesim_kit_job(0, 1000, 1000);
    CHECK_EQ_U64(test, placesim_kit_run(&g_result), PLACESIM_OK);
    CHECK_EQ_U64(test, g_result.mean_ms, 1305);
    CHECK_EQ_U64(test, g_result.longest_wait_ms, 0);
    CHECK_EQ_U64(test, g_result.processor_permille, 1000);
}

static void t_threads_beyond_twice_the_cores_add_nothing(ctest_t *test) {
    (void)placesim_kit_begin();
    (void)placesim_kit_machine(2000, 1000);
    (void)placesim_kit_job(0, 1000, 10000);
    CHECK_EQ_U64(test, placesim_kit_run(&g_result), PLACESIM_OK);
    CHECK_EQ_U64(test, g_result.mean_ms, 3847);
}

static void t_a_job_slows_down_while_another_shares_its_cores(ctest_t *test) {
    (void)placesim_kit_begin();
    (void)placesim_kit_machine(2000, 1000);
    (void)placesim_kit_job(0, 1000, 1500);
    (void)placesim_kit_job(500, 1000, 1500);
    CHECK_EQ_U64(test, placesim_kit_run(&g_result), PLACESIM_OK);
    CHECK_EQ_U64(test, placesim_kit_heard()->ended_ms[0], 1153);
    CHECK_EQ_U64(test, placesim_kit_heard()->ended_ms[1], 1653);
}

static void t_a_machine_of_half_speed_needs_twice_the_time(ctest_t *test) {
    (void)placesim_kit_begin();
    (void)placesim_kit_machine(2000, 500);
    (void)placesim_kit_job(0, 1000, 1000);
    CHECK_EQ_U64(test, placesim_kit_run(&g_result), PLACESIM_OK);
    CHECK_EQ_U64(test, g_result.mean_ms, 2000);
}

static void t_the_rule_sees_the_speed_of_each_machine(ctest_t *test) {
    (void)placesim_kit_begin();
    (void)placesim_kit_machine(2000, 500);
    (void)placesim_kit_machine(2000, 1000);
    (void)placesim_kit_job(0, 1000, 1000);
    CHECK_EQ_U64(test, placesim_kit_run(&g_result), PLACESIM_OK);
    CHECK_EQ_U64(test, g_result.mean_ms, 1000);
}

static void t_shares_of_a_hundred_jobs(ctest_t *test) {
    (void)placesim_kit_begin();
    placesim_kit_machine(100000, 1000)->size.memory_kib = 100000;
    for (uint32_t index = 100; index > 0; index--) placesim_kit_job(5, index * 1000, index * 1000)->truth.space_kib = 1;
    CHECK_EQ_U64(test, placesim_kit_run(&g_result), PLACESIM_OK);
    CHECK_EQ_U64(test, g_result.mean_ms, 50500);
    CHECK_EQ_U64(test, g_result.ninety_ms, 90000);
    CHECK_EQ_U64(test, g_result.ninety_nine_ms, 99000);
    CHECK_EQ_U64(test, g_result.short_ninety_ms, 54000);
}

static void t_a_job_of_a_minute_is_not_short(ctest_t *test) {
    (void)placesim_kit_begin();
    (void)placesim_kit_machine(2000, 1000);
    (void)placesim_kit_job(0, 60000, 1000);
    CHECK_EQ_U64(test, placesim_kit_run(&g_result), PLACESIM_OK);
    CHECK_EQ_U64(test, g_result.short_ninety_ms, 0);
    (void)placesim_kit_job(0, 59999, 1000);
    CHECK_EQ_U64(test, placesim_kit_run(&g_result), PLACESIM_OK);
    CHECK_EQ_U64(test, g_result.short_ninety_ms, 59999);
}

static void t_the_use_of_a_large_machine_weighs_more(ctest_t *test) {
    (void)placesim_kit_begin();
    (void)placesim_kit_machine(1000, 1000);
    (void)placesim_kit_machine(3000, 1000);
    (void)placesim_kit_job(0, 1000, 1500);
    CHECK_EQ_U64(test, placesim_kit_run(&g_result), PLACESIM_OK);
    CHECK_EQ_U64(test, g_result.processor_permille, 375);
}

static void t_a_job_waits_until_its_claim_fits(ctest_t *test) {
    (void)placesim_kit_begin();
    (void)placesim_kit_machine(9000, 1000);
    placesim_kit_job(0, 1000, 100)->truth.memory_kib = 600;
    placesim_kit_job(0, 2000, 200)->truth.memory_kib = 401;
    placesim_kit_job(0, 3000, 300)->truth.memory_kib = 400;
    CHECK_EQ_U64(test, placesim_kit_run(&g_result), PLACESIM_OK);
    CHECK_EQ_U64(test, placesim_kit_heard()->ended_ms[1], 3000);
    CHECK_EQ_U64(test, placesim_kit_heard()->ended_ms[2], 3000);
    CHECK_EQ_U64(test, g_result.longest_wait_ms, 1000);
    CHECK_EQ_U64(test, placesim_kit_heard()->questions[1], 1);
}

static void t_a_long_wait_brings_a_large_job_forward(ctest_t *test) {
    (void)placesim_kit_begin();
    (void)placesim_kit_machine(1000, 1000);
    placesim_kit_job(0, 600000, 1)->truth.memory_kib = KIT_MEMORY;
    placesim_kit_job(0, 10000, 10000)->truth.memory_kib = KIT_MEMORY;
    placesim_kit_job(599000, 2000, 2000)->truth.memory_kib = KIT_MEMORY;
    CHECK_EQ_U64(test, placesim_kit_run(&g_result), PLACESIM_OK);
    CHECK_EQ_U64(test, placesim_kit_heard()->ended_ms[1], 610000);
    CHECK_EQ_U64(test, placesim_kit_heard()->ended_ms[2], 612000);
}

static void t_a_job_without_any_time_ends(ctest_t *test) {
    (void)placesim_kit_begin();
    (void)placesim_kit_machine(1000, 1000);
    (void)placesim_kit_job(0, 0, 0);
    CHECK_EQ_U64(test, placesim_kit_run(&g_result), PLACESIM_OK);
    CHECK_EQ_U64(test, g_result.ended, 1);
    CHECK_EQ_U64(test, g_result.mean_ms, 1);
}

CTEST_SUITE("placesim_time",
            {"one_job", t_one_job},
            {"two_jobs_share_the_cores", t_two_jobs_share_the_cores},
            {"one_thread_too_many", t_one_thread_too_many},
            {"threads_beyond_twice_the_cores_add_nothing", t_threads_beyond_twice_the_cores_add_nothing},
            {"a_job_slows_down_while_another_shares_its_cores", t_a_job_slows_down_while_another_shares_its_cores},
            {"a_machine_of_half_speed_needs_twice_the_time", t_a_machine_of_half_speed_needs_twice_the_time},
            {"the_rule_sees_the_speed_of_each_machine", t_the_rule_sees_the_speed_of_each_machine},
            {"shares_of_a_hundred_jobs", t_shares_of_a_hundred_jobs},
            {"a_job_of_a_minute_is_not_short", t_a_job_of_a_minute_is_not_short},
            {"the_use_of_a_large_machine_weighs_more", t_the_use_of_a_large_machine_weighs_more},
            {"a_job_waits_until_its_claim_fits", t_a_job_waits_until_its_claim_fits},
            {"a_long_wait_brings_a_large_job_forward", t_a_long_wait_brings_a_large_job_forward},
            {"a_job_without_any_time_ends", t_a_job_without_any_time_ends})
