#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "lib/io/posix_proc/posix_proc.h"

enum {
    TAG_BYTES = 96,
    LINE_BYTES = 32,
    FOUND_MAX = 8,
    WAIT_ROUNDS = 500,
    WAIT_MS = 10,
    HOST_PIDS = 3,
    PATH_BYTES = 64,
    STAT_BYTES = 256
};

static char tag_prefix[TAG_BYTES];
static char sleep_tag[TAG_BYTES];
static char shell_tag[TAG_BYTES];
static pproc_found_t found[FOUND_MAX];
static pproc_t sleeper;
static pproc_t shell;

static void tags_make(void) {
    (void)snprintf(tag_prefix, sizeof tag_prefix, "SIMPLE_PROC_TAG=scan%d:", (int)getpid());
    (void)snprintf(sleep_tag, sizeof sleep_tag, "%s5:76", tag_prefix);
    (void)snprintf(shell_tag, sizeof shell_tag, "%s5:77", tag_prefix);
}

static bool start_wait(pproc_t *proc) {
    for (int round = 0; round < WAIT_ROUNDS; round++) {
        pproc_rc_t polled = pproc_start_poll(proc);
        if (polled != PPROC_AGAIN) {
            return polled == PPROC_OK;
        }
        (void)poll(NULL, 0, WAIT_MS);
    }
    return false;
}

static bool host_start(pproc_t *proc, const char *path, char *const *words, char *tag) {
    char *environment[] = {tag, NULL};
    int cwd = open("/", O_RDONLY);
    pproc_start_t spec = {path, words, environment, cwd, {0u, 0u, 0u}};
    bool started = cwd >= 0 && pproc_init_real(proc) && pproc_start(proc, &spec) == PPROC_OK && start_wait(proc);
    if (cwd >= 0) {
        (void)close(cwd);
    }
    return started;
}

static int64_t host_line(pproc_t *proc) {
    char line[LINE_BYTES] = {0};
    size_t used = 0;
    for (int round = 0; round < WAIT_ROUNDS && memchr(line, '\n', used) == NULL; round++) {
        size_t got = 0;
        pproc_buffer_t buffer = {line + used, sizeof line - 1u - used};
        pproc_rc_t result = pproc_read(proc, PPROC_STDOUT, buffer, &got);
        if (result != PPROC_OK && result != PPROC_AGAIN) {
            return -1;
        }
        used += got;
        (void)poll(NULL, 0, WAIT_MS);
    }
    return strtoll(line, NULL, 10);
}

static void host_run(int out) {
    static char *const sleep_words[] = {"sleep", "60", NULL};
    static char *const shell_words[] = {"sh", "-c", "sleep 60 & echo $!; wait", NULL};
    int64_t pids[HOST_PIDS] = {-1, -1, -1};
    if (host_start(&sleeper, "/bin/sleep", sleep_words, sleep_tag) && host_start(&shell, "/bin/sh", shell_words, shell_tag)) {
        pids[0] = pproc_pid(&sleeper);
        pids[1] = pproc_pid(&shell);
        pids[2] = host_line(&shell);
    }
    if (write(out, pids, sizeof pids) != (ssize_t)sizeof pids) {
        _exit(1);
    }
    for (;;) {
        (void)pause();
    }
}

static bool host_pids(int64_t pids[HOST_PIDS]) {
    int ends[2];
    if (pipe(ends) != 0) {
        return false;
    }
    pid_t host = fork();
    if (host == 0) {
        (void)close(ends[0]);
        host_run(ends[1]);
    }
    (void)close(ends[1]);
    ssize_t want = (ssize_t)(sizeof(int64_t) * HOST_PIDS);
    bool got = host > 0 && read(ends[0], pids, (size_t)want) == want;
    (void)close(ends[0]);
    if (host > 0) {
        (void)pproc_sys_libc.kill(NULL, host, SIGKILL);
        (void)waitpid(host, NULL, 0);
    }
    return got && pids[0] > 1 && pids[1] > 1 && pids[2] > 1;
}

static int64_t scan_until(int64_t want) {
    int64_t count = -1;
    for (int round = 0; round < WAIT_ROUNDS; round++) {
        count = pproc_scan_libc(NULL, tag_prefix, found, FOUND_MAX);
        if (count == want) {
            return count;
        }
        (void)poll(NULL, 0, WAIT_MS);
    }
    return count;
}

static void stop_found(void) {
    int64_t count = pproc_scan_libc(NULL, tag_prefix, found, FOUND_MAX);
    for (int64_t index = 0; index < count && index < FOUND_MAX; index++) {
        if (found[index].group > 1) {
            (void)pproc_sys_libc.kill(NULL, -found[index].group, SIGKILL);
        }
    }
}

static int64_t group_of(int64_t pid) {
    char path[PATH_BYTES];
    char text[STAT_BYTES];
    long long parent = 0;
    long long group = -1;
    (void)snprintf(path, sizeof path, "/proc/%lld/stat", (long long)pid);
    int descriptor = open(path, O_RDONLY);
    if (descriptor < 0) {
        return -1;
    }
    ssize_t got = read(descriptor, text, sizeof text - 1u);
    (void)close(descriptor);
    text[got > 0 ? got : 0] = '\0';
    const char *paren = strrchr(text, ')');
    if (paren == NULL || sscanf(paren, ") %*c %lld %lld", &parent, &group) != 2) {
        return -1;
    }
    return group;
}

static void t_a_killed_host_leaves_one_tagged_group_and_sigterm_ends_it(ctest_t *test) {
    int64_t pids[HOST_PIDS] = {0, 0, 0};
    tags_make();
    bool hosted = host_pids(pids);
    CHECK(test, hosted);
    int64_t count = hosted ? scan_until(1) : -1;
    CHECK_EQ_I64(test, count, 1);
    if (count != 1) {
        stop_found();
        return;
    }
    CHECK_EQ_I64(test, found[0].group, pids[1]);
    CHECK_EQ_U64(test, found[0].value_len, 4u);
    CHECK_EQ_MEM(test, found[0].value, found[0].value_len, "5:77", 4u);
    CHECK_EQ_I64(test, group_of(pids[2]), pids[1]);
    CHECK_EQ_I64(test, pproc_sys_libc.kill(NULL, -found[0].group, SIGTERM), 0);
    CHECK_EQ_I64(test, scan_until(0), 0);
    stop_found();
}

static void t_an_unused_key_and_bad_arguments_find_nothing(ctest_t *test) {
    char prefix[TAG_BYTES];
    (void)snprintf(prefix, sizeof prefix, "SIMPLE_PROC_TAG=unused%d:", (int)getpid());
    CHECK_EQ_I64(test, pproc_scan_libc(NULL, prefix, found, FOUND_MAX), 0);
    CHECK_EQ_I64(test, pproc_scan_libc(NULL, NULL, found, FOUND_MAX), -EINVAL);
    CHECK_EQ_I64(test, pproc_scan_libc(NULL, "", found, FOUND_MAX), -EINVAL);
    CHECK_EQ_I64(test, pproc_scan_libc(NULL, prefix, NULL, 1u), -EINVAL);
}

CTEST_SUITE("posix_proc_scan_real",
    {"a_killed_host_leaves_one_tagged_group_and_sigterm_ends_it",
     t_a_killed_host_leaves_one_tagged_group_and_sigterm_ends_it},
    {"an_unused_key_and_bad_arguments_find_nothing", t_an_unused_key_and_bad_arguments_find_nothing})
