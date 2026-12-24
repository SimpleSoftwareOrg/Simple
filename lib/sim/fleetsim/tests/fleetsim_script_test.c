#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/sim/fleetsim/tests/fleetkit.h"

enum { HOSTS = 4, WORK_MS = 20000, START_MS = 3000, AT_MS = 10000, LASTS_MS = 10000, HALF = 500000, DELAY_MS = 9000 };

static const fleetsim_fault wrong[] = {
    {.at_ms = AT_MS, .lasts_ms = LASTS_MS},
    {.at_ms = AT_MS, .lasts_ms = LASTS_MS, .kind = FLEETSIM_FAULT_KINDS},
    {.at_ms = AT_MS, .lasts_ms = LASTS_MS, .kind = FLEETSIM_PROCESS_KILL, .host = HOSTS},
    {.at_ms = AT_MS, .lasts_ms = LASTS_MS, .kind = FLEETSIM_LINK_CUT, .other = HOSTS},
    {.at_ms = AT_MS, .lasts_ms = LASTS_MS, .kind = FLEETSIM_LINK_CUT, .host = 1, .other = 2},
    {.at_ms = AT_MS, .lasts_ms = LASTS_MS, .kind = FLEETSIM_LINK_CUT},
    {.at_ms = AT_MS, .kind = FLEETSIM_LINK_CUT, .host = 1},
    {.at_ms = AT_MS, .lasts_ms = LASTS_MS, .kind = FLEETSIM_LINK_LOSS, .host = 1},
    {.at_ms = AT_MS, .lasts_ms = LASTS_MS, .kind = FLEETSIM_LINK_LOSS, .host = 1, .amount = NETSIM_MILLION + 1},
    {.at_ms = AT_MS, .lasts_ms = LASTS_MS, .kind = FLEETSIM_LINK_DOUBLING, .host = 1, .amount = NETSIM_MILLION + 1},
    {.at_ms = AT_MS, .lasts_ms = LASTS_MS, .kind = FLEETSIM_LINK_DELAY, .host = 1, .amount = FLEETSIM_DELAY_MOST_MS + 1},
    {.at_ms = AT_MS, .kind = FLEETSIM_PROCESS_KILL},
    {.at_ms = AT_MS, .lasts_ms = LASTS_MS, .kind = FLEETSIM_MACHINE_CRASH, .amount = -1},
    {.at_ms = AT_MS, .lasts_ms = FLEETSIM_STALL_LEAST_MS - 1, .kind = FLEETSIM_MACHINE_STALL},
    {.at_ms = AT_MS, .lasts_ms = FLEETSIM_STALL_MOST_MS + 1, .kind = FLEETSIM_MACHINE_STALL},
    {.at_ms = AT_MS, .lasts_ms = LASTS_MS, .kind = FLEETSIM_WALL_JUMP},
};

static void t_a_script_with_a_wrong_row_or_too_many_is_refused(ctest_t *test) {
    static fleetsim_fault many[FLEETSIM_FAULTS + 1];
    for (uint32_t index = 0; index < sizeof wrong / sizeof wrong[0]; index++) CHECK(test, !fleetkit_open_with(HOSTS, &wrong[index], 1));
    for (uint32_t index = 0; index <= FLEETSIM_FAULTS; index++) many[index] = (fleetsim_fault){.at_ms = index, .kind = FLEETSIM_WALL_JUMP};
    CHECK(test, !fleetkit_open_with(HOSTS, many, FLEETSIM_FAULTS + 1));
    CHECK(test, fleetkit_open_with(HOSTS, many, FLEETSIM_FAULTS) && fleetkit_run(1));
    CHECK_EQ_U64(test, fleetkit_world.faulted[FLEETSIM_WALL_JUMP], FLEETSIM_FAULTS);
}

static bool one_job(const fleetsim_fault *faults, uint32_t count) {
    return fleetkit_open_with(HOSTS, faults, count) && fleetkit_run(5) && fleetkit_ask(WORK_MS, START_MS);
}

static void t_a_crash_comes_before_a_box_of_the_same_time(ctest_t *test) {
    fleetsim_fault crash = {.lasts_ms = LASTS_MS, .kind = FLEETSIM_MACHINE_CRASH, .host = 1};
    CHECK(test, one_job(NULL, 0) && fleetkit_run(5));
    CHECK_EQ_U64(test, fleetkit_begun(), 1);
    crash.at_ms = (uint32_t)fleetkit_world.tries[0].begun_ms;
    CHECK(test, one_job(&crash, 1) && fleetkit_run(5));
    CHECK_EQ_U64(test, fleetkit_begun(), 0);
    crash.at_ms++;
    CHECK(test, one_job(&crash, 1) && fleetkit_run(5));
    CHECK_EQ_U64(test, fleetkit_begun(), 1);
}

static uint64_t last_heard_ms(const fleetsim_fault *faults, uint32_t count) {
    return fleetkit_open_with(HOSTS, faults, count) && fleetkit_run(15) ? fleetkit_world.from[1].taken_ms : 0;
}

static void t_a_cut_comes_before_a_frame_of_the_same_time(ctest_t *test) {
    const uint64_t heard_ms = last_heard_ms(NULL, 0);
    fleetsim_fault cut = {.at_ms = (uint32_t)heard_ms, .lasts_ms = LASTS_MS, .kind = FLEETSIM_LINK_CUT, .host = 1};
    CHECK(test, heard_ms > AT_MS);
    CHECK(test, last_heard_ms(&cut, 1) < heard_ms);
    cut.at_ms++;
    CHECK_EQ_U64(test, last_heard_ms(&cut, 1), heard_ms);
}

static uint64_t silence_of_the_node(const fleetsim_fault *faults, uint32_t count) {
    const bool good = fleetkit_open_with(HOSTS, faults, count) && fleetkit_run(90);
    return good ? fleetkit_world.from[1].longest_silence_ms : 0;
}

static void t_rows_on_one_link_add_up(ctest_t *test) {
    const fleetsim_fault cuts[] = {
        {.at_ms = AT_MS, .lasts_ms = LASTS_MS * 2, .kind = FLEETSIM_LINK_CUT, .host = 1},
        {.at_ms = AT_MS + LASTS_MS, .lasts_ms = LASTS_MS * 2, .kind = FLEETSIM_LINK_CUT, .host = 1},
        {.at_ms = AT_MS + LASTS_MS, .lasts_ms = LASTS_MS, .kind = FLEETSIM_LINK_LOSS, .amount = HALF, .host = 1},
    };
    CHECK(test, silence_of_the_node(cuts, 1) >= LASTS_MS * 2 && silence_of_the_node(cuts, 1) < LASTS_MS * 3);
    CHECK(test, silence_of_the_node(cuts, 3) >= LASTS_MS * 3 && silence_of_the_node(cuts, 3) < LASTS_MS * 4);
    CHECK_EQ_U64(test, fleetkit_world.fleet.net.counts.lost, 0);
}

static void t_a_process_starts_when_no_row_holds_it_any_more(ctest_t *test) {
    const fleetsim_fault rows[] = {
        {.at_ms = AT_MS, .lasts_ms = LASTS_MS * 2, .kind = FLEETSIM_MACHINE_CRASH, .host = 1},
        {.at_ms = AT_MS + LASTS_MS, .lasts_ms = LASTS_MS * 2, .kind = FLEETSIM_PROCESS_KILL, .host = 1},
        {.at_ms = AT_MS + LASTS_MS * 3, .lasts_ms = LASTS_MS, .kind = FLEETSIM_PROCESS_KILL, .host = 1},
    };
    CHECK(test, silence_of_the_node(rows, 3) >= LASTS_MS * 4 && silence_of_the_node(rows, 3) < LASTS_MS * 5);
    CHECK_EQ_U64(test, fleetkit_world.from[1].opened, 2);
    CHECK_EQ_U64(test, fleetkit_world.from[1].stopped, 1);
    CHECK_EQ_U64(test, fleetkit_world.fleet.stops, 0);
}

static void t_a_program_can_die_at_a_file_step_of_its_start(ctest_t *test) {
    const fleetsim_fault rows[] = {
        {.at_ms = AT_MS, .lasts_ms = LASTS_MS, .kind = FLEETSIM_PROCESS_KILL, .host = 1},
        {.at_ms = AT_MS + 1, .lasts_ms = LASTS_MS * 2, .kind = FLEETSIM_PROCESS_KILL, .amount = 1, .host = 1},
    };
    CHECK(test, silence_of_the_node(rows, 2) >= LASTS_MS * 2);
    CHECK_EQ_U64(test, fleetkit_world.faulted[FLEETSIM_PROCESS_KILL], 2);
    CHECK_EQ_U64(test, fleetkit_world.from[1].opened, 3);
    CHECK_EQ_U64(test, fleetkit_world.fleet.stops, 0);
}

static void t_a_process_killed_in_a_stall_starts_after_it(ctest_t *test) {
    const fleetsim_fault rows[] = {
        {.at_ms = AT_MS, .lasts_ms = LASTS_MS * 2, .kind = FLEETSIM_MACHINE_STALL, .host = 1},
        {.at_ms = AT_MS + 1, .lasts_ms = 1, .kind = FLEETSIM_PROCESS_KILL, .host = 1},
    };
    CHECK(test, fleetkit_open_with(HOSTS, rows, 2) && fleetsim_run_to(&fleetkit_world.fleet, AT_MS + LASTS_MS * 2 - 1));
    CHECK(test, !fleetkit_world.fleet.nodes[1].up);
    CHECK(test, fleetsim_run_to(&fleetkit_world.fleet, AT_MS + LASTS_MS * 2));
    CHECK(test, fleetkit_world.fleet.nodes[1].up);
    CHECK_EQ_U64(test, fleetkit_world.fleet.stops, 0);
}

static void t_a_removed_row_leaves_the_other_links_alone(ctest_t *test) {
    const fleetsim_fault rows[] = {
        {.at_ms = AT_MS, .lasts_ms = LASTS_MS * 3, .kind = FLEETSIM_LINK_LOSS, .amount = HALF, .host = 2},
        {.at_ms = AT_MS, .lasts_ms = LASTS_MS * 3, .kind = FLEETSIM_LINK_DELAY, .amount = DELAY_MS, .host = 3},
        {.at_ms = AT_MS, .lasts_ms = LASTS_MS * 2, .kind = FLEETSIM_LINK_CUT, .host = 1},
        {.at_ms = AT_MS, .lasts_ms = LASTS_MS, .kind = FLEETSIM_MACHINE_CRASH, .host = 1},
    };
    uint64_t sums[HOSTS] = {0};
    CHECK(test, fleetkit_open_with(HOSTS, rows, 4) && fleetkit_run(120));
    CHECK(test, fleetkit_world.fleet.net.counts.lost != 0 && fleetkit_world.from[3].backwards != 0);
    for (uint32_t host = 1; host < HOSTS; host++) sums[host] = fleetkit_world.from[host].taken_sum;
    CHECK(test, fleetkit_open_with(HOSTS, rows, 2) && fleetkit_run(120));
    CHECK(test, fleetkit_world.from[1].taken_sum != sums[1]);
    CHECK_EQ_U64(test, fleetkit_world.from[2].taken_sum, sums[2]);
    CHECK_EQ_U64(test, fleetkit_world.from[3].taken_sum, sums[3]);
}

CTEST_SUITE("fleetsim_script",
    {"a_script_with_a_wrong_row_or_too_many_is_refused", t_a_script_with_a_wrong_row_or_too_many_is_refused},
    {"a_crash_comes_before_a_box_of_the_same_time", t_a_crash_comes_before_a_box_of_the_same_time},
    {"a_cut_comes_before_a_frame_of_the_same_time", t_a_cut_comes_before_a_frame_of_the_same_time},
    {"a_program_can_die_at_a_file_step_of_its_start", t_a_program_can_die_at_a_file_step_of_its_start},
    {"rows_on_one_link_add_up", t_rows_on_one_link_add_up},
    {"a_process_starts_when_no_row_holds_it_any_more", t_a_process_starts_when_no_row_holds_it_any_more},
    {"a_process_killed_in_a_stall_starts_after_it", t_a_process_killed_in_a_stall_starts_after_it},
    {"a_removed_row_leaves_the_other_links_alone", t_a_removed_row_leaves_the_other_links_alone})
