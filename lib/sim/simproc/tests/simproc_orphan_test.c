#include <errno.h>
#include <signal.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <linux/wait.h>
#include <sys/wait.h>

#include "ctest/ctest.h"
#include "lib/sim/simproc/tests/simkit.h"

static simkit kit;
static pproc_found_t found[4];

static const char tag[] = "SIMPLE_PROC_TAG=";

static const simproc_program ESCAPE = {.path = "/bin/escape-sim", .end = SIMPROC_HANGS, .leaves_orphan = true};

static const simproc_program STICKY = {.path = "/bin/sticky-sim", .end = SIMPROC_HANGS, .ignores_term = true,
                                       .leaves_orphan = true};

static const simproc_program STUCK = {.path = "/bin/stuck-sim", .end = SIMPROC_HANGS, .leaves_orphan = true,
                                      .orphan_stuck = true};

static const simproc_program HANG = {.path = "/bin/hang-sim", .end = SIMPROC_HANGS};

static void t_a_leaving_child_outlives_its_parent_until_signalled(ctest_t *test) {
    const pproc_sys_t *table = simproc_table();
    CHECK(test, simkit_init(&kit, 0u));
    CHECK(test, simproc_program_add(&kit.world, &ESCAPE));
    CHECK_EQ_I64(test, simkit_start(&kit, "/bin/escape-sim"), PPROC_OK);
    CHECK_EQ_I64(test, simproc_scan(&kit.world, tag, found, 4u), 1);
    simproc_parent_died(&kit.world);
    CHECK_EQ_U64(test, kit.world.death_kills, 1u);
    CHECK_EQ_U64(test, simproc_orphans_alive(&kit.world), 1u);
    CHECK_EQ_U64(test, simproc_child_of(&kit.world, SIMPROC_FIRST_PID)->state, SIMPROC_ORPHAN);
    CHECK_EQ_I64(test, simproc_scan(&kit.world, tag, found, 4u), 1);
    CHECK_EQ_I64(test, found[0].group, SIMPROC_FIRST_PID);
    CHECK_EQ_MEM(test, found[0].value, found[0].value_len, "test", 4u);
    simproc_parent_died(&kit.world);
    CHECK_EQ_U64(test, kit.world.death_kills, 1u);
    CHECK_EQ_U64(test, simproc_orphans_alive(&kit.world), 1u);
    CHECK_EQ_I64(test, table->kill(&kit.world, -SIMPROC_FIRST_PID, 0), 0);
    CHECK_EQ_I64(test, table->kill(&kit.world, -SIMPROC_FIRST_PID, SIGTERM), 0);
    CHECK_EQ_U64(test, simproc_orphans_alive(&kit.world), 0u);
    CHECK_EQ_I64(test, simproc_scan(&kit.world, tag, found, 4u), 0);
    CHECK_EQ_I64(test, table->kill(&kit.world, -SIMPROC_FIRST_PID, 0), -ESRCH);
}

static void t_sigterm_spares_a_sticky_orphan_and_nothing_ends_a_stuck_one(ctest_t *test) {
    const pproc_sys_t *table = simproc_table();
    CHECK(test, simkit_init(&kit, 0u));
    CHECK(test, simproc_program_add(&kit.world, &STICKY));
    CHECK(test, simproc_program_add(&kit.world, &STUCK));
    CHECK_EQ_I64(test, simkit_start(&kit, "/bin/sticky-sim"), PPROC_OK);
    simproc_parent_died(&kit.world);
    CHECK(test, pproc_init(&kit.proc, simproc_table(), &kit.world));
    CHECK_EQ_I64(test, simkit_start(&kit, "/bin/stuck-sim"), PPROC_OK);
    simproc_parent_died(&kit.world);
    CHECK_EQ_U64(test, simproc_orphans_alive(&kit.world), 2u);
    CHECK_EQ_I64(test, table->kill(&kit.world, -SIMPROC_FIRST_PID, SIGTERM), 0);
    CHECK_EQ_U64(test, simproc_orphans_alive(&kit.world), 2u);
    CHECK_EQ_I64(test, table->kill(&kit.world, -SIMPROC_FIRST_PID, SIGKILL), 0);
    CHECK_EQ_I64(test, table->kill(&kit.world, -(SIMPROC_FIRST_PID + 1), SIGKILL), 0);
    CHECK_EQ_U64(test, simproc_orphans_alive(&kit.world), 1u);
    CHECK_EQ_I64(test, simproc_scan(&kit.world, tag, found, 4u), 1);
    CHECK_EQ_I64(test, found[0].group, SIMPROC_FIRST_PID + 1);
}

static void t_scans_fail_on_demand_and_orphans_are_never_reaped(ctest_t *test) {
    const pproc_sys_t *table = simproc_table();
    CHECK(test, simkit_init(&kit, 0u));
    CHECK(test, simproc_program_add(&kit.world, &ESCAPE));
    CHECK(test, simproc_program_add(&kit.world, &HANG));
    CHECK_EQ_I64(test, simkit_start(&kit, "/bin/hang-sim"), PPROC_OK);
    simproc_parent_died(&kit.world);
    CHECK(test, simproc_child_of(&kit.world, SIMPROC_FIRST_PID) == NULL);
    CHECK(test, pproc_init(&kit.proc, simproc_table(), &kit.world));
    CHECK_EQ_I64(test, simkit_start(&kit, "/bin/escape-sim"), PPROC_OK);
    simproc_parent_died(&kit.world);
    simproc_fault_arm(&kit.world, &(simproc_fault){SIMPROC_CALL_SCAN, 0u, EIO});
    CHECK_EQ_I64(test, simproc_scan(&kit.world, tag, found, 4u), -EIO);
    CHECK_EQ_I64(test, simproc_scan(&kit.world, tag, NULL, 0u), 1);
    CHECK_EQ_I64(test, simproc_scan(&kit.world, "OTHER=", found, 4u), 0);
    CHECK_EQ_I64(test, simproc_scan(&kit.world, NULL, found, 4u), -EINVAL);
    CHECK_EQ_I64(test, table->wait4(&kit.world, SIMPROC_FIRST_PID + 1, WNOHANG, NULL), -ECHILD);
    CHECK_EQ_I64(test, table->waitid(&kit.world, P_PID, SIMPROC_FIRST_PID + 1, WEXITED | WNOHANG), -ECHILD);
}

CTEST_SUITE("simproc_orphan",
    {"a_leaving_child_outlives_its_parent_until_signalled", t_a_leaving_child_outlives_its_parent_until_signalled},
    {"sigterm_spares_a_sticky_orphan_and_nothing_ends_a_stuck_one",
     t_sigterm_spares_a_sticky_orphan_and_nothing_ends_a_stuck_one},
    {"scans_fail_on_demand_and_orphans_are_never_reaped", t_scans_fail_on_demand_and_orphans_are_never_reaped})
