#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/sim/boxsim/tests/boxkit.h"

enum { START_MS = 100, LONG_MS = 100000, FIRST_NAME = 1000 };

static const boxsim_script ENDLESS = {.start_ms = START_MS, .endless = true};

static boxkit kit;

static void t_a_name_in_use_is_refused(ctest_t *test) {
    CHECK(test, boxkit_open(&kit, &machinesim_profiles[0]));
    CHECK_EQ_I64(test, boxkit_start(&kit, 0, &ENDLESS), BOXSIM_OK);
    CHECK_EQ_I64(test, boxkit_start(&kit, 0, &ENDLESS), BOXSIM_E_NAME);
    boxkit_run_to(&kit, LONG_MS);
    CHECK_EQ_I64(test, boxsim_state_of(&kit.boxes, 0), BOXSIM_RUNNING);
    CHECK_EQ_I64(test, boxkit_start(&kit, 0, &ENDLESS), BOXSIM_E_NAME);
    CHECK_EQ_U64(test, boxkit_count(&kit, 1), 1);
    CHECK(test, boxsim_stop(&kit.boxes, 0));
    CHECK_EQ_I64(test, boxkit_start(&kit, 0, &ENDLESS), BOXSIM_OK);
}

static void t_all_names_are_listed_and_one_box_too_many_is_refused(ctest_t *test) {
    uint64_t names[BOXSIM_BOXES] = {0};
    CHECK(test, boxkit_open(&kit, &machinesim_profiles[0]));
    CHECK_EQ_U64(test, boxsim_list(&kit.boxes, names, BOXSIM_BOXES), 0);
    for (uint64_t index = 0; index < BOXSIM_BOXES; index++) {
        CHECK_EQ_I64(test, boxkit_start(&kit, FIRST_NAME + index, &ENDLESS), BOXSIM_OK);
    }
    CHECK_EQ_I64(test, boxkit_start(&kit, 1, &ENDLESS), BOXSIM_E_ROOM);
    CHECK_EQ_I64(test, boxkit_start(&kit, FIRST_NAME, &ENDLESS), BOXSIM_E_NAME);
    CHECK_EQ_U64(test, boxsim_list(&kit.boxes, names, BOXSIM_BOXES), BOXSIM_BOXES);
    for (uint64_t index = 0; index < BOXSIM_BOXES; index++) {
        CHECK_EQ_U64(test, names[index], FIRST_NAME + index);
    }
    CHECK(test, boxsim_stop(&kit.boxes, FIRST_NAME + 3));
    CHECK_EQ_U64(test, boxsim_list(&kit.boxes, names, BOXSIM_BOXES), BOXSIM_BOXES - 1);
    CHECK_EQ_U64(test, names[3], FIRST_NAME + 4);
    CHECK_EQ_U64(test, boxsim_list(&kit.boxes, names, 2), 2);
    CHECK_EQ_I64(test, boxkit_start(&kit, 1, &ENDLESS), BOXSIM_OK);
}

static void t_next_ms_names_each_change(ctest_t *test) {
    const boxsim_script script = {.steps = {{.work = {800}, .most = {1000}}, {.work = {0, 40000}, .most = {0, 20000}}},
                                  .step_count = 2,
                                  .start_ms = START_MS};
    CHECK(test, boxkit_open(&kit, &machinesim_profiles[0]));
    CHECK_EQ_U64(test, boxsim_next_ms(&kit.boxes), BOXSIM_NEVER);
    CHECK_EQ_I64(test, boxkit_start(&kit, 1, &script), BOXSIM_OK);
    CHECK_EQ_U64(test, boxsim_next_ms(&kit.boxes), 100);
    boxsim_advance(&kit.boxes, 100);
    CHECK_EQ_U64(test, boxsim_next_ms(&kit.boxes), 1100);
    boxsim_advance(&kit.boxes, 700);
    CHECK_EQ_U64(test, boxsim_next_ms(&kit.boxes), 1100);
    boxsim_advance(&kit.boxes, 1100);
    CHECK_EQ_U64(test, boxsim_next_ms(&kit.boxes), 3100);
    boxsim_advance(&kit.boxes, 3099);
    CHECK_EQ_U64(test, boxkit_count(&kit, 0), 0);
    boxsim_advance(&kit.boxes, 3100);
    CHECK_EQ_U64(test, boxkit_count(&kit, 0), 1);
    CHECK_EQ_U64(test, boxsim_next_ms(&kit.boxes), BOXSIM_NEVER);
}

static void t_a_script_that_cannot_end_its_work_is_refused(ctest_t *test) {
    boxsim_script script = {.steps = {{.work = {BOXSIM_WORK_MOST}, .most = {1}}, {.memory_bytes = 1}},
                            .step_count = BOXSIM_STEPS,
                            .start_ms = BOXSIM_START_MOST_MS};
    CHECK(test, boxkit_open(&kit, &machinesim_profiles[0]));
    CHECK_EQ_I64(test, boxkit_start(&kit, 1, &script), BOXSIM_OK);
    script.start_ms++;
    CHECK_EQ_I64(test, boxkit_start(&kit, 2, &script), BOXSIM_E_SCRIPT);
    script.start_ms = 0;
    script.step_count++;
    CHECK_EQ_I64(test, boxkit_start(&kit, 2, &script), BOXSIM_E_SCRIPT);
    script.step_count = BOXSIM_STEPS;
    script.steps[0].work[BOXSIM_CPU]++;
    CHECK_EQ_I64(test, boxkit_start(&kit, 2, &script), BOXSIM_E_SCRIPT);
    script.steps[0].work[BOXSIM_CPU] = 0;
    script.steps[3].work[BOXSIM_NETWORK] = 1;
    CHECK_EQ_I64(test, boxkit_start(&kit, 2, &script), BOXSIM_E_SCRIPT);
    script.steps[3].most[BOXSIM_NETWORK] = 1;
    CHECK_EQ_I64(test, boxkit_start(&kit, 2, &script), BOXSIM_OK);
}

static void t_a_machine_out_of_range_is_refused(ctest_t *test) {
    const machinesim_profile bad[] = {{"cores", 0, 1, 1, 1, 1, 1},
                                      {"disk", 1, 1, 1, 1, 0, 1},
                                      {"network", 1, 1, 1, 1, 1, 1ull + UINT32_MAX},
                                      {"still", 1, 0, 1, 1, 1, 1},
                                      {"fast", 1, 1000001, 1, 1, 1, 1}};
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        CHECK(test, !boxkit_open(&kit, &bad[index]));
    }
    for (size_t index = 0; index < MACHINESIM_PROFILES; index++) {
        CHECK(test, boxkit_open(&kit, &machinesim_profiles[index]));
    }
}

CTEST_SUITE("boxsim_name",
    {"a_name_in_use_is_refused", t_a_name_in_use_is_refused},
    {"all_names_are_listed_and_one_box_too_many_is_refused", t_all_names_are_listed_and_one_box_too_many_is_refused},
    {"next_ms_names_each_change", t_next_ms_names_each_change},
    {"a_script_that_cannot_end_its_work_is_refused", t_a_script_that_cannot_end_its_work_is_refused},
    {"a_machine_out_of_range_is_refused", t_a_machine_out_of_range_is_refused})
