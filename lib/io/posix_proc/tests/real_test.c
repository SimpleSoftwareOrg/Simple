#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "lib/io/posix_proc/posix_proc.h"

enum {
    DATA_BYTES = 1048576,
    PATH_BYTES = 512,
    SMALL_CAPACITY = 256,
    READ_TRIES = 7000,
    KILL_TRIES = 4000
};

typedef struct run_stream_t {
    unsigned char *memory;
    size_t capacity;
    size_t length;
    bool eof;
} run_stream_t;

typedef struct run_wait_t {
    pproc_exit_t info;
    bool exited;
} run_wait_t;

typedef struct run_t {
    pproc_t proc;
    run_stream_t out;
    run_stream_t err;
    run_wait_t wait;
} run_t;

static unsigned char expected_bytes[DATA_BYTES];
static unsigned char output_bytes[DATA_BYTES + 1u];
static unsigned char error_bytes[SMALL_CAPACITY];
static char temp_dir[PATH_BYTES];
static char data_path[PATH_BYTES];
static run_t run_state;

static run_t *run_storage(void) { return &run_state; }

static void run_reset(run_t *run) {
    memset(run, 0, sizeof *run);
    run->out.memory = output_bytes;
    run->out.capacity = sizeof output_bytes;
    run->err.memory = error_bytes;
    run->err.capacity = sizeof error_bytes;
}

static const char *temp_base(void) {
    const char *base = getenv("TMPDIR");
    return base != NULL && base[0] != '\0' ? base : "/tmp";
}

static bool make_temp_dir(char *path, size_t capacity, const char *tag) {
    (void)snprintf(path, capacity, "%s/posix_proc_%s_%d", temp_base(), tag, (int)getpid());
    return mkdir(path, 0700) == 0;
}

static void fill_expected(void) {
    for (size_t index = 0; index < DATA_BYTES; index++) {
        expected_bytes[index] = (unsigned char)((index * 31u + index / 251u) & 0xffu);
    }
}

static bool write_data_file(const char *path) {
    int descriptor = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (descriptor < 0) {
        return false;
    }
    size_t done = 0;
    while (done < DATA_BYTES) {
        ssize_t wrote = write(descriptor, expected_bytes + done, DATA_BYTES - done);
        if (wrote <= 0) {
            (void)close(descriptor);
            return false;
        }
        done += (size_t)wrote;
    }
    return close(descriptor) == 0;
}

static int poll_proc(const pproc_t *proc, bool out_pending, bool err_pending, bool exit_pending) {
    struct pollfd descriptors[3];
    nfds_t count = 0;
    if (out_pending && proc->out_fd >= 0) {
        descriptors[count++] = (struct pollfd){proc->out_fd, POLLIN, 0};
    }
    if (err_pending && proc->err_fd >= 0) {
        descriptors[count++] = (struct pollfd){proc->err_fd, POLLIN, 0};
    }
    if (exit_pending && proc->pidfd >= 0) {
        descriptors[count++] = (struct pollfd){(int)proc->pidfd, POLLIN, 0};
    }
    if (count == 0u) {
        return 0;
    }
    return poll(descriptors, count, 1000);
}

static pproc_rc_t start_real_result(pproc_t *proc, const pproc_start_t *spec) {
    if (!pproc_init_real(proc)) {
        return PPROC_ERR;
    }
    pproc_rc_t result = pproc_start(proc, spec);
    if (result != PPROC_OK) {
        return result;
    }
    int timeouts = 0;
    while (timeouts < 120) {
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

static bool start_real(pproc_t *proc, const pproc_start_t *spec) {
    return start_real_result(proc, spec) == PPROC_OK;
}

static void remove_cat_files(void) {
    (void)unlink(data_path);
    (void)rmdir(temp_dir);
}

static void read_stream(ctest_t *test, pproc_t *proc, pproc_stream_t stream, run_stream_t *state) {
    if (state->eof || state->length >= state->capacity) {
        if (!state->eof) {
            CHECK(test, state->length < state->capacity);
        }
        return;
    }
    size_t count = 0;
    pproc_buffer_t buffer = {state->memory + state->length, state->capacity - state->length};
    pproc_rc_t result = pproc_read(proc, stream, buffer, &count);
    if (result == PPROC_OK) {
        state->length += count;
        state->eof = count == 0u;
    } else if (result != PPROC_AGAIN) {
        CHECK_EQ_I64(test, result, PPROC_OK);
    }
}

static void poll_once(ctest_t *test, pproc_t *proc, run_wait_t *state) {
    if (state->exited) {
        return;
    }
    pproc_rc_t result = pproc_poll_exit(proc, &state->info);
    if (result == PPROC_OK) {
        state->exited = true;
    } else if (result != PPROC_AGAIN) {
        CHECK_EQ_I64(test, result, PPROC_OK);
    }
}

static bool gather(ctest_t *test, run_t *run) {
    int timeouts = 0;
    for (int tries = 0; tries < READ_TRIES; tries++) {
        read_stream(test, &run->proc, PPROC_STDOUT, &run->out);
        read_stream(test, &run->proc, PPROC_STDERR, &run->err);
        poll_once(test, &run->proc, &run->wait);
        if (run->out.eof && run->err.eof && run->wait.exited) {
            return true;
        }
        if (run->proc.pidfd < 0) {
            (void)poll(NULL, 0, 1);
            continue;
        }
        if (poll_proc(&run->proc, !run->out.eof, !run->err.eof, !run->wait.exited) == 0) {
            timeouts++;
            if (timeouts >= 120) {
                return false;
            }
        }
    }
    return false;
}

static bool stop_real(ctest_t *test, pproc_t *proc, pproc_exit_t *exit_info) {
    int timeouts = 0;
    for (int tries = 0; tries < KILL_TRIES; tries++) {
        pproc_rc_t step = pproc_kill_step(proc, (uint64_t)tries, 50u);
        if (step != PPROC_OK) {
            CHECK_EQ_I64(test, step, PPROC_OK);
            return false;
        }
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
        if (poll_proc(proc, true, true, true) == 0) {
            timeouts++;
            if (timeouts >= 120) {
                return false;
            }
        }
    }
    return false;
}

static void t_real_echo_runs_without_a_shell(ctest_t *test) {
    static char *const words[] = {"echo", "$SIMPLE_PROC_NOT_A_SHELL; *", "two  words", NULL};
    static char *const environment[] = {"SIMPLE_PROC_TEST=1", NULL};
    const char *expected = "$SIMPLE_PROC_NOT_A_SHELL; * two  words\n";
    CHECK(test, make_temp_dir(temp_dir, sizeof temp_dir, "echo"));
    int cwd = open(temp_dir, O_RDONLY);
    CHECK(test, cwd >= 0);
    run_t *run = run_storage();
    run_reset(run);
    pproc_start_t spec = {"/bin/echo", words, environment, cwd, {0u, 0u, 0u}};
    bool started = start_real(&run->proc, &spec);
    (void)close(cwd);
    CHECK(test, started);
    if (!started) {
        (void)rmdir(temp_dir);
        return;
    }
    bool done = gather(test, run);
    CHECK(test, done);
    CHECK_EQ_U64(test, run->out.length, strlen(expected));
    CHECK_EQ_MEM(test, run->out.memory, run->out.length, expected, strlen(expected));
    CHECK_EQ_U64(test, run->err.length, 0);
    CHECK_EQ_I64(test, run->wait.info.status, 0);
    CHECK_EQ_I64(test, run->wait.info.signal_number, 0);
    CHECK_EQ_I64(test, pproc_close(&run->proc), PPROC_OK);
    (void)rmdir(temp_dir);
}

static void t_real_cat_reads_one_mebibyte_whole(ctest_t *test) {
    static char *const environment[] = {"SIMPLE_PROC_TEST=1", NULL};
    fill_expected();
    CHECK(test, make_temp_dir(temp_dir, sizeof temp_dir, "cat"));
    (void)snprintf(data_path, sizeof data_path, "%s/data.bin", temp_dir);
    CHECK(test, write_data_file(data_path));
    int cwd = open(temp_dir, O_RDONLY);
    CHECK(test, cwd >= 0);
    char *words[] = {"cat", data_path, NULL};
    run_t *run = run_storage();
    run_reset(run);
    pproc_start_t spec = {"/bin/cat", words, environment, cwd, {0u, 0u, 0u}};
    bool started = start_real(&run->proc, &spec);
    (void)close(cwd);
    CHECK(test, started);
    if (!started) {
        remove_cat_files();
        return;
    }
    bool done = gather(test, run);
    CHECK(test, done);
    CHECK_EQ_U64(test, run->out.length, DATA_BYTES);
    CHECK(test, memcmp(run->out.memory, expected_bytes, DATA_BYTES) == 0);
    CHECK_EQ_U64(test, run->err.length, 0);
    CHECK_EQ_I64(test, run->wait.info.status, 0);
    CHECK_EQ_I64(test, run->wait.info.signal_number, 0);
    CHECK_EQ_I64(test, pproc_close(&run->proc), PPROC_OK);
    remove_cat_files();
}

static void t_real_sleep_is_killed_and_group_is_gone(ctest_t *test) {
    static char *const words[] = {"sleep", "60", NULL};
    static char *const environment[] = {"SIMPLE_PROC_TEST=1", NULL};
    int cwd = open("/", O_RDONLY);
    CHECK(test, cwd >= 0);
    run_t *run = run_storage();
    run_reset(run);
    pproc_start_t spec = {"/bin/sleep", words, environment, cwd, {0u, 0u, 0u}};
    bool started = start_real(&run->proc, &spec);
    (void)close(cwd);
    CHECK(test, started);
    if (!started) {
        return;
    }
    int64_t pid = pproc_pid(&run->proc);
    CHECK(test, pid > 0);
    pproc_exit_t exit_info = {0};
    CHECK_EQ_I64(test, pproc_sys_libc.kill(NULL, -pid, 0), 0);
    CHECK_EQ_I64(test, pproc_sys_libc.close(NULL, INT64_C(2147483648)), -EINVAL);
    bool stopped = stop_real(test, &run->proc, &exit_info);
    CHECK(test, stopped);
    CHECK(test, exit_info.status == 0);
    CHECK(test, exit_info.signal_number == SIGTERM || exit_info.signal_number == SIGKILL);
    int status = 0;
    CHECK_EQ_I64(test, waitpid((int)pid, &status, WNOHANG), -1);
    CHECK_EQ_I64(test, errno, ECHILD);
    CHECK_EQ_I64(test, pproc_sys_libc.kill(NULL, -pid, 0), -ESRCH);
    CHECK_EQ_I64(test, pproc_close(&run->proc), PPROC_OK);
    CHECK_EQ_I64(test, pproc_pid(&run->proc), -1);
}

static void t_real_failed_exec_reports_enoent_and_leaves_no_child(ctest_t *test) {
    static char *const words[] = {"missing", NULL};
    static char *const environment[] = {"SIMPLE_PROC_TEST=1", NULL};
    int cwd = open("/", O_RDONLY);
    CHECK(test, cwd >= 0);
    pproc_t proc;
    pproc_start_t spec = {"/bin/posix_proc_does_not_exist", words, environment, cwd, {0u, 0u, 0u}};
    CHECK_EQ_I64(test, start_real_result(&proc, &spec), PPROC_ERR);
    CHECK_EQ_I64(test, pproc_error(&proc), ENOENT);
    CHECK_EQ_I64(test, pproc_pid(&proc), -1);
    (void)close(cwd);
}

CTEST_SUITE("posix_proc_real",
    {"real_echo_runs_without_a_shell", t_real_echo_runs_without_a_shell},
    {"real_cat_reads_one_mebibyte_whole", t_real_cat_reads_one_mebibyte_whole},
    {"real_sleep_is_killed_and_group_is_gone", t_real_sleep_is_killed_and_group_is_gone},
    {"real_failed_exec_reports_enoent_and_leaves_no_child",
     t_real_failed_exec_reports_enoent_and_leaves_no_child})
