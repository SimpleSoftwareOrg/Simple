#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/sim/simproc/tests/simkit.h"

static simkit kit;

static const simproc_chunk ECHO_CHUNKS[] = {{0u, "hello\n", 6u, PPROC_STDOUT}};

static const simproc_program ECHO = {.path = "/bin/echo-sim", .chunks = ECHO_CHUNKS, .chunk_count = 1u,
                                     .end = SIMPROC_EXITS, .user_us = 1500u, .system_us = 2500u,
                                     .rss_bytes = 4096u};

static const simproc_chunk TIMED_CHUNKS[] = {
    {0u, "a", 1u, PPROC_STDOUT}, {100u, "b", 1u, PPROC_STDERR}, {250u, "c", 1u, PPROC_STDOUT}};

static const simproc_program TIMED = {.path = "/bin/timed-sim", .chunks = TIMED_CHUNKS, .chunk_count = 3u,
                                      .end = SIMPROC_EXITS, .code = 3, .end_ms = 300u};

static const simproc_program REFUSED = {.path = "/bin/refused-sim", .exec_error = EACCES};

static void t_a_scripted_program_prints_and_exits(ctest_t *test) {
    CHECK(test, simkit_init(&kit, 0u));
    CHECK(test, simproc_program_add(&kit.world, &ECHO));
    CHECK_EQ_I64(test, simkit_start(&kit, "/bin/echo-sim"), PPROC_OK);
    CHECK_EQ_I64(test, pproc_pid(&kit.proc), SIMPROC_FIRST_PID);
    CHECK(test, simkit_run(&kit, 1000u));
    CHECK_EQ_MEM(test, kit.out, kit.out_len, "hello\n", 6u);
    CHECK_EQ_U64(test, kit.err_len, 0u);
    CHECK_EQ_I64(test, kit.exit_info.status, 0);
    CHECK_EQ_I64(test, kit.exit_info.signal_number, 0);
    CHECK_EQ_U64(test, kit.exit_info.user_time_us, 1500u);
    CHECK_EQ_U64(test, kit.exit_info.system_time_us, 2500u);
    CHECK_EQ_U64(test, kit.exit_info.max_rss_bytes, 4096u);
    CHECK_EQ_I64(test, pproc_close(&kit.proc), PPROC_OK);
    CHECK_EQ_U64(test, simproc_open_fds(&kit.world), 0u);
    CHECK_EQ_U64(test, simproc_starts(&kit.world, "/bin/echo-sim"), 1u);
}

static void t_timed_chunks_arrive_at_their_times(ctest_t *test) {
    pproc_exit_t exit_info;
    CHECK(test, simkit_init(&kit, 0u));
    CHECK(test, simproc_program_add(&kit.world, &TIMED));
    CHECK_EQ_I64(test, simkit_start(&kit, "/bin/timed-sim"), PPROC_OK);
    simkit_drain(&kit);
    CHECK_EQ_MEM(test, kit.out, kit.out_len, "a", 1u);
    CHECK_EQ_U64(test, kit.err_len, 0u);
    simkit_advance(&kit, 99u);
    simkit_drain(&kit);
    CHECK_EQ_U64(test, kit.err_len, 0u);
    simkit_advance(&kit, 1u);
    simkit_drain(&kit);
    CHECK_EQ_MEM(test, kit.err, kit.err_len, "b", 1u);
    simkit_advance(&kit, 150u);
    simkit_drain(&kit);
    CHECK_EQ_MEM(test, kit.out, kit.out_len, "ac", 2u);
    simkit_advance(&kit, 49u);
    CHECK_EQ_I64(test, pproc_poll_exit(&kit.proc, &exit_info), PPROC_AGAIN);
    simkit_advance(&kit, 1u);
    CHECK_EQ_I64(test, pproc_poll_exit(&kit.proc, &exit_info), PPROC_OK);
    CHECK_EQ_I64(test, exit_info.status, 3);
    CHECK_EQ_U64(test, simproc_child_of(&kit.world, SIMPROC_FIRST_PID)->ended_ms, SIMKIT_START_MS + 300u);
}

static void t_an_unknown_program_fails_to_start_with_enoent(ctest_t *test) {
    CHECK(test, simkit_init(&kit, 0u));
    CHECK_EQ_I64(test, simkit_start(&kit, "/bin/missing-sim"), PPROC_ERR);
    CHECK_EQ_I64(test, pproc_error(&kit.proc), ENOENT);
    CHECK_EQ_U64(test, simproc_open_fds(&kit.world), 0u);
    const simproc_child *child = simproc_child_of(&kit.world, SIMPROC_FIRST_PID);
    CHECK(test, child != NULL);
    if (child == NULL) {
        return;
    }
    CHECK_EQ_U64(test, child->state, SIMPROC_REAPED);
    CHECK_EQ_I64(test, child->status, SIMPROC_EXEC_FAILED);
    CHECK_EQ_U64(test, simproc_starts(&kit.world, "/bin/missing-sim"), 0u);
}

static void t_an_exec_error_counts_the_start_and_fails(ctest_t *test) {
    CHECK(test, simkit_init(&kit, 0u));
    CHECK(test, simproc_program_add(&kit.world, &REFUSED));
    CHECK_EQ_I64(test, simkit_start(&kit, "/bin/refused-sim"), PPROC_ERR);
    CHECK_EQ_I64(test, pproc_error(&kit.proc), EACCES);
    CHECK_EQ_U64(test, simproc_starts(&kit.world, "/bin/refused-sim"), 1u);
    CHECK_EQ_U64(test, simproc_open_fds(&kit.world), 0u);
}

static void t_argv_environment_and_limits_reach_the_child(ctest_t *test) {
    static const char ARGS[] = "program\0one";
    static const char ENVIRONMENT[] = "SIMPLE_PROC_TAG=test";
    CHECK(test, simkit_init(&kit, 0u));
    CHECK(test, simproc_program_add(&kit.world, &ECHO));
    pproc_limits_t limits = {1048576u, 2500u, 7u};
    CHECK_EQ_I64(test, simkit_start_with(&kit, "/bin/echo-sim", limits), PPROC_OK);
    const simproc_child *child = simproc_child_of(&kit.world, SIMPROC_FIRST_PID);
    CHECK(test, child != NULL);
    if (child == NULL) {
        return;
    }
    CHECK_EQ_U64(test, child->arg_count, 2u);
    CHECK_EQ_MEM(test, child->args, child->args_len, ARGS, sizeof ARGS);
    CHECK_EQ_U64(test, child->env_count, 1u);
    CHECK_EQ_MEM(test, child->env, child->env_len, ENVIRONMENT, sizeof ENVIRONMENT);
    CHECK_EQ_U64(test, child->limits.memory_bytes, 1048576u);
    CHECK_EQ_U64(test, child->limits.cpu_ms, 3000u);
    CHECK_EQ_U64(test, child->limits.process_count, 7u);
    CHECK(test, child->deathsig);
    CHECK_EQ_I64(test, child->cwd_fd, SIMKIT_CWD_FD);
}

static void t_the_child_has_a_pidfd_and_two_pipes_open(ctest_t *test) {
    CHECK(test, simkit_init(&kit, 0u));
    CHECK(test, simproc_program_add(&kit.world, &TIMED));
    CHECK_EQ_I64(test, simkit_start(&kit, "/bin/timed-sim"), PPROC_OK);
    CHECK_EQ_U64(test, simproc_open_fds(&kit.world), 3u);
    CHECK(test, simkit_run(&kit, 1000u));
    CHECK_EQ_I64(test, pproc_close(&kit.proc), PPROC_OK);
    CHECK_EQ_U64(test, simproc_open_fds(&kit.world), 0u);
}

static void t_a_world_without_pidfd_still_reports_the_exit(ctest_t *test) {
    CHECK(test, simkit_init(&kit, 0u));
    kit.world.no_pidfd = true;
    CHECK(test, simproc_program_add(&kit.world, &TIMED));
    CHECK_EQ_I64(test, simkit_start(&kit, "/bin/timed-sim"), PPROC_OK);
    CHECK_EQ_U64(test, simproc_open_fds(&kit.world), 2u);
    CHECK(test, simkit_run(&kit, 1000u));
    CHECK_EQ_I64(test, kit.exit_info.status, 3);
    CHECK_EQ_MEM(test, kit.out, kit.out_len, "ac", 2u);
    CHECK_EQ_MEM(test, kit.err, kit.err_len, "b", 1u);
}

static void t_a_word_chooses_the_program(ctest_t *test) {
    simproc_program special = ECHO;
    simproc_program plain = TIMED;
    special.word = "on";
    plain.path = ECHO.path;
    CHECK(test, simkit_init(&kit, 0u));
    CHECK(test, simproc_program_add(&kit.world, &special));
    CHECK(test, simproc_program_add(&kit.world, &plain));
    CHECK(test, !simproc_program_add(&kit.world, &special));
    CHECK_EQ_I64(test, simkit_start(&kit, ECHO.path), PPROC_OK);
    CHECK(test, simkit_run(&kit, 1000u));
    CHECK_EQ_MEM(test, kit.out, kit.out_len, "hello\n", 6u);
    CHECK_EQ_U64(test, simproc_starts(&kit.world, ECHO.path), 1u);
    CHECK_EQ_U64(test, simproc_starts_with(&kit.world, ECHO.path, special.word), 1u);
    CHECK_EQ_U64(test, simproc_starts_with(&kit.world, ECHO.path, NULL), 0u);
}

CTEST_SUITE("simproc_start",
    {"a_word_chooses_the_program", t_a_word_chooses_the_program},
    {"a_scripted_program_prints_and_exits", t_a_scripted_program_prints_and_exits},
    {"timed_chunks_arrive_at_their_times", t_timed_chunks_arrive_at_their_times},
    {"an_unknown_program_fails_to_start_with_enoent", t_an_unknown_program_fails_to_start_with_enoent},
    {"an_exec_error_counts_the_start_and_fails", t_an_exec_error_counts_the_start_and_fails},
    {"argv_environment_and_limits_reach_the_child", t_argv_environment_and_limits_reach_the_child},
    {"the_child_has_a_pidfd_and_two_pipes_open", t_the_child_has_a_pidfd_and_two_pipes_open},
    {"a_world_without_pidfd_still_reports_the_exit", t_a_world_without_pidfd_still_reports_the_exit})
