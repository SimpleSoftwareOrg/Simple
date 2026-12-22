#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

extern char *mkdtemp(char *template_name);
extern int fchmod(int file_desc, mode_t mode);
extern int kill(pid_t process_id, int signal_num);
extern int setpgid(pid_t process_id, pid_t group_id);

#include "apps/factory/launch/factory_call.h"
#include "apps/factory/launch/launch.h"
#include "apps/factory/launch/launch_stand_in.h"
#include "apps/factory/launch/launch_test.h"
#include "ctest/ctest.h"

enum {
    SCRIPT_PATH_BYTES = 128,
    SCRIPT_ENV_BYTES = 160,
    SCRIPT_OUT_BYTES = 16384,
    SCRIPT_TAIL_BYTES = 1024,
    SCRIPT_WAIT_SEC = 9,
    SCRIPT_POLL_MS = 20,
    SCRIPT_MODE_EXEC = 0755,
    SCRIPT_MODE_DIR = 0700
};

static char script_root[SCRIPT_PATH_BYTES];
static char script_path[SCRIPT_PATH_BYTES];
static char script_made_root[SCRIPT_PATH_BYTES];
static char script_env_tmpdir[SCRIPT_ENV_BYTES];
static char script_env_home[SCRIPT_ENV_BYTES];
static char script_output[SCRIPT_OUT_BYTES];
static size_t script_output_len;

static bool join_path(char *dest, size_t capacity, const char *base, const char *name) {
    int written = snprintf(dest, capacity, "%s/%s", base, name);
    return written > 0 && (size_t)written < capacity;
}

static bool write_script_file(const char *relative, const unsigned char *data, size_t length) {
    if (!join_path(script_path, sizeof script_path, script_root, relative)) {
        return false;
    }
    int file_desc = open(script_path, O_WRONLY | O_CREAT | O_TRUNC, SCRIPT_MODE_EXEC);
    if (file_desc < 0) {
        return false;
    }
    size_t offset = 0u;
    while (offset < length) {
        ssize_t wrote = write(file_desc, data + offset, length - offset);
        if (wrote < 0 && errno == EINTR) {
            continue;
        }
        if (wrote <= 0) {
            (void)close(file_desc);
            return false;
        }
        offset += (size_t)wrote;
    }
    bool mode_ok = fchmod(file_desc, SCRIPT_MODE_EXEC) == 0;
    return close(file_desc) == 0 && mode_ok;
}

static bool write_all_scripts(void) {
    if (!write_script_file("launch", factory_launch_script, factory_launch_script_len)) {
        return false;
    }
    if (!write_script_file("factory-call", factory_call_script, factory_call_script_len)) {
        return false;
    }
    if (!write_script_file("tests/launch_test.sh", factory_launch_test_script, factory_launch_test_script_len)) {
        return false;
    }
    return write_script_file("tests/stand_in", factory_launch_stand_in, factory_launch_stand_in_len);
}

static bool build_env_strings(void) {
    int tmp_len = snprintf(script_env_tmpdir, sizeof script_env_tmpdir, "TMPDIR=%s", script_root);
    int home_len = snprintf(script_env_home, sizeof script_env_home, "HOME=%s", script_root);
    return tmp_len > 0 && (size_t)tmp_len < sizeof script_env_tmpdir && home_len > 0 &&
           (size_t)home_len < sizeof script_env_home;
}

static bool prepare_layout(void) {
    static const char pattern[] = "/tmp/flXXXXXX";
    memcpy(script_root, pattern, sizeof pattern);
    const char *made = mkdtemp(script_root);
    if (made == NULL) {
        script_root[0] = '\0';
        return false;
    }
    memcpy(script_made_root, made, sizeof pattern);
    if (!join_path(script_path, sizeof script_path, script_root, "tests") ||
        mkdir(script_path, SCRIPT_MODE_DIR) != 0) {
        return false;
    }
    return write_all_scripts() && build_env_strings();
}

static void append_output(const char *chunk, size_t count) {
    size_t max_len = sizeof script_output - 1u;
    if (count >= max_len) {
        memcpy(script_output, chunk + (count - max_len), max_len);
        script_output_len = max_len;
        script_output[script_output_len] = '\0';
        return;
    }
    if (script_output_len + count > max_len) {
        size_t drop = script_output_len + count - max_len;
        memmove(script_output, script_output + drop, script_output_len - drop);
        script_output_len -= drop;
    }
    memcpy(script_output + script_output_len, chunk, count);
    script_output_len += count;
    script_output[script_output_len] = '\0';
}

static void drain_pipe(int read_fd) {
    static char chunk[512];
    for (;;) {
        ssize_t got = read(read_fd, chunk, sizeof chunk);
        if (got > 0) {
            append_output(chunk, (size_t)got);
            continue;
        }
        if (got < 0 && errno == EINTR) {
            continue;
        }
        break;
    }
}

static bool wait_child(pid_t child_pid, int read_fd, int *raw_status, bool *timed_out) {
    int flags = fcntl(read_fd, F_GETFL, 0);
    if (flags >= 0) {
        (void)fcntl(read_fd, F_SETFL, flags | O_NONBLOCK);
    }
    time_t deadline = time(NULL) + SCRIPT_WAIT_SEC;
    struct pollfd wait_fd = {.fd = read_fd, .events = POLLIN};
    for (;;) {
        drain_pipe(read_fd);
        pid_t waited = waitpid(child_pid, raw_status, WNOHANG);
        if (waited == child_pid) {
            drain_pipe(read_fd);
            return true;
        }
        if (waited < 0 && errno != EINTR) {
            return false;
        }
        if (time(NULL) >= deadline) {
            *timed_out = true;
            (void)kill(-child_pid, SIGKILL);
            (void)waitpid(child_pid, raw_status, 0);
            drain_pipe(read_fd);
            return true;
        }
        (void)poll(&wait_fd, 1u, SCRIPT_POLL_MS);
    }
}

static void exec_child(char *const *child_argv, int read_fd, int write_fd) {
    char *child_envp[5] = {"PATH=/usr/bin:/bin", script_env_tmpdir, script_env_home, "LC_ALL=C", NULL};
    (void)setpgid(0, 0);
    if (chdir(script_root) != 0 || dup2(write_fd, STDOUT_FILENO) < 0 || dup2(write_fd, STDERR_FILENO) < 0) {
        _exit(126);
    }
    (void)close(read_fd);
    (void)close(write_fd);
    execve(child_argv[0], child_argv, child_envp);
    _exit(127);
}

static int decode_status(int raw_status) {
    if (WIFEXITED(raw_status)) {
        return WEXITSTATUS(raw_status);
    }
    if (WIFSIGNALED(raw_status)) {
        return -WTERMSIG(raw_status);
    }
    return -2;
}

static bool run_child(char *const *child_argv, bool *timed_out, int *exit_code) {
    int pipe_fds[2] = {-1, -1};
    if (pipe(pipe_fds) != 0) {
        return false;
    }
    pid_t child_pid = fork();
    if (child_pid < 0) {
        (void)close(pipe_fds[0]);
        (void)close(pipe_fds[1]);
        return false;
    }
    if (child_pid == 0) {
        exec_child(child_argv, pipe_fds[0], pipe_fds[1]);
    }
    (void)close(pipe_fds[1]);
    int raw_status = 0;
    bool waited = wait_child(child_pid, pipe_fds[0], &raw_status, timed_out);
    (void)close(pipe_fds[0]);
    (void)kill(-child_pid, SIGKILL);
    if (!waited) {
        return false;
    }
    *exit_code = decode_status(raw_status);
    return true;
}

static bool run_script(bool *timed_out, int *exit_code) {
    char *const child_argv[3] = {"/usr/bin/bash", "tests/launch_test.sh", NULL};
    return run_child(child_argv, timed_out, exit_code);
}

static void remove_tree(void) {
    static const char prefix[] = "/tmp/fl";
    if (strncmp(script_root, prefix, sizeof prefix - 1u) != 0 || strcmp(script_root, script_made_root) != 0) {
        return;
    }
    char *const child_argv[5] = {"/usr/bin/rm", "-rf", "--", script_root, NULL};
    bool timed_out = false;
    int exit_code = -1;
    (void)run_child(child_argv, &timed_out, &exit_code);
    script_root[0] = '\0';
}

static bool last_line_is_ok(void) {
    static const char expected[] = "launch_test: ok";
    size_t expected_len = sizeof expected - 1u;
    size_t end = script_output_len;
    while (end > 0u && (script_output[end - 1u] == '\n' || script_output[end - 1u] == '\r')) {
        end--;
    }
    size_t start = end;
    while (start > 0u && script_output[start - 1u] != '\n') {
        start--;
    }
    return end - start == expected_len && memcmp(script_output + start, expected, expected_len) == 0;
}

static void print_tail(const char *reason) {
    size_t start = script_output_len > SCRIPT_TAIL_BYTES ? script_output_len - SCRIPT_TAIL_BYTES : 0u;
    if (start > 0u) {
        while (start < script_output_len && script_output[start] != '\n') {
            start++;
        }
        if (start < script_output_len) {
            start++;
        }
    }
    (void)fprintf(stderr, "launch_script_test: %s\n", reason);
    if (start < script_output_len) {
        (void)fwrite(script_output + start, 1u, script_output_len - start, stderr);
        if (script_output[script_output_len - 1u] != '\n') {
            (void)fputc('\n', stderr);
        }
    }
}

static void t_launch_script_passes(ctest_t *test) {
    script_output_len = 0u;
    script_output[0] = '\0';
    bool prepared = prepare_layout();
    CHECK(test, prepared);
    if (!prepared) {
        remove_tree();
        return;
    }
    bool timed_out = false;
    int exit_code = -1;
    bool ran = run_script(&timed_out, &exit_code);
    remove_tree();
    CHECK(test, ran);
    CHECK(test, !timed_out);
    CHECK_EQ_I64(test, exit_code, 0);
    bool ended_ok = last_line_is_ok();
    CHECK(test, ended_ok);
    if (!ran) {
        print_tail("failed to run launch_test.sh");
    } else if (timed_out) {
        print_tail("launch_test.sh timed out");
    } else if (exit_code != 0) {
        print_tail("launch_test.sh exited non-zero");
    } else if (!ended_ok) {
        print_tail("launch_test.sh did not end with launch_test: ok");
    }
}

CTEST_SUITE("launch_script", {"launch_script_passes", t_launch_script_passes})
