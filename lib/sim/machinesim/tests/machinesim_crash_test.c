#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/sim/machinesim/tests/machinekit.h"

enum { SEED = 5 };

typedef ports_kfs_err_t (*file_call)(machinekit *kit, const char *name, const char *text);

typedef struct crash_case {
    file_call call;
    const char *name;
    const char *before;
    const char *after;
    uint64_t steps;
} crash_case;

static const crash_case CASES[] = {{machinekit_replace, "kept", "old", "new", 4},
                                   {machinekit_replace, "fresh", NULL, "new", 4},
                                   {machinekit_append, "kept", "old", "oldnew", 2},
                                   {machinekit_append, "fresh", NULL, "new", 3}};

static machinekit kit;

static void open_with_files(ctest_t *test) {
    CHECK(test, machinekit_open(&kit, SEED));
    CHECK_EQ_I64(test, machinekit_replace(&kit, "kept", "old"), PORTS_KFS_OK);
    CHECK_EQ_I64(test, machinekit_replace(&kit, "beside", "steady"), PORTS_KFS_OK);
}

static void crash_at_step(ctest_t *test, const crash_case *row, uint64_t step) {
    open_with_files(test);
    CHECK(test, machinesim_crash_at(&kit.machine, step));
    CHECK(test, machinesim_runs(&kit.machine));
    CHECK_EQ_I64(test, row->call(&kit, row->name, "new"), PORTS_KFS_E_IO);
    CHECK(test, !machinesim_is_up(&kit.machine));
    CHECK(test, !machinesim_runs(&kit.machine));
    CHECK_EQ_I64(test, machinekit_append(&kit, "kept", "late"), PORTS_KFS_E_IO);
    CHECK(test, machinesim_start(&kit.machine));
    CHECK(test, machinesim_runs(&kit.machine));
    CHECK(test, machinekit_holds(&kit, row->name, step < row->steps ? row->before : row->after));
    CHECK(test, machinekit_holds(&kit, "beside", "steady"));
}

static void t_a_crash_keeps_only_what_was_synced(ctest_t *test) {
    for (size_t index = 0; index < sizeof CASES / sizeof CASES[0]; index++) {
        for (uint64_t step = 1; step <= CASES[index].steps; step++) {
            crash_at_step(test, &CASES[index], step);
        }
    }
}

static void t_a_crash_after_the_last_step_leaves_the_call_alone(ctest_t *test) {
    open_with_files(test);
    CHECK(test, machinesim_crash_at(&kit.machine, 5));
    CHECK_EQ_I64(test, machinekit_replace(&kit, "kept", "new"), PORTS_KFS_OK);
    CHECK(test, machinesim_is_up(&kit.machine));
    CHECK_EQ_I64(test, machinekit_append(&kit, "kept", "more"), PORTS_KFS_E_IO);
    CHECK(test, !machinesim_is_up(&kit.machine));
    CHECK(test, machinesim_start(&kit.machine));
    CHECK(test, machinekit_holds(&kit, "kept", "new"));
}

static void t_a_crash_between_two_calls_stops_the_machine_and_its_files(ctest_t *test) {
    open_with_files(test);
    CHECK(test, machinesim_crash(&kit.machine));
    CHECK(test, !machinesim_is_up(&kit.machine));
    CHECK(test, !machinesim_runs(&kit.machine));
    CHECK_EQ_I64(test, machinekit_replace(&kit, "kept", "late"), PORTS_KFS_E_IO);
    CHECK_EQ_I64(test, machinekit_append(&kit, "fresh", "late"), PORTS_KFS_E_IO);
    CHECK(test, machinesim_start(&kit.machine));
    CHECK(test, machinekit_holds(&kit, "kept", "old"));
    CHECK(test, machinekit_holds(&kit, "fresh", NULL));
    CHECK_EQ_I64(test, machinekit_append(&kit, "kept", "er"), PORTS_KFS_OK);
    CHECK(test, machinekit_holds(&kit, "kept", "older"));
}

static void t_only_an_up_machine_crashes_and_only_a_down_one_starts(ctest_t *test) {
    open_with_files(test);
    CHECK(test, !machinesim_start(&kit.machine));
    CHECK(test, !machinesim_crash_at(&kit.machine, 0));
    CHECK(test, machinesim_crash(&kit.machine));
    CHECK(test, !machinesim_crash(&kit.machine));
    CHECK(test, !machinesim_crash_at(&kit.machine, 9));
    CHECK_EQ_I64(test, machinekit_append(&kit, "kept", "late"), PORTS_KFS_E_IO);
    CHECK(test, machinesim_start(&kit.machine));
    CHECK(test, !machinesim_start(&kit.machine));
}

static void t_a_disk_that_does_not_fit_its_storage_is_refused(ctest_t *test) {
    simrng_t random = {{1, 2, 3, 4}};
    machinesim_setup setup = {.profile = &machinesim_profiles[0], .random = &random, .storage = kit.store,
                              .storage_bytes = sizeof kit.store, .content_bytes = sizeof kit.store, .files = 1};
    CHECK(test, !machinesim_init(&kit.machine, &setup));
    setup.content_bytes = 100;
    CHECK(test, machinesim_init(&kit.machine, &setup));
}

CTEST_SUITE("machinesim_crash",
    {"a_crash_keeps_only_what_was_synced", t_a_crash_keeps_only_what_was_synced},
    {"a_crash_after_the_last_step_leaves_the_call_alone", t_a_crash_after_the_last_step_leaves_the_call_alone},
    {"a_crash_between_two_calls_stops_the_machine_and_its_files",
     t_a_crash_between_two_calls_stops_the_machine_and_its_files},
    {"only_an_up_machine_crashes_and_only_a_down_one_starts",
     t_only_an_up_machine_crashes_and_only_a_down_one_starts},
    {"a_disk_that_does_not_fit_its_storage_is_refused", t_a_disk_that_does_not_fit_its_storage_is_refused})
