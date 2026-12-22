#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/simproc/tests/simkit.h"

enum { BIG_BYTES = 40000 };

static simkit kit;
static unsigned char forty_x[BIG_BYTES];
static unsigned char forty_y[BIG_BYTES];

static const simproc_chunk ECHO_CHUNKS[] = {{0u, "hello\n", 6u, PPROC_STDOUT}};

static const simproc_program ECHO = {.path = "/bin/echo-sim", .chunks = ECHO_CHUNKS, .chunk_count = 1u,
                                     .end = SIMPROC_EXITS};

static const simproc_program HELD = {.path = "/bin/held-sim", .chunks = ECHO_CHUNKS, .chunk_count = 1u,
                                     .end = SIMPROC_EXITS, .hold_ms = 500u};

static const simproc_chunk BIG_CHUNKS[] = {{0u, forty_x, BIG_BYTES, PPROC_STDOUT},
                                           {0u, forty_y, BIG_BYTES, PPROC_STDOUT}};

static const simproc_program BIG = {.path = "/bin/big-sim", .chunks = BIG_CHUNKS, .chunk_count = 2u,
                                    .end = SIMPROC_EXITS};

static void start_armed(ctest_t *test, simproc_fault fault) {
    CHECK(test, simkit_init(&kit, 0u));
    CHECK(test, simproc_program_add(&kit.world, &ECHO));
    simproc_fault_arm(&kit.world, &fault);
}

static void t_a_failed_fork_fails_the_start_once(ctest_t *test) {
    start_armed(test, (simproc_fault){SIMPROC_CALL_FORK, 0u, EAGAIN});
    CHECK_EQ_I64(test, simkit_start(&kit, "/bin/echo-sim"), PPROC_ERR);
    CHECK_EQ_I64(test, pproc_error(&kit.proc), EAGAIN);
    CHECK_EQ_U64(test, simproc_open_fds(&kit.world), 0u);
    CHECK_EQ_I64(test, simkit_start(&kit, "/bin/echo-sim"), PPROC_OK);
    CHECK(test, simkit_run(&kit, 1000u));
    CHECK_EQ_MEM(test, kit.out, kit.out_len, "hello\n", 6u);
}

static void t_a_failed_third_pipe_fails_the_start(ctest_t *test) {
    start_armed(test, (simproc_fault){SIMPROC_CALL_PIPE2, 2u, EMFILE});
    CHECK_EQ_I64(test, simkit_start(&kit, "/bin/echo-sim"), PPROC_ERR);
    CHECK_EQ_I64(test, pproc_error(&kit.proc), EMFILE);
    CHECK_EQ_U64(test, simproc_open_fds(&kit.world), 0u);
    CHECK_EQ_U64(test, simproc_starts(&kit.world, "/bin/echo-sim"), 0u);
}

static void t_a_failed_exec_reports_its_errno(ctest_t *test) {
    start_armed(test, (simproc_fault){SIMPROC_CALL_EXECVE, 0u, ENOEXEC});
    CHECK_EQ_I64(test, simkit_start(&kit, "/bin/echo-sim"), PPROC_ERR);
    CHECK_EQ_I64(test, pproc_error(&kit.proc), ENOEXEC);
    CHECK_EQ_U64(test, simproc_starts(&kit.world, "/bin/echo-sim"), 0u);
    CHECK_EQ_U64(test, simproc_open_fds(&kit.world), 0u);
}

static void t_a_failed_read_is_an_error_of_that_read_only(ctest_t *test) {
    unsigned char bytes[16];
    size_t got = 0;
    pproc_buffer_t buffer = {bytes, sizeof bytes};
    start_armed(test, (simproc_fault){SIMPROC_CALL_NONE, 0u, 0});
    CHECK_EQ_I64(test, simkit_start(&kit, "/bin/echo-sim"), PPROC_OK);
    simproc_fault_arm(&kit.world, &(simproc_fault){SIMPROC_CALL_READ, 0u, EIO});
    CHECK_EQ_I64(test, pproc_read(&kit.proc, PPROC_STDOUT, buffer, &got), PPROC_ERR);
    CHECK_EQ_I64(test, pproc_error(&kit.proc), EIO);
    CHECK_EQ_I64(test, pproc_read(&kit.proc, PPROC_STDOUT, buffer, &got), PPROC_OK);
    CHECK_EQ_MEM(test, bytes, got, "hello\n", 6u);
}

static void t_a_full_pipe_holds_the_child_until_it_is_read(ctest_t *test) {
    pproc_exit_t exit_info;
    memset(forty_x, 'x', sizeof forty_x);
    memset(forty_y, 'y', sizeof forty_y);
    CHECK(test, simkit_init(&kit, 0u));
    CHECK(test, simproc_program_add(&kit.world, &BIG));
    CHECK_EQ_I64(test, simkit_start(&kit, "/bin/big-sim"), PPROC_OK);
    simkit_advance(&kit, 1000u);
    CHECK_EQ_I64(test, pproc_poll_exit(&kit.proc, &exit_info), PPROC_AGAIN);
    CHECK_EQ_U64(test, simproc_child_of(&kit.world, SIMPROC_FIRST_PID)->written, 1u);
    CHECK(test, simkit_run(&kit, 1000u));
    CHECK_EQ_U64(test, kit.out_len, 2u * BIG_BYTES);
    CHECK_EQ_U64(test, kit.out[0], 'x');
    CHECK_EQ_U64(test, kit.out[2u * BIG_BYTES - 1u], 'y');
    CHECK_EQ_I64(test, kit.exit_info.status, 0);
}

static void t_a_grandchild_holds_the_pipes_after_the_exit(ctest_t *test) {
    unsigned char bytes[16];
    size_t got = 0;
    pproc_exit_t exit_info;
    pproc_buffer_t buffer = {bytes, sizeof bytes};
    CHECK(test, simkit_init(&kit, 0u));
    CHECK(test, simproc_program_add(&kit.world, &HELD));
    CHECK_EQ_I64(test, simkit_start(&kit, "/bin/held-sim"), PPROC_OK);
    CHECK_EQ_I64(test, pproc_poll_exit(&kit.proc, &exit_info), PPROC_OK);
    CHECK_EQ_I64(test, pproc_read(&kit.proc, PPROC_STDOUT, buffer, &got), PPROC_OK);
    CHECK_EQ_U64(test, got, 6u);
    CHECK_EQ_I64(test, pproc_read(&kit.proc, PPROC_STDOUT, buffer, &got), PPROC_AGAIN);
    simkit_advance(&kit, 499u);
    CHECK_EQ_I64(test, pproc_read(&kit.proc, PPROC_STDOUT, buffer, &got), PPROC_AGAIN);
    simkit_advance(&kit, 1u);
    CHECK_EQ_I64(test, pproc_read(&kit.proc, PPROC_STDOUT, buffer, &got), PPROC_OK);
    CHECK_EQ_U64(test, got, 0u);
}

CTEST_SUITE("simproc_fault",
    {"a_failed_fork_fails_the_start_once", t_a_failed_fork_fails_the_start_once},
    {"a_failed_third_pipe_fails_the_start", t_a_failed_third_pipe_fails_the_start},
    {"a_failed_exec_reports_its_errno", t_a_failed_exec_reports_its_errno},
    {"a_failed_read_is_an_error_of_that_read_only", t_a_failed_read_is_an_error_of_that_read_only},
    {"a_full_pipe_holds_the_child_until_it_is_read", t_a_full_pipe_holds_the_child_until_it_is_read},
    {"a_grandchild_holds_the_pipes_after_the_exit", t_a_grandchild_holds_the_pipes_after_the_exit})
