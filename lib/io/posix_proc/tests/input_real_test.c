#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "lib/io/posix_proc/os/tests/signal_kit.h"
#include "lib/io/posix_proc/posix_proc.h"

enum {
    INPUT_DATA_BYTES = 1048576,
    INPUT_PIECE_BYTES = 65536,
    INPUT_SLOW_BYTES = 1000,
    INPUT_SMALL_BYTES = 256,
    INPUT_ROUNDS = 20000,
    INPUT_TIMEOUTS = 8
};

typedef struct input_run_t {
    pproc_t proc;
    const unsigned char *source;
    size_t source_len;
    size_t sent;
    size_t out_len;
    size_t err_len;
    size_t read_limit;
    bool input_done;
    bool out_eof;
    bool err_eof;
    bool exited;
    pproc_exit_t exit_info;
} input_run_t;

static unsigned char source_bytes[INPUT_DATA_BYTES];
static unsigned char output_bytes[INPUT_DATA_BYTES + 1u];
static unsigned char error_bytes[INPUT_SMALL_BYTES];
static input_run_t run_data;

static void fill_pattern(void) {
    for (size_t index = 0; index < INPUT_DATA_BYTES; index++) {
        source_bytes[index] = (unsigned char)((index * 31u + index / 251u) & 0xffu);
    }
}

static void reset_run(input_run_t *run, const unsigned char *source, size_t source_len, size_t read_limit) {
    memset(run, 0, sizeof *run);
    run->source = source;
    run->source_len = source_len;
    run->read_limit = read_limit;
}

static pproc_rc_t start_proc(pproc_t *proc, const pproc_start_t *spec, bool with_input) {
    if (!pproc_init_real(proc)) {
        return PPROC_ERR;
    }
    pproc_rc_t result = with_input ? pproc_start_with_input(proc, spec) : pproc_start(proc, spec);
    if (result != PPROC_OK) {
        return result;
    }
    int timeouts = 0;
    while (timeouts < INPUT_TIMEOUTS) {
        result = pproc_start_poll(proc);
        if (result != PPROC_AGAIN) {
            return result;
        }
        struct pollfd descriptor = {proc->error_fd, POLLIN, 0};
        if (poll(&descriptor, 1, 1000) == 0) {
            timeouts++;
        }
    }
    return PPROC_ERR;
}

static bool launch_program(const char *path, char *const words[], bool with_input) {
    static char *const environment[] = {"SIMPLE_PROC_TEST=1", NULL};
    int cwd = open("/", O_RDONLY);
    if (cwd < 0) {
        return false;
    }
    pproc_start_t spec = {path, words, environment, cwd, {0u, 0u, 0u}};
    pproc_rc_t result = start_proc(&run_data.proc, &spec, with_input);
    (void)close(cwd);
    return result == PPROC_OK;
}

static void step_input(ctest_t *test, input_run_t *run) {
    if (run->input_done) {
        return;
    }
    if (run->sent >= run->source_len) {
        CHECK_EQ_I64(test, pproc_end_input(&run->proc), PPROC_OK);
        run->input_done = true;
        return;
    }
    size_t left = run->source_len - run->sent;
    size_t chunk = left < INPUT_PIECE_BYTES ? left : INPUT_PIECE_BYTES;
    size_t written = 0;
    pproc_rc_t result = pproc_write(&run->proc, (pproc_piece_t){run->source + run->sent, chunk}, &written);
    if (result == PPROC_OK) {
        run->sent += written;
    } else if (result != PPROC_AGAIN) {
        CHECK_EQ_I64(test, result, PPROC_OK);
    }
}

static void step_out(ctest_t *test, input_run_t *run) {
    if (run->out_eof) {
        return;
    }
    size_t room = sizeof output_bytes - run->out_len;
    if (run->read_limit > 0u && run->read_limit < room) {
        room = run->read_limit;
    }
    size_t got = 0;
    pproc_buffer_t buffer = {output_bytes + run->out_len, room};
    pproc_rc_t result = pproc_read(&run->proc, PPROC_STDOUT, buffer, &got);
    if (result == PPROC_OK) {
        run->out_len += got;
        run->out_eof = got == 0u;
    } else if (result != PPROC_AGAIN) {
        CHECK_EQ_I64(test, result, PPROC_OK);
    }
}

static void step_err(ctest_t *test, input_run_t *run) {
    if (run->err_eof) {
        return;
    }
    size_t room = sizeof error_bytes - run->err_len;
    size_t got = 0;
    pproc_buffer_t buffer = {error_bytes + run->err_len, room};
    pproc_rc_t result = pproc_read(&run->proc, PPROC_STDERR, buffer, &got);
    if (result == PPROC_OK) {
        run->err_len += got;
        run->err_eof = got == 0u;
    } else if (result != PPROC_AGAIN) {
        CHECK_EQ_I64(test, result, PPROC_OK);
    }
}

static void step_exit(ctest_t *test, input_run_t *run) {
    if (run->exited) {
        return;
    }
    pproc_rc_t result = pproc_poll_exit(&run->proc, &run->exit_info);
    if (result == PPROC_OK) {
        run->exited = true;
    } else if (result != PPROC_AGAIN) {
        CHECK_EQ_I64(test, result, PPROC_OK);
    }
}

static int wait_open(const input_run_t *run) {
    struct pollfd descriptors[4];
    nfds_t count = 0;
    if (!run->input_done && run->proc.in_fd >= 0) {
        descriptors[count++] = (struct pollfd){run->proc.in_fd, POLLOUT, 0};
    }
    if (!run->out_eof && run->proc.out_fd >= 0) {
        descriptors[count++] = (struct pollfd){run->proc.out_fd, POLLIN, 0};
    }
    if (!run->err_eof && run->proc.err_fd >= 0) {
        descriptors[count++] = (struct pollfd){run->proc.err_fd, POLLIN, 0};
    }
    if (!run->exited && run->proc.pidfd >= 0) {
        descriptors[count++] = (struct pollfd){(int)run->proc.pidfd, POLLIN, 0};
    }
    if (count == 0u) {
        return poll(NULL, 0, 1);
    }
    return poll(descriptors, count, 1000);
}

static bool pump_run(ctest_t *test, input_run_t *run) {
    int timeouts = 0;
    for (int rounds = 0; rounds < INPUT_ROUNDS; rounds++) {
        step_input(test, run);
        step_out(test, run);
        step_err(test, run);
        step_exit(test, run);
        if (run->out_eof && run->err_eof && run->exited) {
            return true;
        }
        if (wait_open(run) == 0) {
            timeouts++;
            if (timeouts >= INPUT_TIMEOUTS) {
                return false;
            }
        } else {
            timeouts = 0;
        }
    }
    return false;
}

static void run_cat_case(ctest_t *test, size_t length, size_t read_limit) {
    static char *const words[] = {"cat", NULL};
    reset_run(&run_data, source_bytes, length, read_limit);
    CHECK(test, launch_program("/bin/cat", words, true));
    CHECK(test, pump_run(test, &run_data));
    CHECK_EQ_U64(test, run_data.sent, length);
    CHECK_EQ_U64(test, run_data.out_len, length);
    CHECK(test, length == 0u || memcmp(output_bytes, source_bytes, length) == 0);
    CHECK_EQ_U64(test, run_data.err_len, 0u);
    CHECK_EQ_I64(test, run_data.exit_info.status, 0);
    CHECK_EQ_I64(test, run_data.exit_info.signal_number, 0);
    CHECK_EQ_I64(test, pproc_close(&run_data.proc), PPROC_OK);
}

static void t_a_program_gets_its_input_and_the_end(ctest_t *test) {
    fill_pattern();
    run_cat_case(test, INPUT_DATA_BYTES, 0u);
    run_cat_case(test, INPUT_DATA_BYTES, INPUT_SLOW_BYTES);
    run_cat_case(test, 0u, 0u);
}

static pproc_rc_t write_until_error(ctest_t *test) {
    static char *const words[] = {"false", NULL};
    reset_run(&run_data, source_bytes, INPUT_DATA_BYTES, 0u);
    if (!launch_program("/bin/false", words, true)) {
        CHECK(test, false);
        return PPROC_ARG;
    }
    for (int rounds = 0; rounds < INPUT_ROUNDS; rounds++) {
        size_t written = 0;
        pproc_rc_t result = pproc_write(&run_data.proc, (pproc_piece_t){source_bytes, INPUT_PIECE_BYTES},
                                        &written);
        if (result == PPROC_ERR) {
            return result;
        }
        if (result == PPROC_AGAIN) {
            (void)poll(NULL, 0, 1);
        }
    }
    return PPROC_AGAIN;
}

static void finish_early_run(ctest_t *test) {
    run_data.input_done = true;
    CHECK(test, pump_run(test, &run_data));
    CHECK_EQ_I64(test, run_data.exit_info.status, 1);
    CHECK_EQ_I64(test, run_data.exit_info.signal_number, 0);
    size_t written = 0;
    CHECK_EQ_I64(test, pproc_write(&run_data.proc, (pproc_piece_t){"x", 1u}, &written), PPROC_ARG);
    CHECK_EQ_I64(test, pproc_close(&run_data.proc), PPROC_OK);
}

static void t_a_program_that_ends_early_does_not_kill_us(ctest_t *test) {
    CHECK_EQ_I64(test, pproc_sigkit_install_counter(), 0);
    CHECK_EQ_I64(test, write_until_error(test), PPROC_ERR);
    CHECK_EQ_I64(test, pproc_error(&run_data.proc), EPIPE);
    CHECK_EQ_I64(test, pproc_sigkit_count(), 0);
    finish_early_run(test);
    if (pproc_sigkit_count() != 0) {
        (void)pproc_sigkit_restore_action();
        return;
    }
    CHECK_EQ_I64(test, pproc_sigkit_set_default(), 0);
    CHECK_EQ_I64(test, write_until_error(test), PPROC_ERR);
    CHECK_EQ_I64(test, pproc_error(&run_data.proc), EPIPE);
    finish_early_run(test);
    (void)pproc_sigkit_restore_action();
}

static void run_false_to_exit(ctest_t *test) {
    static char *const words[] = {"false", NULL};
    reset_run(&run_data, source_bytes, 0u, 0u);
    run_data.input_done = true;
    CHECK(test, launch_program("/bin/false", words, true));
    CHECK(test, pump_run(test, &run_data));
    CHECK(test, run_data.proc.exit_recorded);
    CHECK(test, run_data.proc.in_fd >= 0);
}

static void t_the_input_calls_after_the_exit(ctest_t *test) {
    run_false_to_exit(test);
    size_t written = 99u;
    CHECK_EQ_I64(test, pproc_write(&run_data.proc, (pproc_piece_t){"x", 1u}, &written), PPROC_ERR);
    CHECK_EQ_I64(test, pproc_error(&run_data.proc), EPIPE);
    CHECK_EQ_U64(test, written, 99u);
    CHECK_EQ_I64(test, pproc_end_input(&run_data.proc), PPROC_ARG);
    CHECK_EQ_I64(test, pproc_close(&run_data.proc), PPROC_OK);
    run_false_to_exit(test);
    CHECK_EQ_I64(test, pproc_end_input(&run_data.proc), PPROC_OK);
    CHECK_EQ_I64(test, pproc_error(&run_data.proc), 0);
    CHECK_EQ_I64(test, run_data.proc.in_fd, -1);
    CHECK_EQ_I64(test, pproc_end_input(&run_data.proc), PPROC_ARG);
    CHECK_EQ_I64(test, pproc_close(&run_data.proc), PPROC_OK);
}

static bool stop_sleep(ctest_t *test, pproc_t *proc, pproc_exit_t *exit_info) {
    int timeouts = 0;
    for (int tries = 0; tries < 4000; tries++) {
        CHECK_EQ_I64(test, pproc_kill_step(proc, (uint64_t)tries, 50u), PPROC_OK);
        pproc_rc_t polled = pproc_poll_exit(proc, exit_info);
        if (polled == PPROC_OK) {
            return true;
        }
        if (polled != PPROC_AGAIN) {
            CHECK_EQ_I64(test, polled, PPROC_OK);
            return false;
        }
        if (proc->pidfd < 0) {
            (void)poll(NULL, 0, 1);
            continue;
        }
        struct pollfd descriptor = {(int)proc->pidfd, POLLIN, 0};
        if (poll(&descriptor, 1, 1000) == 0 && ++timeouts >= INPUT_TIMEOUTS) {
            return false;
        }
    }
    return false;
}

static void t_a_program_that_does_not_read_gives_again(ctest_t *test) {
    static char *const words[] = {"sleep", "60", NULL};
    reset_run(&run_data, source_bytes, INPUT_DATA_BYTES, 0u);
    CHECK(test, launch_program("/bin/sleep", words, true));
    size_t sent = 0;
    pproc_rc_t result = PPROC_OK;
    for (int rounds = 0; rounds < 64 && result == PPROC_OK; rounds++) {
        size_t written = 0;
        result = pproc_write(&run_data.proc, (pproc_piece_t){source_bytes, INPUT_PIECE_BYTES}, &written);
        if (result == PPROC_OK) {
            sent += written;
        }
    }
    CHECK_EQ_I64(test, result, PPROC_AGAIN);
    CHECK(test, sent > 0u && sent <= INPUT_DATA_BYTES);
    pproc_exit_t exit_info = {0};
    CHECK(test, stop_sleep(test, &run_data.proc, &exit_info));
    CHECK(test, exit_info.signal_number == SIGTERM || exit_info.signal_number == SIGKILL);
    CHECK_EQ_I64(test, pproc_close(&run_data.proc), PPROC_OK);
}

static void check_guard_unblocked(ctest_t *test, int descriptor) {
    pproc_sigkit_reset_count();
    CHECK_EQ_I64(test, pproc_sys_libc.write(NULL, descriptor, "x", 1u), -EPIPE);
    CHECK_EQ_I64(test, pproc_sigkit_count(), 0);
    CHECK_EQ_I64(test, pproc_sigkit_is_pending(), 0);
    CHECK_EQ_I64(test, pproc_sigkit_is_blocked(), 0);
}

static void check_guard_pending(ctest_t *test, int descriptor) {
    CHECK_EQ_I64(test, pproc_sigkit_block_inner(), 0);
    CHECK_EQ_I64(test, raise(SIGPIPE), 0);
    CHECK_EQ_I64(test, pproc_sys_libc.write(NULL, descriptor, "x", 1u), -EPIPE);
    CHECK_EQ_I64(test, pproc_sigkit_count(), 0);
    CHECK_EQ_I64(test, pproc_sigkit_is_pending(), 1);
    (void)pproc_sigkit_drain_pending();
    (void)pproc_sigkit_restore_inner();
}

static void t_the_guard_leaves_the_signals_as_they_were(ctest_t *test) {
    int32_t ends[2] = {-1, -1};
    CHECK_EQ_I64(test, pproc_sys_libc.pipe2(NULL, ends, 0), 0);
    CHECK_EQ_I64(test, close(ends[0]), 0);
    CHECK_EQ_I64(test, pproc_sigkit_unblock_outer(), 0);
    CHECK_EQ_I64(test, pproc_sigkit_install_counter(), 0);
    check_guard_unblocked(test, ends[1]);
    check_guard_pending(test, ends[1]);
    (void)pproc_sigkit_restore_action();
    (void)pproc_sigkit_restore_outer();
    (void)close(ends[1]);
}

static void t_no_input_is_still_dev_null(ctest_t *test) {
    static char *const words[] = {"readlink", "/proc/self/fd/0", NULL};
    reset_run(&run_data, source_bytes, 0u, 0u);
    run_data.input_done = true;
    CHECK(test, launch_program("/bin/readlink", words, false));
    CHECK(test, pump_run(test, &run_data));
    CHECK_EQ_MEM(test, output_bytes, run_data.out_len, "/dev/null\n", 10u);
    CHECK_EQ_I64(test, pproc_close(&run_data.proc), PPROC_OK);
    reset_run(&run_data, source_bytes, 0u, 0u);
    CHECK(test, launch_program("/bin/readlink", words, true));
    CHECK(test, pump_run(test, &run_data));
    CHECK(test, run_data.out_len >= 6u);
    CHECK_EQ_MEM(test, output_bytes, 6u, "pipe:[", 6u);
    CHECK_EQ_I64(test, pproc_close(&run_data.proc), PPROC_OK);
}

CTEST_SUITE("posix_proc_input_real",
    {"a_program_gets_its_input_and_the_end", t_a_program_gets_its_input_and_the_end},
    {"a_program_that_ends_early_does_not_kill_us", t_a_program_that_ends_early_does_not_kill_us},
    {"the_input_calls_after_the_exit", t_the_input_calls_after_the_exit},
    {"a_program_that_does_not_read_gives_again", t_a_program_that_does_not_read_gives_again},
    {"the_guard_leaves_the_signals_as_they_were", t_the_guard_leaves_the_signals_as_they_were},
    {"no_input_is_still_dev_null", t_no_input_is_still_dev_null})
