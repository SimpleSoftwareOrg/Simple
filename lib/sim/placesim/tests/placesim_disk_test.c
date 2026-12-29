#include "ctest/ctest.h"
#include "lib/sim/placesim/tests/placesim_moving_kit.h"

enum { DISK = 100000, OPERATIONS = 500, LINK = 1000 };

static placesim_result g_result;

static void ends_are(ctest_t *test, const uint64_t *ended_ms, uint64_t lost_ms) {
    CHECK_EQ_U64(test, placesim_moving_run(&g_result), PLACESIM_OK);
    for (uint32_t job = 0; job < placesim_kit_plan()->job_count; job++) CHECK_EQ_U64(test, placesim_kit_heard()->ended_ms[job], ended_ms[job]);
    CHECK_EQ_U64(test, placesim_moving_loads()->disk_lost_ms, lost_ms);
}

static void both_end(ctest_t *test, uint64_t end_ms, uint64_t lost_ms) {
    const uint64_t ended_ms[] = {end_ms, end_ms};
    ends_are(test, ended_ms, lost_ms);
}

static void two_readers(uint32_t first_kib, uint32_t second_kib) {
    (void)placesim_moving_begin();
    (void)placesim_moving_machine((placesim_pace){.disk_kib_per_s = DISK});
    placesim_moving_reader(0, first_kib);
    placesim_moving_reader(0, second_kib);
}

static void t_two_writers_on_one_disk_take_twice_as_long(ctest_t *test) {
    two_readers(DISK, DISK);
    both_end(test, 2000, 2000);
}

static void t_nobody_is_slower_at_exactly_the_limit(ctest_t *test) {
    two_readers(DISK / 2, DISK / 2);
    both_end(test, 1000, 0);
    two_readers(DISK / 2, DISK / 2 + 1);
    both_end(test, 1001, 0);
}

static void t_three_writers_and_one_that_wants_three_disks(ctest_t *test) {
    static const uint64_t ended_ms[] = {3001, 3001, 3001};
    (void)placesim_moving_begin();
    (void)placesim_moving_machine((placesim_pace){.disk_kib_per_s = DISK});
    for (uint32_t index = 0; index < 3; index++) placesim_moving_reader(0, DISK);
    ends_are(test, ended_ms, 6000);
    (void)placesim_moving_begin();
    (void)placesim_moving_machine((placesim_pace){.disk_kib_per_s = DISK});
    placesim_moving_reader(0, 3 * DISK);
    ends_are(test, ended_ms, 2000);
}

static void t_operations_have_a_limit_of_their_own(ctest_t *test) {
    static const uint64_t ended_ms[] = {2000, 2000};
    (void)placesim_moving_begin();
    (void)placesim_moving_machine((placesim_pace){.disk_operations_per_s = OPERATIONS});
    placesim_moving_job(0, 0, 0)->disk_operations = OPERATIONS;
    placesim_moving_job(0, 0, 0)->disk_operations = OPERATIONS;
    ends_are(test, ended_ms, 2000);
}

static void t_a_job_without_a_known_disk_figure_is_not_slowed(ctest_t *test) {
    static const uint64_t ended_ms[] = {2000, 2000, 1000, 1000};
    (void)placesim_moving_begin();
    (void)placesim_moving_machine((placesim_pace){.disk_kib_per_s = DISK});
    placesim_moving_reader(0, DISK);
    placesim_moving_reader(0, DISK);
    placesim_moving_reader(0, 0);
    placesim_moving_reader(0, DEMAND_UNKNOWN);
    ends_are(test, ended_ms, 2000);
}

static void t_a_job_is_slow_only_while_another_wants_the_disk(ctest_t *test) {
    static const uint64_t ended_ms[] = {1500, 2000};
    (void)placesim_moving_begin();
    (void)placesim_moving_machine((placesim_pace){.disk_kib_per_s = DISK});
    placesim_moving_reader(0, DISK);
    placesim_moving_reader(500, DISK);
    ends_are(test, ended_ms, 1000);
}

static void t_a_slow_machine_asks_its_disk_for_less(ctest_t *test) {
    static const uint64_t ended_ms[] = {2000, 2000};
    (void)placesim_moving_begin();
    placesim_moving_machine((placesim_pace){.disk_kib_per_s = DISK})->speed_milli = 500;
    placesim_moving_reader(0, DISK);
    placesim_moving_reader(0, DISK);
    ends_are(test, ended_ms, 0);
}

static void link_and_disk(ctest_t *test, uint32_t link_kib_per_s, uint32_t disk_kib, uint64_t lost_ms) {
    static const uint64_t ended_ms[] = {2000};
    demand *truth;
    (void)placesim_moving_begin();
    (void)placesim_moving_machine((placesim_pace){.disk_kib_per_s = DISK, .link_kib_per_s = link_kib_per_s});
    truth = placesim_moving_job(0, 0, 0);
    truth->network_kib = LINK;
    truth->disk_kib = disk_kib;
    ends_are(test, ended_ms, lost_ms);
}

static void t_the_slowest_part_counts_and_the_disk_when_both_are(ctest_t *test) {
    link_and_disk(test, LINK / 2, DISK + DISK / 4, 0);
    link_and_disk(test, LINK / 2, DISK * 2, 1000);
    link_and_disk(test, LINK, DISK * 2, 1000);
}

static void t_a_job_that_waits_for_the_disk_leaves_the_cores(ctest_t *test) {
    placesim_job *job;
    (void)placesim_moving_begin();
    placesim_moving_machine((placesim_pace){.disk_kib_per_s = DISK})->size.processor_milli = 2000;
    job = placesim_kit_job(0, 1000, 1000);
    job->truth.disk_kib = 2 * DISK;
    CHECK_EQ_U64(test, placesim_moving_run(&g_result), PLACESIM_OK);
    CHECK_EQ_U64(test, g_result.mean_ms, 2000);
    CHECK_EQ_U64(test, g_result.processor_permille, 250);
}

static void t_written_bytes_belong_to_the_machine(ctest_t *test) {
    (void)placesim_moving_begin();
    placesim_kit_plan()->prognosis.expect = placesim_kit_expect_100;
    (void)placesim_moving_machine((placesim_pace){0});
    (void)placesim_moving_job(0, 0, 7);
    placesim_moving_job(0, 0, 7)->memory_kib = 150;
    CHECK_EQ_U64(test, placesim_moving_run(&g_result), PLACESIM_OK);
    CHECK_EQ_U64(test, g_result.stopped, 1);
    CHECK_EQ_U64(test, placesim_moving_loads()->written_bytes[0], 17920);
    CHECK_EQ_U64(test, placesim_moving_loads()->written_bytes[1], 0);
}

CTEST_SUITE("placesim_disk",
            {"two_writers_on_one_disk_take_twice_as_long", t_two_writers_on_one_disk_take_twice_as_long},
            {"nobody_is_slower_at_exactly_the_limit", t_nobody_is_slower_at_exactly_the_limit},
            {"three_writers_and_one_that_wants_three_disks", t_three_writers_and_one_that_wants_three_disks},
            {"operations_have_a_limit_of_their_own", t_operations_have_a_limit_of_their_own},
            {"a_job_without_a_known_disk_figure_is_not_slowed", t_a_job_without_a_known_disk_figure_is_not_slowed},
            {"a_job_is_slow_only_while_another_wants_the_disk", t_a_job_is_slow_only_while_another_wants_the_disk},
            {"a_slow_machine_asks_its_disk_for_less", t_a_slow_machine_asks_its_disk_for_less},
            {"the_slowest_part_counts_and_the_disk_when_both_are", t_the_slowest_part_counts_and_the_disk_when_both_are},
            {"a_job_that_waits_for_the_disk_leaves_the_cores", t_a_job_that_waits_for_the_disk_leaves_the_cores},
            {"written_bytes_belong_to_the_machine", t_written_bytes_belong_to_the_machine})
