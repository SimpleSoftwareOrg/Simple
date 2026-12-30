#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/moverule/tests/moverule_kit.h"

enum { GIGA = 1000000000, PLAIN = 1000, TOO_MANY = 25 };

static const uint64_t UNKNOWN = MOVERULE_UNKNOWN;
static const moverule_answer NOWHERE = {UINT64_MAX, UINT32_MAX};
static moverule_machine g_machines[TOO_MANY];

static void gives(ctest_t *test, moverule_job job, uint32_t count, moverule_answer wanted) {
    moverule_question question = {.machines = count != 0 ? g_machines : NULL, .count = count, .job = job};
    moverule_answer answer = moverule_place(&question);
    CHECK_EQ_U64(test, answer.machine, wanted.machine);
    CHECK_EQ_U64(test, answer.end_ms, wanted.end_ms);
}

static void runs(ctest_t *test, uint32_t work_ms, uint32_t speed_milli, uint64_t end_ms) {
    g_machines[0] = moverule_kit_machine(0, GIGA, 0, speed_milli);
    gives(test, (moverule_job){0, work_ms}, 1, (moverule_answer){end_ms, 0});
}

static void moves(ctest_t *test, uint64_t bytes, uint64_t link_bytes_per_s, uint64_t end_ms) {
    g_machines[0] = moverule_kit_machine(bytes, link_bytes_per_s, 0, PLAIN);
    gives(test, (moverule_job){bytes, 0}, 1, (moverule_answer){end_ms, 0});
}

static void t_equal_ends_go_to_the_lower_number(ctest_t *test) {
    for (uint32_t index = 0; index < 3; index++) g_machines[index] = moverule_kit_machine(0, GIGA, 5, PLAIN);
    gives(test, (moverule_job){0, 1000}, 3, (moverule_answer){1005, 0});
    g_machines[0].wait_ms = 6;
    gives(test, (moverule_job){0, 1000}, 3, (moverule_answer){1005, 1});
}

static void t_each_time_is_rounded_up(ctest_t *test) {
    runs(test, 1000, 3000, 334);
    runs(test, 1000, 500, 2000);
    runs(test, 1000, 0, 1000);
    moves(test, 1, GIGA, 1);
    moves(test, 1500, 1000, 1500);
    moves(test, 1501, 1000, 1501);
}

static void t_without_an_open_machine_there_is_none(ctest_t *test) {
    g_machines[0] = moverule_kit_machine(0, GIGA, 0, PLAIN);
    g_machines[1] = g_machines[0];
    g_machines[0].open = false;
    g_machines[1].fits = false;
    gives(test, (moverule_job){0, 1}, 2, NOWHERE);
    gives(test, (moverule_job){0, 1}, 0, NOWHERE);
}

static void t_twenty_four_machines_and_not_one_more(ctest_t *test) {
    for (uint32_t index = 0; index < TOO_MANY; index++) g_machines[index] = moverule_kit_machine(0, GIGA, 24 - index, PLAIN);
    gives(test, (moverule_job){0, 1}, 24, (moverule_answer){2, 23});
    gives(test, (moverule_job){0, 1}, 25, NOWHERE);
}

static void t_largest_values_do_not_wrap_around(ctest_t *test) {
    uint64_t many = 18446744073709552;
    g_machines[0] = moverule_kit_machine(0, GIGA, UNKNOWN, PLAIN);
    g_machines[1] = moverule_kit_machine(0, GIGA, 1000000000000, PLAIN);
    gives(test, (moverule_job){0, 1000}, 2, (moverule_answer){1000000001000, 1});
    gives(test, (moverule_job){0, 1000}, 1, (moverule_answer){UINT64_MAX, 0});
    runs(test, UINT32_MAX, 1, 4294967295000);
    runs(test, UINT32_MAX, UINT32_MAX, 1000);
    g_machines[0] = moverule_kit_machine(many, 1, 0, PLAIN);
    g_machines[1] = moverule_kit_machine(many, 2, 0, PLAIN);
    gives(test, (moverule_job){many, 0}, 2, (moverule_answer){9223372036854776000u, 1});
    moves(test, 500000000000000, UNKNOWN - 1, 500);
    moves(test, 999000000000000, 1000000000000000, 999);
    g_machines[0] = moverule_kit_machine(UNKNOWN - 1, 1, UNKNOWN - 1, PLAIN);
    gives(test, (moverule_job){UNKNOWN - 1, UINT32_MAX}, 1, (moverule_answer){UINT64_MAX, 0});
}

static void t_a_home_that_never_starts_is_left(ctest_t *test) {
    g_machines[0] = moverule_kit_machine(0, GIGA, UNKNOWN, PLAIN);
    g_machines[1] = moverule_kit_machine(GIGA, GIGA, 0, PLAIN);
    gives(test, (moverule_job){GIGA, 1000}, 2, (moverule_answer){2000, 1});
}

static void t_of_two_that_never_end_home_stays(ctest_t *test) {
    g_machines[0] = moverule_kit_machine(GIGA, 0, 0, PLAIN);
    g_machines[1] = moverule_kit_machine(0, GIGA, UNKNOWN, PLAIN);
    gives(test, (moverule_job){GIGA, 1000}, 2, (moverule_answer){UINT64_MAX, 1});
}

CTEST_SUITE("moverule_time",
            {"equal_ends_go_to_the_lower_number", t_equal_ends_go_to_the_lower_number},
            {"each_time_is_rounded_up", t_each_time_is_rounded_up},
            {"without_an_open_machine_there_is_none", t_without_an_open_machine_there_is_none},
            {"twenty_four_machines_and_not_one_more", t_twenty_four_machines_and_not_one_more},
            {"largest_values_do_not_wrap_around", t_largest_values_do_not_wrap_around},
            {"a_home_that_never_starts_is_left", t_a_home_that_never_starts_is_left},
            {"of_two_that_never_end_home_stays", t_of_two_that_never_end_home_stays})
