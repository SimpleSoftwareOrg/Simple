#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/sim/boxsim/tests/boxkit.h"

enum { LONG_MS = 100000, WORK_MS = 4000, FULL_CPU_WORK = 19200, FULL_OPS_WORK = 80000, FULL_BYTES_WORK = 400000000 };

typedef struct share_case {
    boxsim_shared shared;
    uint64_t work;
    uint32_t most;
} share_case;

static const share_case CASES[] = {{BOXSIM_CPU, FULL_CPU_WORK, 6000},
                                   {BOXSIM_DISK_OPS, FULL_OPS_WORK, 20000},
                                   {BOXSIM_NETWORK, FULL_BYTES_WORK, 100000000}};

static boxkit kit;

static boxsim_script script_for(const share_case *row, uint32_t parts) {
    boxsim_script script = {.step_count = 1};
    script.steps[0].work[row->shared] = row->work / parts;
    script.steps[0].most[row->shared] = row->most / parts;
    return script;
}

static void t_one_box_ends_at_the_expected_time(ctest_t *test) {
    static const boxsim_script script = {
        .steps = {{.work = {12000, 10000, 1000}, .most = {2000, 5000, 1000}}}, .step_count = 1, .start_ms = 1500,
        .code = 3, .digest = 77};
    CHECK(test, boxkit_open(&kit, &machinesim_profiles[0]));
    CHECK_EQ_I64(test, boxkit_start(&kit, 1, &script), BOXSIM_OK);
    boxkit_run_to(&kit, LONG_MS);
    CHECK(test, boxkit_ended(&kit, 1, BOXSIM_EXIT, 1500 + 7500));
    CHECK_EQ_U64(test, boxkit_end_of(&kit, 1)->end.code, 3);
    CHECK_EQ_U64(test, boxkit_end_of(&kit, 1)->end.digest, 77);
    CHECK_EQ_U64(test, boxkit_end_of(&kit, 1)->end.cpu_ms, 12000);
    CHECK(test, boxkit_open(&kit, &machinesim_profiles[2]));
    CHECK_EQ_I64(test, boxkit_start(&kit, 1, &script), BOXSIM_OK);
    boxkit_run_to(&kit, LONG_MS);
    CHECK(test, boxkit_ended(&kit, 1, BOXSIM_EXIT, 1500 + 4000));
}

static void t_a_step_ends_when_all_its_work_is_done(ctest_t *test) {
    static const boxsim_script script = {.steps = {{.work = {800, 40000, 0}, .most = {1000, 20000, 0}},
                                            {.work = {0, 20000, 300000}, .most = {0, 20000, 100000}},
                                            {.memory_bytes = 7},
                                            {.work = {3200, 0, 100000}, .most = {1000, 0, 100000}}},
                                  .step_count = 4};
    CHECK(test, boxkit_open(&kit, &machinesim_profiles[0]));
    CHECK_EQ_I64(test, boxkit_start(&kit, 1, &script), BOXSIM_OK);
    boxkit_run_to(&kit, LONG_MS);
    CHECK(test, boxkit_ended(&kit, 1, BOXSIM_EXIT, 2000 + 3000 + 4000));
    CHECK_EQ_U64(test, boxkit_end_of(&kit, 1)->end.cpu_ms, 4000);
    CHECK_EQ_U64(test, boxkit_end_of(&kit, 1)->end.memory_bytes, 7);
}

static void run_two(ctest_t *test, const share_case *row, uint32_t parts, uint64_t expected_ms) {
    const boxsim_script script = script_for(row, parts);
    CHECK(test, boxkit_open(&kit, &machinesim_profiles[0]));
    CHECK_EQ_I64(test, boxkit_start(&kit, 1, &script), BOXSIM_OK);
    CHECK_EQ_I64(test, boxkit_start(&kit, 2, &script), BOXSIM_OK);
    boxkit_run_to(&kit, LONG_MS);
    CHECK(test, boxkit_ended(&kit, 1, BOXSIM_EXIT, expected_ms));
    CHECK(test, boxkit_ended(&kit, 2, BOXSIM_EXIT, expected_ms));
}

static void t_two_boxes_on_too_little_take_twice_as_long(ctest_t *test) {
    for (size_t index = 0; index < sizeof CASES / sizeof CASES[0]; index++) {
        run_two(test, &CASES[index], 1, 2u * WORK_MS);
    }
}

static void t_two_boxes_that_just_fit_do_not_slow_each_other(ctest_t *test) {
    for (size_t index = 0; index < sizeof CASES / sizeof CASES[0]; index++) {
        run_two(test, &CASES[index], 2, WORK_MS);
    }
}

static void t_every_box_gets_the_same_part_of_its_wish(ctest_t *test) {
    static const boxsim_script large = {.steps = {{.work = {28800}, .most = {6000}}}, .step_count = 1};
    static const boxsim_script small = {.steps = {{.work = {4800}, .most = {3000}}}, .step_count = 1};
    CHECK(test, boxkit_open(&kit, &machinesim_profiles[0]));
    CHECK_EQ_I64(test, boxkit_start(&kit, 1, &large), BOXSIM_OK);
    CHECK_EQ_I64(test, boxkit_start(&kit, 2, &small), BOXSIM_OK);
    boxkit_run_to(&kit, LONG_MS);
    CHECK(test, boxkit_ended(&kit, 2, BOXSIM_EXIT, 3000));
    CHECK(test, boxkit_ended(&kit, 1, BOXSIM_EXIT, 7000));
}

static void t_finished_work_slows_nobody(ctest_t *test) {
    static const boxsim_script mixed = {.steps = {{.work = {9600, 0, 1000000}, .most = {6000, 0, 100000}}},
                                        .step_count = 1};
    const boxsim_script plain = script_for(&CASES[0], 1);
    CHECK(test, boxkit_open(&kit, &machinesim_profiles[0]));
    CHECK_EQ_I64(test, boxkit_start(&kit, 1, &mixed), BOXSIM_OK);
    CHECK_EQ_I64(test, boxkit_start(&kit, 2, &plain), BOXSIM_OK);
    boxkit_run_to(&kit, LONG_MS);
    CHECK(test, boxkit_ended(&kit, 2, BOXSIM_EXIT, 6000));
    CHECK(test, boxkit_ended(&kit, 1, BOXSIM_EXIT, 10000));
}

static void t_the_largest_figures_do_not_overflow(ctest_t *test) {
    const machinesim_profile huge = {"huge", UINT32_MAX, 1000000, 1, 1, UINT32_MAX, UINT32_MAX};
    static const boxsim_script script = {
        .steps = {{.work = {BOXSIM_WORK_MOST, BOXSIM_WORK_MOST, BOXSIM_WORK_MOST},
                   .most = {UINT32_MAX, UINT32_MAX, UINT32_MAX}}},
        .step_count = 1};
    CHECK(test, boxkit_open(&kit, &huge));
    for (uint64_t name = 1; name <= BOXSIM_BOXES; name++) {
        CHECK_EQ_I64(test, boxkit_start(&kit, name, &script), BOXSIM_OK);
    }
    boxkit_run_to(&kit, 10000000);
    for (uint64_t name = 1; name <= BOXSIM_BOXES; name++) {
        CHECK(test, boxkit_ended(&kit, name, BOXSIM_EXIT, 9313225));
        CHECK_EQ_U64(test, boxkit_end_of(&kit, name)->end.cpu_ms, BOXSIM_WORK_MOST);
    }
}

static void t_the_smallest_share_still_ends(ctest_t *test) {
    const machinesim_profile least = {"least", 1, 1, 1, 1, 1, 1};
    static const boxsim_script small = {.steps = {{.work = {1}, .most = {1}}}, .step_count = 1};
    static const boxsim_script large = {.steps = {{.work = {BOXSIM_WORK_MOST}, .most = {UINT32_MAX}}}, .step_count = 1};
    CHECK(test, boxkit_open(&kit, &least));
    CHECK_EQ_I64(test, boxkit_start(&kit, 1, &small), BOXSIM_OK);
    CHECK_EQ_I64(test, boxkit_start(&kit, 2, &large), BOXSIM_OK);
    boxkit_run_to(&kit, 2000000);
    CHECK(test, boxkit_ended(&kit, 1, BOXSIM_EXIT, 1000000));
}

CTEST_SUITE("boxsim_share",
    {"one_box_ends_at_the_expected_time", t_one_box_ends_at_the_expected_time},
    {"a_step_ends_when_all_its_work_is_done", t_a_step_ends_when_all_its_work_is_done},
    {"two_boxes_on_too_little_take_twice_as_long", t_two_boxes_on_too_little_take_twice_as_long},
    {"two_boxes_that_just_fit_do_not_slow_each_other", t_two_boxes_that_just_fit_do_not_slow_each_other},
    {"every_box_gets_the_same_part_of_its_wish", t_every_box_gets_the_same_part_of_its_wish},
    {"finished_work_slows_nobody", t_finished_work_slows_nobody},
    {"the_largest_figures_do_not_overflow", t_the_largest_figures_do_not_overflow},
    {"the_smallest_share_still_ends", t_the_smallest_share_still_ends})
