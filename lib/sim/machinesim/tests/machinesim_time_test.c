#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/sim/machinesim/tests/machinekit.h"

enum { SEED = 5, FAR_SEC = 100000 };

static machinekit kit;
static machinekit other;

static void check_wall(ctest_t *test, int64_t after_ms) {
    const ports_wall_time_t wall = machinekit_wall(&kit);
    const int64_t seconds = wall.sec - MACHINEKIT_WALL_SEC;
    CHECK(test, seconds > -FAR_SEC && seconds < FAR_SEC);
    CHECK_EQ_I64(test, seconds % FAR_SEC * 1000 + wall.ms, after_ms);
}

static void t_time_follows_the_world(ctest_t *test) {
    uint64_t begin_ms;
    CHECK(test, machinekit_open(&kit, SEED));
    begin_ms = machinekit_mono(&kit);
    machinesim_advance(&kit.machine, MACHINEKIT_WORLD_MS + 1234);
    CHECK_EQ_U64(test, machinekit_mono(&kit), begin_ms + 1234);
    check_wall(test, 1234);
    machinesim_advance(&kit.machine, MACHINEKIT_WORLD_MS);
    CHECK_EQ_U64(test, machinekit_mono(&kit), begin_ms + 1234);
}

static void t_each_machine_starts_with_another_monotonic_time(ctest_t *test) {
    CHECK(test, machinekit_open(&kit, SEED));
    CHECK(test, machinekit_open(&other, SEED + 1));
    CHECK(test, machinekit_mono(&kit) != machinekit_mono(&other));
    CHECK(test, kit.machine.boot != other.machine.boot);
    CHECK(test, machinekit_open(&other, SEED));
    CHECK_EQ_U64(test, machinekit_mono(&kit), machinekit_mono(&other));
    CHECK_EQ_U64(test, kit.machine.boot, other.machine.boot);
}

static void t_a_start_has_another_boot_number_and_a_clock_from_the_beginning(ctest_t *test) {
    uint64_t begin_ms;
    uint64_t boot;
    CHECK(test, machinekit_open(&kit, SEED));
    begin_ms = machinekit_mono(&kit);
    boot = kit.machine.boot;
    machinesim_advance(&kit.machine, MACHINEKIT_WORLD_MS + 700);
    CHECK(test, machinesim_crash(&kit.machine));
    machinesim_advance(&kit.machine, MACHINEKIT_WORLD_MS + 900);
    CHECK(test, machinesim_start(&kit.machine));
    CHECK(test, kit.machine.boot != boot);
    CHECK_EQ_U64(test, machinekit_mono(&kit), begin_ms);
    check_wall(test, 900);
    machinesim_advance(&kit.machine, MACHINEKIT_WORLD_MS + 1000);
    CHECK_EQ_U64(test, machinekit_mono(&kit), begin_ms + 100);
    check_wall(test, 1000);
}

static void t_a_wall_jump_leaves_the_monotonic_clock_alone(ctest_t *test) {
    uint64_t begin_ms;
    CHECK(test, machinekit_open(&kit, SEED));
    begin_ms = machinekit_mono(&kit);
    machinesim_wall_jump(&kit.machine, 3600250);
    check_wall(test, 3600250);
    machinesim_wall_jump(&kit.machine, -7200500);
    check_wall(test, -3600250);
    machinesim_wall_jump(&kit.machine, 999);
    check_wall(test, -3599251);
    CHECK_EQ_U64(test, machinekit_mono(&kit), begin_ms);
    machinesim_advance(&kit.machine, MACHINEKIT_WORLD_MS + 10);
    CHECK_EQ_U64(test, machinekit_mono(&kit), begin_ms + 10);
    check_wall(test, -3599241);
}

static void t_a_stalled_machine_loses_time_but_no_files(ctest_t *test) {
    uint64_t begin_ms;
    CHECK(test, machinekit_open(&kit, SEED));
    begin_ms = machinekit_mono(&kit);
    CHECK_EQ_I64(test, machinekit_append(&kit, "kept", "old"), PORTS_KFS_OK);
    machinesim_stall(&kit.machine, MACHINEKIT_WORLD_MS + 300);
    machinesim_stall(&kit.machine, MACHINEKIT_WORLD_MS + 100);
    CHECK(test, machinesim_is_up(&kit.machine));
    machinesim_advance(&kit.machine, MACHINEKIT_WORLD_MS + 299);
    CHECK(test, !machinesim_runs(&kit.machine));
    machinesim_advance(&kit.machine, MACHINEKIT_WORLD_MS + 300);
    CHECK(test, machinesim_runs(&kit.machine));
    CHECK_EQ_U64(test, machinekit_mono(&kit), begin_ms + 300);
    check_wall(test, 300);
    CHECK(test, machinekit_holds(&kit, "kept", "old"));
    CHECK_EQ_I64(test, machinekit_append(&kit, "kept", "er"), PORTS_KFS_OK);
    CHECK(test, machinekit_holds(&kit, "kept", "older"));
}

static void t_a_new_start_ends_the_stall(ctest_t *test) {
    CHECK(test, machinekit_open(&kit, SEED));
    machinesim_stall(&kit.machine, MACHINEKIT_WORLD_MS + 300);
    CHECK(test, machinesim_crash(&kit.machine));
    CHECK(test, machinesim_start(&kit.machine));
    CHECK(test, machinesim_runs(&kit.machine));
}

CTEST_SUITE("machinesim_time",
    {"time_follows_the_world", t_time_follows_the_world},
    {"each_machine_starts_with_another_monotonic_time", t_each_machine_starts_with_another_monotonic_time},
    {"a_start_has_another_boot_number_and_a_clock_from_the_beginning",
     t_a_start_has_another_boot_number_and_a_clock_from_the_beginning},
    {"a_wall_jump_leaves_the_monotonic_clock_alone", t_a_wall_jump_leaves_the_monotonic_clock_alone},
    {"a_stalled_machine_loses_time_but_no_files", t_a_stalled_machine_loses_time_but_no_files},
    {"a_new_start_ends_the_stall", t_a_new_start_ends_the_stall})
