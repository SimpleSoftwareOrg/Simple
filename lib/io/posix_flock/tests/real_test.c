#define _DEFAULT_SOURCE
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "lib/io/posix_flock/posix_flock.h"

enum { ONCE = 1 };

static pflock first;
static pflock second;
static char folder[PFLOCK_PATH_BYTES];
static char path[PFLOCK_PATH_BYTES + 16];

static void setup(ctest_t *test) {
    const char *base = getenv("TMPDIR");
    (void)snprintf(folder, sizeof folder, "%s/pflock.XXXXXX", base != NULL ? base : "/tmp");
    CHECK(test, mkdtemp(folder) != NULL);
    (void)snprintf(path, sizeof path, "%s/lock", folder);
    CHECK(test, pflock_init_real(&first));
    CHECK(test, pflock_init_real(&second));
}

static void teardown(ctest_t *test) {
    CHECK_EQ_I64(test, unlink(path), 0);
    CHECK_EQ_I64(test, rmdir(folder), 0);
}

static ports_lock_err_t take(pflock *lock, uint64_t deadline_ms) {
    ports_lock_t port = pflock_port(lock);
    return port.ops->acquire(port.ctx, core_str_from_cstr(path), deadline_ms);
}

static ports_lock_err_t drop(pflock *lock) {
    ports_lock_t port = pflock_port(lock);
    return port.ops->release(port.ctx);
}

static bool byte_came(int descriptor) {
    char byte;
    return read(descriptor, &byte, 1) == 1;
}

static void hold_for_ever(int ready) {
    if (take(&first, ONCE) != PORTS_LOCK_OK || write(ready, "r", 1) != 1) {
        _exit(1);
    }
    for (;;) {
        (void)pause();
    }
}

static pid_t start_holder(ctest_t *test) {
    int ready[2];
    CHECK_EQ_I64(test, pipe(ready), 0);
    pid_t child = fork();
    if (child == 0) {
        hold_for_ever(ready[1]);
    }
    CHECK(test, child > 0);
    (void)close(ready[1]);
    CHECK(test, byte_came(ready[0]));
    (void)close(ready[0]);
    return child;
}

static void stop(ctest_t *test, pid_t child) {
    int status = 0;
    CHECK(test, child > 0 && kill(child, SIGKILL) == 0);
    CHECK_EQ_I64(test, waitpid(child, &status, 0), child);
    CHECK(test, WIFSIGNALED(status));
}

static void t_a_second_holder_is_busy(ctest_t *test) {
    struct stat info;
    setup(test);
    CHECK_EQ_I64(test, take(&first, ONCE), PORTS_LOCK_OK);
    CHECK_EQ_I64(test, stat(path, &info), 0);
    CHECK_EQ_U64(test, info.st_mode & 0777u, 0600);
    CHECK_EQ_I64(test, take(&first, ONCE), PORTS_LOCK_E_HELD);
    CHECK_EQ_I64(test, take(&second, ONCE), PORTS_LOCK_E_BUSY);
    CHECK_EQ_I64(test, drop(&second), PORTS_LOCK_E_NOT_HELD);
    CHECK_EQ_I64(test, drop(&first), PORTS_LOCK_OK);
    CHECK_EQ_I64(test, drop(&first), PORTS_LOCK_E_NOT_HELD);
    CHECK_EQ_I64(test, stat(path, &info), 0);
    pid_t child = start_holder(test);
    CHECK_EQ_I64(test, take(&second, ONCE), PORTS_LOCK_E_BUSY);
    stop(test, child);
    teardown(test);
}

static void t_a_killed_holder_frees_the_lock(ctest_t *test) {
    setup(test);
    pid_t child = start_holder(test);
    CHECK_EQ_I64(test, take(&second, ONCE), PORTS_LOCK_E_BUSY);
    stop(test, child);
    CHECK_EQ_I64(test, take(&second, ONCE), PORTS_LOCK_OK);
    CHECK(test, pflock_port(&second).ops->held(&second));
    CHECK_EQ_I64(test, drop(&second), PORTS_LOCK_OK);
    teardown(test);
}

static void run_cat(const int into[2], const int from[2]) {
    (void)dup2(into[0], STDIN_FILENO);
    (void)dup2(from[1], STDOUT_FILENO);
    (void)close(into[1]);
    (void)execl("/bin/cat", "cat", (char *)NULL);
    _exit(1);
}

static pid_t start_holder_with_cat(ctest_t *test, const int into[2], const int from[2]) {
    pid_t child = fork();
    if (child == 0) {
        if (take(&first, ONCE) != PORTS_LOCK_OK) {
            _exit(1);
        }
        if (fork() == 0) {
            run_cat(into, from);
        }
        for (;;) {
            (void)pause();
        }
    }
    CHECK(test, child > 0);
    return child;
}

static bool cat_answers(const int into[2], const int from[2]) {
    return write(into[1], "c", 1) == 1 && byte_came(from[0]);
}

static void t_a_started_program_does_not_keep_the_lock(ctest_t *test) {
    int into[2];
    int from[2];
    setup(test);
    CHECK_EQ_I64(test, pipe(into), 0);
    CHECK_EQ_I64(test, pipe(from), 0);
    pid_t child = start_holder_with_cat(test, into, from);
    (void)close(from[1]);
    CHECK(test, cat_answers(into, from));
    CHECK_EQ_I64(test, take(&second, ONCE), PORTS_LOCK_E_BUSY);
    stop(test, child);
    CHECK_EQ_I64(test, take(&second, ONCE), PORTS_LOCK_OK);
    CHECK(test, cat_answers(into, from));
    (void)close(into[1]);
    CHECK(test, !byte_came(from[0]));
    teardown(test);
}

static void t_a_release_frees_the_lock_that_a_fork_shares(ctest_t *test) {
    setup(test);
    CHECK_EQ_I64(test, take(&first, ONCE), PORTS_LOCK_OK);
    pid_t child = fork();
    if (child == 0) {
        for (;;) {
            (void)pause();
        }
    }
    CHECK_EQ_I64(test, drop(&first), PORTS_LOCK_OK);
    CHECK_EQ_I64(test, take(&second, ONCE), PORTS_LOCK_OK);
    stop(test, child);
    teardown(test);
}

static uint64_t now_ms(void) {
    return pflock_sys_libc.now_ms(NULL);
}

static void t_a_real_deadline_of_50_ms_is_waited_for(ctest_t *test) {
    setup(test);
    CHECK_EQ_I64(test, take(&first, ONCE), PORTS_LOCK_OK);
    uint64_t start = now_ms();
    CHECK_EQ_I64(test, take(&second, start + 50), PORTS_LOCK_E_BUSY);
    CHECK(test, now_ms() >= start + 50);
    CHECK(test, now_ms() < start + 5000);
    teardown(test);
}

static ports_lock_err_t take_key(core_str_t key) {
    ports_lock_t port = pflock_port(&first);
    return port.ops->acquire(port.ctx, key, ONCE);
}

static void t_a_missing_folder_and_a_long_path_are_refused(ctest_t *test) {
    static char longest[PFLOCK_PATH_BYTES + 1];
    setup(test);
    memset(longest, '/', PFLOCK_PATH_BYTES);
    memcpy(longest, folder, strlen(folder));
    memcpy(longest + PFLOCK_PATH_BYTES - 5, "locks", 5);
    CHECK_EQ_I64(test, take_key((core_str_t){longest, PFLOCK_PATH_BYTES - 1}), PORTS_LOCK_OK);
    CHECK_EQ_I64(test, drop(&first), PORTS_LOCK_OK);
    CHECK_EQ_I64(test, take_key((core_str_t){longest, PFLOCK_PATH_BYTES}), PORTS_LOCK_E_ARG);
    CHECK_EQ_I64(test, take_key((core_str_t){path, strlen(path) + 1}), PORTS_LOCK_E_ARG);
    CHECK_EQ_I64(test, take_key((core_str_t){path, 0}), PORTS_LOCK_E_ARG);
    CHECK_EQ_I64(test, take_key((core_str_t){NULL, 4}), PORTS_LOCK_E_ARG);
    CHECK_EQ_I64(test, unlink(path), 0);
    CHECK_EQ_I64(test, rmdir(folder), 0);
    CHECK_EQ_I64(test, take(&first, now_ms() + 5000), PORTS_LOCK_E_ERROR);
    CHECK(test, !pflock_port(&first).ops->held(&first));
    CHECK(test, access(folder, F_OK) != 0);
}

CTEST_SUITE("posix_flock_real",
            {"a_second_holder_is_busy", t_a_second_holder_is_busy},
            {"a_killed_holder_frees_the_lock", t_a_killed_holder_frees_the_lock},
            {"a_started_program_does_not_keep_the_lock", t_a_started_program_does_not_keep_the_lock},
            {"a_release_frees_the_lock_that_a_fork_shares", t_a_release_frees_the_lock_that_a_fork_shares},
            {"a_real_deadline_of_50_ms_is_waited_for", t_a_real_deadline_of_50_ms_is_waited_for},
            {"a_missing_folder_and_a_long_path_are_refused", t_a_missing_folder_and_a_long_path_are_refused})
