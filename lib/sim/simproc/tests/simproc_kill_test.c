#include <errno.h>
#include <signal.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/sim/simproc/tests/simkit.h"

static simkit kit;

static const simproc_chunk UP_CHUNKS[] = {{0u, "up\n", 3u, PPROC_STDOUT}};

static const simproc_program HANG = {.path = "/bin/hang-sim", .chunks = UP_CHUNKS, .chunk_count = 1u,
                                     .end = SIMPROC_HANGS};

static const simproc_program STUBBORN = {.path = "/bin/stubborn-sim", .chunks = UP_CHUNKS, .chunk_count = 1u,
                                         .end = SIMPROC_HANGS, .ignores_term = true};

static const simproc_program SEGV = {.path = "/bin/segv-sim", .end = SIMPROC_DIES, .code = SIGSEGV,
                                     .end_ms = 50u};

static uint32_t kills_logged(const simproc *world) {
    uint32_t count = 0;
    uint32_t stored = world->log_count < SIMPROC_LOG ? world->log_count : SIMPROC_LOG;
    for (uint32_t index = 0; index < stored; index++) {
        count += world->log[index].call == SIMPROC_CALL_KILL ? 1u : 0u;
    }
    return count;
}

static void t_a_hanging_child_runs_until_killed(ctest_t *test) {
    pproc_exit_t exit_info;
    CHECK(test, simkit_init(&kit, 0u));
    CHECK(test, simproc_program_add(&kit.world, &HANG));
    CHECK_EQ_I64(test, simkit_start(&kit, "/bin/hang-sim"), PPROC_OK);
    CHECK(test, !simkit_run(&kit, 5000u));
    CHECK_EQ_MEM(test, kit.out, kit.out_len, "up\n", 3u);
    CHECK_EQ_I64(test, pproc_kill_step(&kit.proc, simkit_now(&kit), 1000u), PPROC_OK);
    CHECK_EQ_I64(test, pproc_poll_exit(&kit.proc, &exit_info), PPROC_OK);
    CHECK_EQ_I64(test, exit_info.signal_number, SIGTERM);
    CHECK_EQ_I64(test, exit_info.status, 0);
    CHECK(test, simkit_run(&kit, 100u));
    CHECK_EQ_I64(test, pproc_close(&kit.proc), PPROC_OK);
    CHECK_EQ_U64(test, simproc_open_fds(&kit.world), 0u);
}

static void t_a_child_that_ignores_sigterm_gets_sigkill_after_the_grace(ctest_t *test) {
    pproc_exit_t exit_info;
    CHECK(test, simkit_init(&kit, 0u));
    CHECK(test, simproc_program_add(&kit.world, &STUBBORN));
    CHECK_EQ_I64(test, simkit_start(&kit, "/bin/stubborn-sim"), PPROC_OK);
    uint64_t began = simkit_now(&kit);
    CHECK_EQ_I64(test, pproc_kill_step(&kit.proc, began, 1000u), PPROC_OK);
    CHECK_EQ_I64(test, pproc_poll_exit(&kit.proc, &exit_info), PPROC_AGAIN);
    simkit_advance(&kit, 999u);
    CHECK_EQ_I64(test, pproc_kill_step(&kit.proc, simkit_now(&kit), 1000u), PPROC_OK);
    CHECK_EQ_I64(test, pproc_poll_exit(&kit.proc, &exit_info), PPROC_AGAIN);
    simkit_advance(&kit, 1u);
    CHECK_EQ_I64(test, pproc_kill_step(&kit.proc, simkit_now(&kit), 1000u), PPROC_OK);
    CHECK_EQ_I64(test, pproc_poll_exit(&kit.proc, &exit_info), PPROC_OK);
    CHECK_EQ_I64(test, exit_info.signal_number, SIGKILL);
    CHECK_EQ_U64(test, simproc_child_of(&kit.world, SIMPROC_FIRST_PID)->ended_ms, began + 1000u);
    CHECK_EQ_U64(test, kills_logged(&kit.world), 3u);
}

static void t_a_script_that_dies_by_a_signal_reports_it(ctest_t *test) {
    CHECK(test, simkit_init(&kit, 0u));
    CHECK(test, simproc_program_add(&kit.world, &SEGV));
    CHECK_EQ_I64(test, simkit_start(&kit, "/bin/segv-sim"), PPROC_OK);
    CHECK(test, simkit_run(&kit, 1000u));
    CHECK_EQ_I64(test, kit.exit_info.signal_number, SIGSEGV);
    CHECK_EQ_I64(test, kit.exit_info.status, 0);
    CHECK_EQ_U64(test, simproc_child_of(&kit.world, SIMPROC_FIRST_PID)->ended_ms, SIMKIT_START_MS + 50u);
}

static void t_a_kill_step_after_the_exit_calls_nothing(ctest_t *test) {
    CHECK(test, simkit_init(&kit, 0u));
    CHECK(test, simproc_program_add(&kit.world, &SEGV));
    CHECK_EQ_I64(test, simkit_start(&kit, "/bin/segv-sim"), PPROC_OK);
    CHECK(test, simkit_run(&kit, 1000u));
    uint32_t logged = kit.world.log_count;
    CHECK_EQ_I64(test, pproc_kill_step(&kit.proc, simkit_now(&kit), 1000u), PPROC_OK);
    CHECK_EQ_U64(test, kit.world.log_count, logged);
}

static void t_signals_reach_only_live_children(ctest_t *test) {
    const pproc_sys_t *table = simproc_table();
    CHECK(test, simkit_init(&kit, 0u));
    CHECK_EQ_I64(test, table->kill(&kit.world, -SIMPROC_FIRST_PID, 0), -ESRCH);
    CHECK(test, simproc_program_add(&kit.world, &SEGV));
    CHECK_EQ_I64(test, simkit_start(&kit, "/bin/segv-sim"), PPROC_OK);
    CHECK_EQ_I64(test, table->kill(&kit.world, -SIMPROC_FIRST_PID, 0), 0);
    CHECK(test, simkit_run(&kit, 1000u));
    CHECK_EQ_I64(test, table->kill(&kit.world, -SIMPROC_FIRST_PID, 0), -ESRCH);
    CHECK_EQ_I64(test, table->kill(&kit.world, SIMPROC_FIRST_PID, SIGKILL), -ESRCH);
}

CTEST_SUITE("simproc_kill",
    {"a_hanging_child_runs_until_killed", t_a_hanging_child_runs_until_killed},
    {"a_child_that_ignores_sigterm_gets_sigkill_after_the_grace",
     t_a_child_that_ignores_sigterm_gets_sigkill_after_the_grace},
    {"a_script_that_dies_by_a_signal_reports_it", t_a_script_that_dies_by_a_signal_reports_it},
    {"a_kill_step_after_the_exit_calls_nothing", t_a_kill_step_after_the_exit_calls_nothing},
    {"signals_reach_only_live_children", t_signals_reach_only_live_children})
