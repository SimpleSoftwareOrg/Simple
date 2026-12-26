#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/moverule/tests/moverule_kit.h"

enum { GIGA = 1000000000, FAST = 100000000, SLOW = 10000000, PLAIN = 1000 };

static const uint64_t UNKNOWN = MOVERULE_UNKNOWN;
static moverule_machine g_machines[3];

static void gives(ctest_t *test, moverule_job job, uint32_t count, moverule_answer wanted) {
    moverule_question question = {.machines = g_machines, .count = count, .job = job};
    moverule_answer answer = moverule_place(&question);
    CHECK_EQ_U64(test, answer.machine, wanted.machine);
    CHECK_EQ_U64(test, answer.end_ms, wanted.end_ms);
}

static void t_the_machine_with_the_files_wins_when_the_link_is_slow(ctest_t *test) {
    moverule_job job = {2ull * GIGA, 60000};
    g_machines[0] = moverule_kit_machine(2ull * GIGA, SLOW, 0, 2000);
    g_machines[1] = moverule_kit_machine(0, FAST, 0, PLAIN);
    gives(test, job, 2, (moverule_answer){60000, 1});
    g_machines[0].link_bytes_per_s = 50000000;
    gives(test, job, 2, (moverule_answer){60000, 1});
}

static void t_a_fast_link_moves_the_job(ctest_t *test) {
    g_machines[0] = moverule_kit_machine(2ull * GIGA, GIGA, 0, 2000);
    g_machines[1] = moverule_kit_machine(0, FAST, 0, PLAIN);
    gives(test, (moverule_job){2ull * GIGA, 60000}, 2, (moverule_answer){32000, 0});
}

static void home_and_other(uint64_t home_ms, uint64_t other_ms) {
    g_machines[0] = moverule_kit_machine(0, 0, home_ms, PLAIN);
    g_machines[1] = moverule_kit_machine(1000, 1000000, other_ms - 1, PLAIN);
}

static void t_a_small_gain_does_not_move_the_job(ctest_t *test) {
    static const uint64_t ends[][2] = {{10000, 8001}, {4000, 3001}, {5000, 4001}, {5006, 4005}, {100000, 99000}, {100000, 80001}};
    for (uint32_t index = 0; index < sizeof ends / sizeof ends[0]; index++) {
        home_and_other(ends[index][0], ends[index][1]);
        gives(test, (moverule_job){1000, 0}, 2, (moverule_answer){ends[index][0], 0});
    }
}

static void t_a_large_gain_moves_the_job(ctest_t *test) {
    static const uint64_t ends[][2] = {{10000, 8000}, {4000, 3000}, {5000, 4000}, {5006, 4004}, {100000, 80000}};
    for (uint32_t index = 0; index < sizeof ends / sizeof ends[0]; index++) {
        home_and_other(ends[index][0], ends[index][1]);
        gives(test, (moverule_job){1000, 0}, 2, (moverule_answer){ends[index][1], 1});
    }
}

static void t_unknown_bytes_count_as_all_bytes(ctest_t *test) {
    moverule_job job = {GIGA, 10000};
    g_machines[0] = moverule_kit_machine(UNKNOWN, FAST, 0, 2000);
    g_machines[1] = moverule_kit_machine(0, FAST, 0, PLAIN);
    gives(test, job, 2, (moverule_answer){10000, 1});
    gives(test, job, 1, (moverule_answer){15000, 0});
    g_machines[0] = moverule_kit_machine(5ull * GIGA, FAST, 0, PLAIN);
    gives(test, job, 1, (moverule_answer){20000, 0});
}

static void t_an_unknown_input_is_not_nothing(ctest_t *test) {
    g_machines[0] = moverule_kit_machine(UNKNOWN, GIGA, 0, PLAIN);
    g_machines[1] = moverule_kit_machine(0, GIGA, 60000, PLAIN);
    gives(test, (moverule_job){UNKNOWN, 10000}, 2, (moverule_answer){70000, 1});
}

static void t_a_job_without_files_is_at_home_everywhere(ctest_t *test) {
    moverule_job job = {0, 10000};
    g_machines[0] = moverule_kit_machine(UNKNOWN, 0, 0, PLAIN);
    g_machines[1] = moverule_kit_machine(0, FAST, 1, PLAIN);
    gives(test, job, 2, (moverule_answer){10000, 0});
    g_machines[0] = moverule_kit_machine(0, FAST, 1, PLAIN);
    g_machines[1] = moverule_kit_machine(UNKNOWN, 0, 0, PLAIN);
    gives(test, job, 2, (moverule_answer){10000, 1});
}

static void t_the_best_of_two_holders_is_home(ctest_t *test) {
    moverule_job job = {GIGA, 1000};
    g_machines[0] = moverule_kit_machine(0, GIGA, 9000, PLAIN);
    g_machines[1] = moverule_kit_machine(0, GIGA, 8000, PLAIN);
    g_machines[2] = moverule_kit_machine(GIGA, GIGA, 6000, PLAIN);
    gives(test, job, 3, (moverule_answer){9000, 1});
    g_machines[2].wait_ms = 5201;
    gives(test, job, 3, (moverule_answer){9000, 1});
    g_machines[2].wait_ms = 5200;
    gives(test, job, 3, (moverule_answer){7200, 2});
}

static void t_a_holder_that_cannot_take_it_is_no_home(ctest_t *test) {
    moverule_job job = {GIGA, 1000};
    g_machines[0] = moverule_kit_machine(0, GIGA, 0, PLAIN);
    g_machines[1] = moverule_kit_machine(GIGA, GIGA, 0, PLAIN);
    g_machines[0].open = false;
    gives(test, job, 2, (moverule_answer){2000, 1});
    g_machines[0].open = true;
    g_machines[0].fits = false;
    gives(test, job, 2, (moverule_answer){2000, 1});
}

static void t_an_unknown_link_counts_as_the_slowest_known(ctest_t *test) {
    moverule_job job = {GIGA, 0};
    g_machines[0] = moverule_kit_machine(GIGA, UNKNOWN, 0, PLAIN);
    g_machines[1] = moverule_kit_machine(GIGA, SLOW, 1, PLAIN);
    g_machines[2] = moverule_kit_machine(GIGA, FAST, 0, PLAIN);
    g_machines[2].open = false;
    gives(test, job, 3, (moverule_answer){100000, 0});
    g_machines[1] = moverule_kit_machine(GIGA, 5000000, 0, PLAIN);
    g_machines[1].open = false;
    gives(test, job, 2, (moverule_answer){200000, 0});
    g_machines[1] = moverule_kit_machine(GIGA, 0, 0, PLAIN);
    g_machines[2] = moverule_kit_machine(GIGA, SLOW, 1, PLAIN);
    gives(test, job, 3, (moverule_answer){100000, 0});
    gives(test, job, 1, (moverule_answer){10000, 0});
}

static void t_a_link_of_nothing_brings_nothing(ctest_t *test) {
    g_machines[0] = moverule_kit_machine(GIGA, 0, 0, PLAIN);
    g_machines[1] = moverule_kit_machine(GIGA, 1000, 0, PLAIN);
    gives(test, (moverule_job){GIGA, 0}, 2, (moverule_answer){GIGA, 1});
    gives(test, (moverule_job){GIGA, 5000}, 1, (moverule_answer){UINT64_MAX, 0});
    g_machines[0].missing_bytes = 0;
    gives(test, (moverule_job){GIGA, 5000}, 1, (moverule_answer){5000, 0});
}

CTEST_SUITE("moverule_files",
            {"the_machine_with_the_files_wins_when_the_link_is_slow", t_the_machine_with_the_files_wins_when_the_link_is_slow},
            {"a_fast_link_moves_the_job", t_a_fast_link_moves_the_job},
            {"a_small_gain_does_not_move_the_job", t_a_small_gain_does_not_move_the_job},
            {"a_large_gain_moves_the_job", t_a_large_gain_moves_the_job},
            {"unknown_bytes_count_as_all_bytes", t_unknown_bytes_count_as_all_bytes},
            {"an_unknown_input_is_not_nothing", t_an_unknown_input_is_not_nothing},
            {"a_job_without_files_is_at_home_everywhere", t_a_job_without_files_is_at_home_everywhere},
            {"the_best_of_two_holders_is_home", t_the_best_of_two_holders_is_home},
            {"a_holder_that_cannot_take_it_is_no_home", t_a_holder_that_cannot_take_it_is_no_home},
            {"an_unknown_link_counts_as_the_slowest_known", t_an_unknown_link_counts_as_the_slowest_known},
            {"a_link_of_nothing_brings_nothing", t_a_link_of_nothing_brings_nothing})
