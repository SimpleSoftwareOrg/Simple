#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/sim/boxsim/tests/boxkit.h"

enum { LONG_MS = 100000, SECOND_MS = 1000, SECOND_WORK = 800, START_MS = 500 };

static const boxsim_script ONE_SECOND = {
    .steps = {{.work = {SECOND_WORK}, .most = {1000}}}, .step_count = 1, .start_ms = START_MS, .code = 5, .digest = 9};

static const boxsim_script TWO_FULL_SECONDS = {
    .steps = {{.work = {SECOND_WORK}, .most = {1000}, .memory_bytes = BOXKIT_ROOMY, .disk_bytes = BOXKIT_ROOMY},
              {.work = {SECOND_WORK}, .most = {1000}, .memory_bytes = BOXKIT_ROOMY, .disk_bytes = BOXKIT_ROOMY}},
    .step_count = 2,
    .code = 5,
    .digest = 9};

static boxkit kit;

static void open_kit(ctest_t *test) {
    CHECK(test, boxkit_open(&kit, &machinesim_profiles[0]));
}

static void start_with_wall(ctest_t *test, uint64_t name, const boxsim_script *script, uint64_t wall_ms) {
    const boxsim_limits limits = {.wall_ms = wall_ms};
    CHECK_EQ_I64(test, boxsim_start(&kit.boxes, name, &limits, script), BOXSIM_OK);
}

static void check_above(ctest_t *test, const boxsim_step *second, boxsim_cause cause) {
    boxsim_script greedy = TWO_FULL_SECONDS;
    greedy.steps[1] = *second;
    open_kit(test);
    CHECK_EQ_I64(test, boxkit_start(&kit, 1, &greedy), BOXSIM_OK);
    CHECK_EQ_I64(test, boxkit_start(&kit, 2, &TWO_FULL_SECONDS), BOXSIM_OK);
    boxkit_run_to(&kit, LONG_MS);
    CHECK(test, boxkit_ended(&kit, 1, cause, SECOND_MS));
    CHECK_EQ_U64(test, boxkit_end_of(&kit, 1)->end.code, 0);
    CHECK_EQ_U64(test, boxkit_end_of(&kit, 1)->end.digest, 0);
    CHECK_EQ_U64(test, boxkit_end_of(&kit, 1)->end.cpu_ms, SECOND_WORK);
    CHECK_EQ_U64(test, boxkit_end_of(&kit, 1)->end.memory_bytes, BOXKIT_ROOMY);
    CHECK(test, boxkit_ended(&kit, 2, BOXSIM_EXIT, 2 * SECOND_MS));
    CHECK_EQ_U64(test, boxkit_end_of(&kit, 2)->end.code, 5);
}

static void t_a_box_above_its_memory_ends_and_its_neighbour_does_not(ctest_t *test) {
    check_above(test, &(boxsim_step){.work = {1}, .most = {1}, .memory_bytes = BOXKIT_ROOMY + 1}, BOXSIM_MEMORY);
}

static void t_a_box_above_its_disk_ends_and_its_neighbour_does_not(ctest_t *test) {
    check_above(test, &(boxsim_step){.work = {1}, .most = {1}, .disk_bytes = BOXKIT_ROOMY + 1}, BOXSIM_DISK);
}

static void t_a_wall_limit_counts_from_the_start_of_the_program(ctest_t *test) {
    open_kit(test);
    start_with_wall(test, 1, &ONE_SECOND, SECOND_MS / 2);
    start_with_wall(test, 2, &ONE_SECOND, SECOND_MS);
    start_with_wall(test, 3, &ONE_SECOND, SECOND_MS - 1);
    start_with_wall(test, 4, &ONE_SECOND, BOXSIM_NEVER);
    boxkit_run_to(&kit, LONG_MS);
    CHECK(test, boxkit_ended(&kit, 1, BOXSIM_WALL, START_MS + SECOND_MS / 2));
    CHECK_EQ_U64(test, boxkit_end_of(&kit, 1)->end.cpu_ms, SECOND_WORK / 2);
    CHECK_EQ_U64(test, boxkit_end_of(&kit, 1)->end.digest, 0);
    CHECK(test, boxkit_ended(&kit, 2, BOXSIM_EXIT, START_MS + SECOND_MS));
    CHECK(test, boxkit_ended(&kit, 3, BOXSIM_WALL, START_MS + SECOND_MS - 1));
    CHECK(test, boxkit_ended(&kit, 4, BOXSIM_EXIT, START_MS + SECOND_MS));
}

static void t_a_program_without_an_end_runs_until_it_is_ended(ctest_t *test) {
    boxsim_script endless = ONE_SECOND;
    endless.endless = true;
    open_kit(test);
    start_with_wall(test, 1, &endless, 3 * SECOND_MS);
    start_with_wall(test, 2, &endless, 0);
    boxkit_run_to(&kit, LONG_MS);
    CHECK(test, boxkit_ended(&kit, 1, BOXSIM_WALL, START_MS + 3 * SECOND_MS));
    CHECK_EQ_I64(test, boxsim_state_of(&kit.boxes, 2), BOXSIM_RUNNING);
    CHECK_EQ_U64(test, boxsim_next_ms(&kit.boxes), BOXSIM_NEVER);
    CHECK(test, boxsim_stop(&kit.boxes, 2));
    CHECK(test, boxkit_ended(&kit, 2, BOXSIM_STOPPED, LONG_MS));
    CHECK_EQ_U64(test, boxkit_end_of(&kit, 2)->end.cpu_ms, SECOND_WORK);
    CHECK_EQ_I64(test, boxsim_state_of(&kit.boxes, 2), BOXSIM_GONE);
    CHECK(test, !boxsim_stop(&kit.boxes, 2));
    CHECK_EQ_U64(test, boxkit_count(&kit, 0), 2);
}

static void t_the_start_hook_runs_after_the_start_and_before_the_program(ctest_t *test) {
    const boxsim_script empty = {.start_ms = START_MS};
    open_kit(test);
    CHECK_EQ_I64(test, boxkit_start(&kit, 1, &empty), BOXSIM_OK);
    boxkit_run_to(&kit, START_MS - 1);
    CHECK_EQ_U64(test, kit.seen_count, 0);
    CHECK_EQ_I64(test, boxsim_state_of(&kit.boxes, 1), BOXSIM_STARTING);
    boxkit_run_to(&kit, START_MS);
    CHECK_EQ_U64(test, kit.seen_count, 2);
    CHECK_EQ_U64(test, kit.seen[0].started, 1);
    CHECK_EQ_U64(test, kit.seen[0].at_ms, START_MS);
    CHECK_EQ_U64(test, kit.seen[1].started, 0);
    CHECK_EQ_U64(test, kit.seen[1].at_ms, START_MS);
    CHECK_EQ_I64(test, kit.state_at_start, BOXSIM_STARTING);
}

static void t_a_failed_start_hook_runs_nothing(ctest_t *test) {
    open_kit(test);
    kit.refuse = 1;
    CHECK_EQ_I64(test, boxkit_start(&kit, 1, &ONE_SECOND), BOXSIM_OK);
    CHECK_EQ_I64(test, boxkit_start(&kit, 2, &ONE_SECOND), BOXSIM_OK);
    boxkit_run_to(&kit, START_MS);
    CHECK_EQ_I64(test, boxsim_state_of(&kit.boxes, 1), BOXSIM_GONE);
    CHECK_EQ_I64(test, boxsim_state_of(&kit.boxes, 2), BOXSIM_RUNNING);
    boxkit_run_to(&kit, LONG_MS);
    CHECK_EQ_U64(test, boxkit_end_of(&kit, 1)->at_ms, BOXSIM_NEVER);
    CHECK(test, boxkit_ended(&kit, 2, BOXSIM_EXIT, START_MS + SECOND_MS));
}

static void t_a_stop_while_starting_runs_nothing(ctest_t *test) {
    open_kit(test);
    CHECK_EQ_I64(test, boxkit_start(&kit, 1, &ONE_SECOND), BOXSIM_OK);
    boxkit_run_to(&kit, START_MS - 1);
    CHECK(test, boxsim_stop(&kit.boxes, 1));
    CHECK_EQ_I64(test, boxsim_state_of(&kit.boxes, 1), BOXSIM_GONE);
    boxkit_run_to(&kit, LONG_MS);
    CHECK_EQ_U64(test, kit.seen_count, 0);
}

static void t_a_machine_crash_ends_every_box_without_an_end_hook(ctest_t *test) {
    boxsim_script late = ONE_SECOND;
    late.start_ms = 2 * START_MS;
    open_kit(test);
    CHECK_EQ_I64(test, boxkit_start(&kit, 1, &ONE_SECOND), BOXSIM_OK);
    CHECK_EQ_I64(test, boxkit_start(&kit, 2, &late), BOXSIM_OK);
    boxkit_run_to(&kit, START_MS + 100);
    boxsim_crash(&kit.boxes);
    CHECK_EQ_I64(test, boxsim_state_of(&kit.boxes, 1), BOXSIM_GONE);
    CHECK_EQ_I64(test, boxsim_state_of(&kit.boxes, 2), BOXSIM_GONE);
    CHECK_EQ_U64(test, boxsim_next_ms(&kit.boxes), BOXSIM_NEVER);
    boxkit_run_to(&kit, LONG_MS);
    CHECK_EQ_U64(test, kit.seen_count, 1);
    CHECK_EQ_I64(test, boxkit_start(&kit, 1, &ONE_SECOND), BOXSIM_OK);
    boxkit_run_to(&kit, 2 * LONG_MS);
    CHECK(test, boxkit_ended(&kit, 1, BOXSIM_EXIT, LONG_MS + START_MS + SECOND_MS));
}

static void t_a_crash_inside_a_hook_ends_the_others_too(ctest_t *test) {
    open_kit(test);
    kit.crash_at_start = 1;
    CHECK_EQ_I64(test, boxkit_start(&kit, 1, &ONE_SECOND), BOXSIM_OK);
    CHECK_EQ_I64(test, boxkit_start(&kit, 2, &ONE_SECOND), BOXSIM_OK);
    boxkit_run_to(&kit, LONG_MS);
    CHECK_EQ_U64(test, kit.seen_count, 1);
    kit.crash_at_start = BOXSIM_NEVER;
    kit.crash_at_end = 1;
    CHECK_EQ_I64(test, boxkit_start(&kit, 1, &ONE_SECOND), BOXSIM_OK);
    CHECK_EQ_I64(test, boxkit_start(&kit, 2, &ONE_SECOND), BOXSIM_OK);
    boxkit_run_to(&kit, 2 * LONG_MS);
    CHECK_EQ_U64(test, boxkit_count(&kit, 1), 3);
    CHECK_EQ_U64(test, boxkit_count(&kit, 0), 1);
}

CTEST_SUITE("boxsim_end",
    {"a_box_above_its_memory_ends_and_its_neighbour_does_not",
     t_a_box_above_its_memory_ends_and_its_neighbour_does_not},
    {"a_box_above_its_disk_ends_and_its_neighbour_does_not", t_a_box_above_its_disk_ends_and_its_neighbour_does_not},
    {"a_wall_limit_counts_from_the_start_of_the_program", t_a_wall_limit_counts_from_the_start_of_the_program},
    {"a_program_without_an_end_runs_until_it_is_ended", t_a_program_without_an_end_runs_until_it_is_ended},
    {"the_start_hook_runs_after_the_start_and_before_the_program",
     t_the_start_hook_runs_after_the_start_and_before_the_program},
    {"a_failed_start_hook_runs_nothing", t_a_failed_start_hook_runs_nothing},
    {"a_stop_while_starting_runs_nothing", t_a_stop_while_starting_runs_nothing},
    {"a_machine_crash_ends_every_box_without_an_end_hook", t_a_machine_crash_ends_every_box_without_an_end_hook},
    {"a_crash_inside_a_hook_ends_the_others_too", t_a_crash_inside_a_hook_ends_the_others_too})
