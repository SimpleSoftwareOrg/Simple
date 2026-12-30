#include <asm/fcntl.h>
#include <errno.h>
#include <signal.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/io/posix_proc/posix_proc.h"
#include "lib/io/posix_proc/tests/kit.h"

static void spec_input(pproc_start_t *spec) {
    static char *const words[] = {"cat", NULL};
    static char *const environment[] = {"SIMPLE_PROC_TEST=1", NULL};
    *spec = (pproc_start_t){"/bin/cat", words, environment, 3, {0u, 0u, 0u}};
}

static void init_input_kit(ctest_t *test, pproc_t *proc) {
    pproc_kit_reset();
    CHECK(test, pproc_init(proc, &pproc_kit_sys, pproc_kit_token_ptr()));
}

static void pending_input(ctest_t *test, pproc_t *proc) {
    init_input_kit(test, proc);
    pproc_start_t spec;
    spec_input(&spec);
    CHECK_EQ_I64(test, pproc_start_with_input(proc, &spec), PPROC_OK);
}

static void running_input(ctest_t *test, pproc_t *proc) {
    pending_input(test, proc);
    CHECK_EQ_I64(test, pproc_start_poll(proc), PPROC_OK);
    pproc_kit_state()->event_count = 0;
}

static void set_script_one(int kind, int64_t value) { pproc_kit_set(kind, &value, 1u); }

static int64_t too_long_write(void *ctx, int32_t descriptor, const void *buffer, size_t length) {
    (void)ctx;
    (void)descriptor;
    (void)buffer;
    return (int64_t)(length + 1u);
}

static void check_closed_list(ctest_t *test, const int64_t *expected, size_t expected_count) {
    int64_t closed[12] = {0};
    size_t count = pproc_kit_closed(closed, 12u);
    CHECK_EQ_U64(test, count, expected_count);
    for (size_t index = 0; index < expected_count && index < count; index++) {
        CHECK_EQ_I64(test, closed[index], expected[index]);
    }
}

static void t_the_input_is_a_fourth_pipe(ctest_t *test) {
    pproc_t proc;
    pending_input(test, &proc);
    static const int KINDS[] = {K_GETPID, K_PIPE2, K_PIPE2, K_PIPE2, K_PIPE2, K_FORK, K_CLOSE, K_CLOSE,
                                K_CLOSE, K_CLOSE, K_SETPGID, K_FCNTL, K_FCNTL, K_FCNTL, K_FCNTL,
                                K_PIDFD_OPEN};
    CHECK(test, pproc_kit_matches(KINDS, sizeof KINDS / sizeof KINDS[0]));
    kit_state_t *state = pproc_kit_state();
    CHECK_EQ_I64(test, state->events[4].first, 16);
    CHECK_EQ_I64(test, state->events[4].third, O_CLOEXEC);
    CHECK_EQ_I64(test, state->events[6].first, 11);
    CHECK_EQ_I64(test, state->events[7].first, 13);
    CHECK_EQ_I64(test, state->events[8].first, 15);
    CHECK_EQ_I64(test, state->events[9].first, 16);
    CHECK_EQ_I64(test, state->events[14].first, 17);
    CHECK_EQ_I64(test, state->events[14].third, O_NONBLOCK);
    CHECK_EQ_I64(test, proc.in_fd, 17);
}

static void t_the_child_gets_the_pipe_and_no_null_device(ctest_t *test) {
    pproc_t proc;
    pproc_start_t spec;
    init_input_kit(test, &proc);
    spec_input(&spec);
    set_script_one(K_FORK, 0);
    CHECK_EQ_I64(test, pproc_start_with_input(&proc, &spec), PPROC_ERR);
    CHECK_EQ_U64(test, pproc_kit_count(K_OPEN), 0u);
    kit_state_t *state = pproc_kit_state();
    size_t dup_index = pproc_kit_nth(K_DUP2, 0);
    CHECK_EQ_I64(test, state->events[dup_index].first, 16);
    CHECK_EQ_I64(test, state->events[dup_index].second, 0);
    CHECK_EQ_I64(test, state->events[dup_index + 1u].first, 11);
    CHECK_EQ_I64(test, state->events[dup_index + 1u].second, 1);
    CHECK_EQ_I64(test, state->events[dup_index + 2u].first, 13);
    CHECK_EQ_I64(test, state->events[dup_index + 2u].second, 2);
    size_t range_index = pproc_kit_nth(K_CLOSE_RANGE, 0);
    CHECK_EQ_I64(test, state->events[range_index].first, 3);
    CHECK_EQ_I64(test, state->events[range_index].second, 14);
    CHECK_EQ_I64(test, state->events[range_index + 1u].first, 16);
    CHECK_EQ_I64(test, state->events[range_index + 1u].second, (int64_t)UINT32_MAX);
    init_input_kit(test, &proc);
    set_script_one(K_FORK, 0);
    set_script_one(K_DUP2, -EPERM);
    CHECK_EQ_I64(test, pproc_start_with_input(&proc, &spec), PPROC_ERR);
    size_t write_index = pproc_kit_nth(K_WRITE, 0);
    CHECK_EQ_I64(test, pproc_kit_state()->events[write_index].first, 15);
    CHECK_EQ_I64(test, pproc_kit_state()->events[write_index].third, EPERM);
}

static void check_failed_pipe(ctest_t *test) {
    pproc_t proc;
    pproc_start_t spec;
    init_input_kit(test, &proc);
    spec_input(&spec);
    int64_t pipes[4] = {0, 0, 0, -EMFILE};
    pproc_kit_set(K_PIPE2, pipes, 4u);
    CHECK_EQ_I64(test, pproc_start_with_input(&proc, &spec), PPROC_ERR);
    CHECK_EQ_I64(test, pproc_error(&proc), EMFILE);
    CHECK_EQ_I64(test, pproc_pid(&proc), -1);
    CHECK_EQ_I64(test, proc.in_fd, -1);
    CHECK_EQ_U64(test, pproc_kit_count(K_FORK), 0u);
    static const int64_t EXPECTED[] = {10, 11, 12, 13, 14, 15};
    check_closed_list(test, EXPECTED, 6u);
}

static void check_failed_fork(ctest_t *test) {
    pproc_t proc;
    pproc_start_t spec;
    init_input_kit(test, &proc);
    spec_input(&spec);
    set_script_one(K_FORK, -EAGAIN);
    CHECK_EQ_I64(test, pproc_start_with_input(&proc, &spec), PPROC_ERR);
    CHECK_EQ_I64(test, pproc_error(&proc), EAGAIN);
    CHECK_EQ_I64(test, pproc_pid(&proc), -1);
    CHECK_EQ_I64(test, proc.in_fd, -1);
    static const int64_t EXPECTED[] = {10, 11, 12, 13, 14, 15, 16, 17};
    check_closed_list(test, EXPECTED, 8u);
}

static void check_failed_fcntl(ctest_t *test) {
    pproc_t proc;
    pproc_start_t spec;
    init_input_kit(test, &proc);
    spec_input(&spec);
    int64_t fcntls[4] = {0, 0, 0, -EBADF};
    pproc_kit_set(K_FCNTL, fcntls, 4u);
    CHECK_EQ_I64(test, pproc_start_with_input(&proc, &spec), PPROC_ERR);
    CHECK_EQ_I64(test, pproc_error(&proc), EBADF);
    CHECK_EQ_I64(test, pproc_pid(&proc), -1);
    CHECK_EQ_I64(test, proc.in_fd, -1);
    static const int64_t EXPECTED[] = {11, 13, 15, 16, 10, 12, 14, 17};
    check_closed_list(test, EXPECTED, 8u);
    CHECK_EQ_U64(test, pproc_kit_count(K_KILL), 1u);
    size_t kill_index = pproc_kit_nth(K_KILL, 0);
    CHECK_EQ_I64(test, pproc_kit_state()->events[kill_index].first, K_CHILD_PID);
    CHECK_EQ_I64(test, pproc_kit_state()->events[kill_index].second, SIGKILL);
    CHECK_EQ_U64(test, pproc_kit_count(K_WAIT4), 1u);
}

static void t_a_failed_call_of_the_start_leaves_nothing_open(ctest_t *test) {
    check_failed_pipe(test);
    check_failed_fork(test);
    check_failed_fcntl(test);
}

static void t_a_program_that_was_not_found_closes_the_input(ctest_t *test) {
    pproc_t proc;
    pending_input(test, &proc);
    int64_t reported = ENOENT;
    pproc_kit_set_read_data(&reported, sizeof reported);
    set_script_one(K_READ, sizeof reported);
    pproc_kit_state()->event_count = 0;
    CHECK_EQ_I64(test, pproc_start_poll(&proc), PPROC_ERR);
    CHECK_EQ_I64(test, pproc_error(&proc), ENOENT);
    CHECK_EQ_I64(test, proc.in_fd, -1);
    static const int64_t EXPECTED[] = {10, 12, 14, 17, 30};
    check_closed_list(test, EXPECTED, 5u);
}

static void t_a_piece_is_one_write(ctest_t *test) {
    pproc_t proc;
    running_input(test, &proc);
    size_t written = 0;
    CHECK_EQ_I64(test, pproc_write(&proc, (pproc_piece_t){"hello", 5u}, &written), PPROC_OK);
    CHECK_EQ_U64(test, written, 5u);
    kit_state_t *state = pproc_kit_state();
    CHECK_EQ_U64(test, state->event_count, 1u);
    CHECK_EQ_I64(test, state->events[0].kind, K_WRITE);
    CHECK_EQ_I64(test, state->events[0].first, 17);
    CHECK_EQ_I64(test, state->events[0].second, 5);
    set_script_one(K_WRITE, 3);
    CHECK_EQ_I64(test, pproc_write(&proc, (pproc_piece_t){"hello", 5u}, &written), PPROC_OK);
    CHECK_EQ_U64(test, written, 3u);
}

static void t_a_full_pipe_is_again(ctest_t *test) {
    static const int ERRORS[] = {EAGAIN, EWOULDBLOCK, EINTR};
    for (size_t index = 0; index < sizeof ERRORS / sizeof ERRORS[0]; index++) {
        pproc_t proc;
        running_input(test, &proc);
        set_script_one(K_WRITE, -ERRORS[index]);
        size_t written = 99u;
        CHECK_EQ_I64(test, pproc_write(&proc, (pproc_piece_t){"hello", 5u}, &written), PPROC_AGAIN);
        CHECK_EQ_U64(test, written, 99u);
        CHECK_EQ_I64(test, proc.in_fd, 17);
        CHECK_EQ_I64(test, pproc_error(&proc), 0);
    }
}

static void t_a_program_that_reads_no_more_closes_the_input(ctest_t *test) {
    pproc_t proc;
    running_input(test, &proc);
    set_script_one(K_WRITE, -EPIPE);
    size_t written = 99u;
    CHECK_EQ_I64(test, pproc_write(&proc, (pproc_piece_t){"hello", 5u}, &written), PPROC_ERR);
    CHECK_EQ_I64(test, pproc_error(&proc), EPIPE);
    CHECK_EQ_I64(test, proc.in_fd, -1);
    CHECK_EQ_U64(test, written, 99u);
    kit_state_t *state = pproc_kit_state();
    CHECK_EQ_U64(test, state->event_count, 2u);
    CHECK_EQ_I64(test, state->events[0].kind, K_WRITE);
    CHECK_EQ_I64(test, state->events[1].kind, K_CLOSE);
    CHECK_EQ_I64(test, state->events[1].first, 17);
    CHECK_EQ_I64(test, pproc_write(&proc, (pproc_piece_t){"hello", 5u}, &written), PPROC_ARG);
    CHECK_EQ_U64(test, state->event_count, 2u);
    set_script_one(K_WAITID, 1);
    pproc_exit_t exit_info = {0};
    CHECK_EQ_I64(test, pproc_poll_exit(&proc, &exit_info), PPROC_OK);
    CHECK_EQ_I64(test, exit_info.status, 0);
}

static void check_write_too_long(ctest_t *test) {
    static pproc_sys_t table;
    table = pproc_kit_sys;
    table.write = too_long_write;
    pproc_t wide;
    pproc_kit_reset();
    CHECK(test, pproc_init(&wide, &table, pproc_kit_token_ptr()));
    pproc_start_t spec;
    spec_input(&spec);
    CHECK_EQ_I64(test, pproc_start_with_input(&wide, &spec), PPROC_OK);
    CHECK_EQ_I64(test, pproc_start_poll(&wide), PPROC_OK);
    size_t written = 99u;
    CHECK_EQ_I64(test, pproc_write(&wide, (pproc_piece_t){"hello", 5u}, &written), PPROC_ERR);
    CHECK_EQ_I64(test, pproc_error(&wide), EIO);
    CHECK_EQ_I64(test, wide.in_fd, 17);
    CHECK_EQ_U64(test, written, 99u);
}

static void t_another_error_leaves_the_input_open(ctest_t *test) {
    pproc_t proc;
    running_input(test, &proc);
    set_script_one(K_WRITE, -EIO);
    size_t written = 99u;
    CHECK_EQ_I64(test, pproc_write(&proc, (pproc_piece_t){"hello", 5u}, &written), PPROC_ERR);
    CHECK_EQ_I64(test, pproc_error(&proc), EIO);
    CHECK_EQ_I64(test, proc.in_fd, 17);
    CHECK_EQ_U64(test, written, 99u);
    check_write_too_long(test);
}

static void t_the_end_of_the_input_is_told_once(ctest_t *test) {
    pproc_t proc;
    running_input(test, &proc);
    CHECK_EQ_I64(test, pproc_end_input(&proc), PPROC_OK);
    CHECK_EQ_U64(test, pproc_kit_state()->event_count, 1u);
    CHECK_EQ_I64(test, pproc_kit_state()->events[0].kind, K_CLOSE);
    CHECK_EQ_I64(test, pproc_kit_state()->events[0].first, 17);
    CHECK_EQ_I64(test, pproc_end_input(&proc), PPROC_ARG);
    size_t written = 0;
    CHECK_EQ_I64(test, pproc_write(&proc, (pproc_piece_t){"hello", 5u}, &written), PPROC_ARG);
    CHECK_EQ_U64(test, pproc_kit_state()->event_count, 1u);
}

static void t_a_run_without_input_takes_no_piece(ctest_t *test) {
    pproc_t proc;
    pproc_start_t spec;
    init_input_kit(test, &proc);
    spec_input(&spec);
    CHECK_EQ_I64(test, pproc_start(&proc, &spec), PPROC_OK);
    CHECK_EQ_I64(test, pproc_start_poll(&proc), PPROC_OK);
    pproc_kit_state()->event_count = 0;
    CHECK_EQ_I64(test, proc.in_fd, -1);
    size_t written = 0;
    CHECK_EQ_I64(test, pproc_write(&proc, (pproc_piece_t){"hello", 5u}, &written), PPROC_ARG);
    CHECK_EQ_I64(test, pproc_end_input(&proc), PPROC_ARG);
    CHECK_EQ_U64(test, pproc_kit_state()->event_count, 0u);
}

static void t_bad_pieces_make_no_call(ctest_t *test) {
    pproc_t proc;
    running_input(test, &proc);
    size_t written = 0;
    CHECK_EQ_I64(test, pproc_write(NULL, (pproc_piece_t){"hello", 5u}, &written), PPROC_ARG);
    CHECK_EQ_I64(test, pproc_write(&proc, (pproc_piece_t){NULL, 5u}, &written), PPROC_ARG);
    CHECK_EQ_I64(test, pproc_write(&proc, (pproc_piece_t){"hello", 0u}, &written), PPROC_ARG);
    CHECK_EQ_I64(test, pproc_write(&proc, (pproc_piece_t){"hello", 5u}, NULL), PPROC_ARG);
    CHECK_EQ_I64(test, pproc_end_input(NULL), PPROC_ARG);
    pproc_t idle;
    CHECK(test, pproc_init(&idle, &pproc_kit_sys, pproc_kit_token_ptr()));
    CHECK_EQ_I64(test, pproc_write(&idle, (pproc_piece_t){"hello", 5u}, &written), PPROC_ARG);
    CHECK_EQ_I64(test, pproc_end_input(&idle), PPROC_ARG);
    pproc_start_t spec;
    spec_input(&spec);
    CHECK_EQ_I64(test, pproc_start_with_input(&proc, &spec), PPROC_ARG);
    spec.program = "relative/cat";
    CHECK_EQ_I64(test, pproc_start_with_input(&idle, &spec), PPROC_ARG);
    CHECK_EQ_U64(test, pproc_kit_state()->event_count, 0u);
}

static void t_a_piece_may_come_before_the_start_is_known(ctest_t *test) {
    pproc_t proc;
    pending_input(test, &proc);
    size_t written = 0;
    CHECK_EQ_I64(test, pproc_write(&proc, (pproc_piece_t){"hello", 5u}, &written), PPROC_OK);
    CHECK_EQ_U64(test, written, 5u);
    CHECK_EQ_I64(test, proc.error_fd, 14);
}

static void t_closing_the_run_closes_an_open_input(ctest_t *test) {
    pproc_t proc;
    running_input(test, &proc);
    set_script_one(K_WAITID, 1);
    pproc_exit_t exit_info = {0};
    CHECK_EQ_I64(test, pproc_poll_exit(&proc, &exit_info), PPROC_OK);
    pproc_kit_state()->event_count = 0;
    CHECK_EQ_I64(test, pproc_close(&proc), PPROC_OK);
    static const int64_t EXPECTED[] = {10, 12, 17, 30};
    check_closed_list(test, EXPECTED, 4u);
}

CTEST_SUITE("posix_proc_input",
    {"the_input_is_a_fourth_pipe", t_the_input_is_a_fourth_pipe},
    {"the_child_gets_the_pipe_and_no_null_device", t_the_child_gets_the_pipe_and_no_null_device},
    {"a_failed_call_of_the_start_leaves_nothing_open", t_a_failed_call_of_the_start_leaves_nothing_open},
    {"a_program_that_was_not_found_closes_the_input", t_a_program_that_was_not_found_closes_the_input},
    {"a_piece_is_one_write", t_a_piece_is_one_write},
    {"a_full_pipe_is_again", t_a_full_pipe_is_again},
    {"a_program_that_reads_no_more_closes_the_input", t_a_program_that_reads_no_more_closes_the_input},
    {"another_error_leaves_the_input_open", t_another_error_leaves_the_input_open},
    {"the_end_of_the_input_is_told_once", t_the_end_of_the_input_is_told_once},
    {"a_run_without_input_takes_no_piece", t_a_run_without_input_takes_no_piece},
    {"bad_pieces_make_no_call", t_bad_pieces_make_no_call},
    {"a_piece_may_come_before_the_start_is_known", t_a_piece_may_come_before_the_start_is_known},
    {"closing_the_run_closes_an_open_input", t_closing_the_run_closes_an_open_input})
