#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/roomrule/tests/roomrule_kit.h"

enum { HEAVY = 1048577, LIGHT = 1048576, JOBS = 3 };

static roomrule_job g_jobs[JOBS];
static roomrule_machine g_machine;

static void machine_with(uint32_t count) {
    g_machine = roomrule_plain_machine();
    g_machine.jobs = g_jobs;
    g_machine.count = count;
    for (uint32_t index = 0; index < JOBS; index++) g_jobs[index] = (roomrule_job){.written_kib = HEAVY, .age_ms = 60000};
}

static void expect(ctest_t *test, uint32_t written_kib, roomrule_reason reason) {
    roomrule_start start = {1, written_kib};
    roomrule_answer answer = roomrule_room(&g_machine);
    CHECK_EQ_U64(test, answer.closed, ROOMRULE_OPEN);
    CHECK_EQ_U64(test, roomrule_lets(&answer, &start), reason);
}

static void figure(uint64_t now_ms, uint32_t disk_wait_milli) {
    g_machine.now_ms = now_ms;
    g_machine.disk_wait_milli = disk_wait_milli;
    g_machine.brake = roomrule_room(&g_machine).brake;
}

static void t_the_third_heavy_writer_waits(ctest_t *test) {
    machine_with(1);
    expect(test, HEAVY, ROOMRULE_OPEN);
    g_machine.count = 2;
    expect(test, HEAVY, ROOMRULE_WRITERS_FULL);
    expect(test, LIGHT, ROOMRULE_OPEN);
    g_jobs[1].written_kib = LIGHT;
    expect(test, HEAVY, ROOMRULE_OPEN);
}

static void t_the_number_of_writers_is_given(ctest_t *test) {
    machine_with(2);
    g_machine.limits.writers = 3;
    expect(test, HEAVY, ROOMRULE_OPEN);
    CHECK_EQ_U64(test, roomrule_room(&g_machine).writers, 1);
    g_machine.limits.writers = 1;
    expect(test, HEAVY, ROOMRULE_WRITERS_FULL);
    CHECK_EQ_U64(test, roomrule_room(&g_machine).writers, 0);
    g_machine.count = 0;
    g_machine.limits.writers = 0;
    expect(test, HEAVY, ROOMRULE_WRITERS_FULL);
}

static void t_an_unknown_amount_is_a_heavy_writer(ctest_t *test) {
    machine_with(2);
    expect(test, DEMAND_UNKNOWN, ROOMRULE_WRITERS_FULL);
    g_jobs[0].written_kib = DEMAND_UNKNOWN;
    expect(test, HEAVY, ROOMRULE_WRITERS_FULL);
}

static void t_pressure_lets_no_new_writer_in_until_it_was_low_for_30_s(ctest_t *test) {
    machine_with(0);
    figure(1000, 200);
    expect(test, HEAVY, ROOMRULE_OPEN);
    figure(2000, 201);
    expect(test, HEAVY, ROOMRULE_DISK_PRESSURE);
    expect(test, LIGHT, ROOMRULE_OPEN);
    figure(50000, 100);
    expect(test, HEAVY, ROOMRULE_DISK_PRESSURE);
    figure(90000, 99);
    expect(test, HEAVY, ROOMRULE_DISK_PRESSURE);
    figure(119999, 0);
    expect(test, HEAVY, ROOMRULE_DISK_PRESSURE);
    figure(120000, 99);
    expect(test, HEAVY, ROOMRULE_OPEN);
    figure(120001, 200);
    expect(test, HEAVY, ROOMRULE_OPEN);
}

static void starts_anew(ctest_t *test, uint32_t between) {
    machine_with(0);
    figure(0, 900);
    figure(1000, 50);
    figure(20000, between);
    figure(21000, 50);
    figure(50999, 50);
    expect(test, HEAVY, ROOMRULE_DISK_PRESSURE);
    figure(51000, 50);
    expect(test, HEAVY, ROOMRULE_OPEN);
}

static void t_the_30_s_start_anew_after_a_break(ctest_t *test) {
    starts_anew(test, 100);
    starts_anew(test, 150);
    starts_anew(test, 201);
    starts_anew(test, DEMAND_UNKNOWN);
}

static void t_an_unknown_figure_does_not_close_for_30_s(ctest_t *test) {
    machine_with(0);
    figure(0, 50);
    figure(1000, DEMAND_UNKNOWN);
    CHECK_EQ_U64(test, roomrule_room(&g_machine).closed, ROOMRULE_UNKNOWN);
    figure(2000, 50);
    expect(test, HEAVY, ROOMRULE_OPEN);
}

static void t_a_clock_that_goes_back_starts_anew(ctest_t *test) {
    machine_with(0);
    figure(500000, 900);
    figure(501000, 50);
    figure(1000, 50);
    expect(test, HEAVY, ROOMRULE_DISK_PRESSURE);
    figure(30999, 50);
    expect(test, HEAVY, ROOMRULE_DISK_PRESSURE);
    figure(31000, 50);
    expect(test, HEAVY, ROOMRULE_OPEN);
}

static void t_a_clock_that_stays_after_the_first_low_figure_counts_on(ctest_t *test) {
    machine_with(0);
    figure(0, 900);
    figure(100000, 50);
    figure(125000, 50);
    figure(105000, 50);
    figure(129999, 50);
    expect(test, HEAVY, ROOMRULE_DISK_PRESSURE);
    figure(130000, 50);
    expect(test, HEAVY, ROOMRULE_OPEN);
}

CTEST_SUITE("roomrule_writers",
            {"the_third_heavy_writer_waits", t_the_third_heavy_writer_waits},
            {"the_number_of_writers_is_given", t_the_number_of_writers_is_given},
            {"an_unknown_amount_is_a_heavy_writer", t_an_unknown_amount_is_a_heavy_writer},
            {"pressure_lets_no_new_writer_in_until_it_was_low_for_30_s", t_pressure_lets_no_new_writer_in_until_it_was_low_for_30_s},
            {"the_30_s_start_anew_after_a_break", t_the_30_s_start_anew_after_a_break},
            {"an_unknown_figure_does_not_close_for_30_s", t_an_unknown_figure_does_not_close_for_30_s},
            {"a_clock_that_goes_back_starts_anew", t_a_clock_that_goes_back_starts_anew},
            {"a_clock_that_stays_after_the_first_low_figure_counts_on",
             t_a_clock_that_stays_after_the_first_low_figure_counts_on})
