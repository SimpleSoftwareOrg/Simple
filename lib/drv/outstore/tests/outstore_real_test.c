#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "lib/drv/outstore/tests/outstore_real_kit.h"

enum {
    LETTER_LEN = 40,
    BIG_BYTES = 500000,
    ROUNDS = 40,
    START_S = 1785600000,
    HOUR = 496000
};

extern int32_t kill(pid_t process, int32_t number);

static outstore_real parent_real;
static outstore_real child_real;
static uint8_t big_buffer[BIG_BYTES];
static uint8_t read_buffer[BIG_BYTES];
static posix_fs_sys_t hook_sys;
static bool hook_armed;

static int64_t no_sync(void *context, int descriptor) {
    (void)context;
    (void)descriptor;
    return 0;
}

static void fill_pattern(uint32_t round) {
    for (size_t spot = 0; spot < BIG_BYTES; spot++) big_buffer[spot] = (uint8_t)((spot * 31u + round * 17u + 3u) & 255u);
}

static bool read_exact(int32_t descriptor, uint8_t *buffer, size_t total) {
    size_t got = 0u;
    while (got < total) {
        const ssize_t piece = read(descriptor, buffer + got, total - got);
        if (piece <= 0) return false;
        got += (size_t)piece;
    }
    return true;
}

static bool write_exact(int32_t descriptor, const uint8_t *bytes, size_t total) {
    size_t sent = 0u;
    while (sent < total) {
        const ssize_t piece = write(descriptor, bytes + sent, total - sent);
        if (piece <= 0) return false;
        sent += (size_t)piece;
    }
    return true;
}

static bool read_matches(int32_t descriptor, const uint8_t *expected, size_t expected_len) {
    uint8_t extra = 0u;
    return read_exact(descriptor, read_buffer, expected_len) &&
           read(descriptor, &extra, 1u) == 0 &&
           memcmp(read_buffer, expected, expected_len) == 0;
}

static bool child_pin_a(int32_t ready_write) {
    char a_bytes[LETTER_LEN];
    outindex_digest digest;
    const outstore_owner owner = {.workspace = 7u, .edit = 1u, .hour = HOUR, .pinned = true};
    memset(a_bytes, 'a', sizeof a_bytes);
    if (!outstore_real_open(&child_real, 1000u, 1000u)) return false;
    if (outstore_put(&child_real.store, (core_str_t){a_bytes, sizeof a_bytes}, &owner, &digest) != OUTSTORE_OK) return false;
    if (outstore_note(&child_real.store, NULL, 0u) != OUTSTORE_OK) return false;
    if (!write_exact(ready_write, digest.bytes, sizeof digest.bytes)) return false;
    (void)pause();
    return false;
}

static pid_t spawn_child_pin_a(ctest_t *test, outindex_digest *a_digest) {
    int32_t ready[2];
    CHECK(test, pipe(ready) == 0);
    const pid_t child = fork();
    if (child == 0) {
        (void)close(ready[0]);
        _exit(child_pin_a(ready[1]) ? 0 : 1);
    }
    (void)close(ready[1]);
    CHECK(test, child > 0 && read_exact(ready[0], a_digest->bytes, sizeof a_digest->bytes));
    (void)close(ready[0]);
    return child;
}

static void check_a_readable_and_b_gone(ctest_t *test, const outstore_owner *owner, const outindex_digest *a_digest) {
    char a_bytes[LETTER_LEN];
    char b_bytes[LETTER_LEN];
    outindex_digest b_digest;
    outstore_report report;
    int32_t descriptor = -1;
    const outstore_round round = {.now_s = START_S, .ended = NULL, .ended_count = 0u};
    memset(a_bytes, 'a', sizeof a_bytes);
    memset(b_bytes, 'b', sizeof b_bytes);
    CHECK_EQ_I64(test, outstore_put(&parent_real.store, (core_str_t){b_bytes, sizeof b_bytes}, owner, &b_digest), OUTSTORE_OK);
    CHECK_EQ_I64(test, outstore_note(&parent_real.store, NULL, 0u), OUTSTORE_OK);
    CHECK_EQ_I64(test, outstore_settle(&parent_real.store, &round, &report), OUTSTORE_OK);
    CHECK_EQ_U64(test, report.dropped, 1u);
    CHECK_EQ_I64(test, outstore_open(&parent_real.store, a_digest, &descriptor), OUTSTORE_OK);
    CHECK(test, read_matches(descriptor, (const uint8_t *)a_bytes, sizeof a_bytes));
    CHECK(test, write(descriptor, "x", 1u) == -1 && close(descriptor) == 0);
    CHECK_EQ_I64(test, outstore_open(&parent_real.store, &b_digest, &descriptor), OUTSTORE_MISSING);
}

static void t_a_real_folder_and_a_living_child(ctest_t *test) {
    outstore_report report;
    outindex_digest a_digest = {0};
    int32_t descriptor = -1;
    int32_t status = 0;
    const outstore_owner owner = {.workspace = 7u, .edit = 1u, .hour = HOUR, .pinned = false};
    const outstore_round round = {.now_s = START_S, .ended = NULL, .ended_count = 0u};
    CHECK(test, outstore_real_begin("live") && outstore_real_open(&parent_real, 0u, 0u));
    const pid_t child = spawn_child_pin_a(test, &a_digest);
    check_a_readable_and_b_gone(test, &owner, &a_digest);
    CHECK(test, kill(child, SIGKILL) == 0 && waitpid(child, &status, 0) == child);
    CHECK_EQ_I64(test, outstore_settle(&parent_real.store, &round, &report), OUTSTORE_OK);
    CHECK_EQ_U64(test, report.dropped, 1u);
    CHECK_EQ_I64(test, outstore_open(&parent_real.store, &a_digest, &descriptor), OUTSTORE_MISSING);
    outstore_real_close(&parent_real);
    CHECK(test, outstore_real_end());
}

static outstore_rc second_said;

static int64_t hook_renameat(void *context, int dir_fd, const char *source, const char *target) {
    char a_bytes[LETTER_LEN];
    outindex_digest digest;
    const outstore_owner owner = {.workspace = 8u, .edit = 1u, .hour = HOUR, .pinned = false};
    if (hook_armed) {
        hook_armed = false;
        memset(a_bytes, 'a', sizeof a_bytes);
        second_said = outstore_put(&child_real.store, (core_str_t){a_bytes, sizeof a_bytes}, &owner, &digest);
    }
    return posix_fs_sys_libc.renameat(context, dir_fd, source, target);
}

static void t_a_put_waits_for_the_put_of_the_same(ctest_t *test) {
    char a_bytes[LETTER_LEN];
    outindex_digest digest;
    int32_t descriptor = -1;
    const outstore_owner owner = {.workspace = 7u, .edit = 1u, .hour = HOUR, .pinned = false};
    memset(a_bytes, 'a', sizeof a_bytes);
    hook_sys = posix_fs_sys_libc;
    hook_sys.fsync = no_sync;
    hook_sys.renameat = hook_renameat;
    hook_armed = true;
    second_said = OUTSTORE_ARGUMENT;
    CHECK(test, outstore_real_begin("wait"));
    CHECK(test, outstore_real_open_sys(&parent_real, &hook_sys, NULL));
    CHECK(test, outstore_real_open(&child_real, 1048576u, 1048576u));
    CHECK_EQ_I64(test, outstore_put(&parent_real.store, (core_str_t){a_bytes, sizeof a_bytes}, &owner, &digest), OUTSTORE_OK);
    CHECK_EQ_I64(test, second_said, OUTSTORE_BUSY);
    CHECK_EQ_I64(test, outstore_put(&child_real.store, (core_str_t){a_bytes, sizeof a_bytes}, &owner, &digest), OUTSTORE_OK);
    CHECK_EQ_I64(test, outstore_open(&child_real.store, &digest, &descriptor), OUTSTORE_OK);
    CHECK(test, read_matches(descriptor, (const uint8_t *)a_bytes, sizeof a_bytes) && close(descriptor) == 0);
    CHECK(test, !outstore_real_has_tmp(outstore_real_folder(0)));
    outstore_real_close(&child_real);
    outstore_real_close(&parent_real);
    CHECK(test, outstore_real_end());
}

static int64_t hook_stat_size(void *context, int dir_fd, const char *name) {
    outstore_report report;
    const outstore_round round = {.now_s = START_S, .ended = NULL, .ended_count = 0u};
    if (hook_armed) {
        hook_armed = false;
        second_said = outstore_settle(&child_real.store, &round, &report);
    }
    return posix_fs_sys_libc.stat_size(context, dir_fd, name);
}

static void t_a_file_that_goes_while_it_is_listed(ctest_t *test) {
    char a_bytes[LETTER_LEN];
    outindex_digest digest;
    outstore_report report;
    int32_t descriptor = -1;
    const outstore_owner owner = {.workspace = 7u, .edit = 1u, .hour = HOUR, .pinned = false};
    const outstore_round round = {.now_s = START_S, .ended = NULL, .ended_count = 0u};
    memset(a_bytes, 'a', sizeof a_bytes);
    hook_sys = posix_fs_sys_libc;
    hook_sys.fsync = no_sync;
    hook_sys.stat_size = hook_stat_size;
    hook_armed = false;
    second_said = OUTSTORE_ARGUMENT;
    CHECK(test, outstore_real_begin("listed"));
    CHECK(test, outstore_real_open_sys(&parent_real, &hook_sys, NULL) && outstore_real_open(&child_real, 0u, 1048576u));
    CHECK_EQ_I64(test, outstore_put(&parent_real.store, (core_str_t){a_bytes, sizeof a_bytes}, &owner, &digest), OUTSTORE_OK);
    CHECK_EQ_I64(test, outstore_note(&parent_real.store, NULL, 0u), OUTSTORE_OK);
    hook_armed = true;
    CHECK_EQ_I64(test, outstore_settle(&parent_real.store, &round, &report), OUTSTORE_OK);
    CHECK(test, !hook_armed && second_said == OUTSTORE_OK);
    CHECK_EQ_U64(test, outstore_real_count_files(outstore_real_folder(0)), 0u);
    CHECK_EQ_I64(test, outstore_open(&parent_real.store, &digest, &descriptor), OUTSTORE_OK);
    CHECK(test, read_matches(descriptor, (const uint8_t *)a_bytes, sizeof a_bytes) && close(descriptor) == 0);
    outstore_real_close(&child_real);
    outstore_real_close(&parent_real);
    CHECK(test, outstore_real_end());
}

static bool run_rounds(outstore_real *real, int32_t read_pipe, int32_t write_pipe) {
    char mark = 'g';
    outindex_digest digest;
    int32_t descriptor = -1;
    const outstore_owner owner = {.workspace = 7u, .edit = 1u, .hour = HOUR, .pinned = true};
    for (uint32_t round = 0; round < ROUNDS; round++) {
        fill_pattern(round);
        if (write(write_pipe, &mark, 1u) != 1 || read(read_pipe, &mark, 1u) != 1) return false;
        if (outstore_put(&real->store, (core_str_t){(const char *)big_buffer, BIG_BYTES}, &owner, &digest) != OUTSTORE_OK) return false;
        if (outstore_open(&real->store, &digest, &descriptor) != OUTSTORE_OK) return false;
        const bool good = read_matches(descriptor, big_buffer, BIG_BYTES);
        if (close(descriptor) != 0 || !good) return false;
    }
    return true;
}

static bool child_same_rounds(int32_t read_pipe, int32_t write_pipe) {
    const bool fine = outstore_real_open(&child_real, 64u * 1024u * 1024u, 64u * 1024u * 1024u) &&
                      run_rounds(&child_real, read_pipe, write_pipe);
    outstore_real_close(&child_real);
    return fine;
}

static bool child_exited_ok(pid_t child) {
    int32_t status = 0;
    return waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

static pid_t spawn_same_child(int32_t to_child[2], int32_t to_parent[2]) {
    const pid_t child = fork();
    if (child == 0) {
        (void)close(to_child[1]);
        (void)close(to_parent[0]);
        _exit(child_same_rounds(to_child[0], to_parent[1]) ? 0 : 1);
    }
    (void)close(to_child[0]);
    (void)close(to_parent[1]);
    return child;
}

static void t_two_programs_put_the_same(ctest_t *test) {
    int32_t to_child[2];
    int32_t to_parent[2];
    CHECK(test, outstore_real_begin("same") && pipe(to_child) == 0 && pipe(to_parent) == 0);
    const pid_t child = spawn_same_child(to_child, to_parent);
    CHECK(test, child > 0 && outstore_real_open(&parent_real, 64u * 1024u * 1024u, 64u * 1024u * 1024u));
    CHECK(test, run_rounds(&parent_real, to_parent[0], to_child[1]));
    (void)close(to_child[1]);
    (void)close(to_parent[0]);
    CHECK(test, child_exited_ok(child));
    CHECK_EQ_U64(test, outstore_real_count_files(outstore_real_folder(0)), ROUNDS);
    CHECK(test, !outstore_real_has_tmp(outstore_real_folder(0)));
    outstore_real_close(&parent_real);
    CHECK(test, outstore_real_end());
}

CTEST_SUITE("outstore_real",
            {"a_real_folder_and_a_living_child", t_a_real_folder_and_a_living_child},
            {"a_put_waits_for_the_put_of_the_same", t_a_put_waits_for_the_put_of_the_same},
            {"a_file_that_goes_while_it_is_listed", t_a_file_that_goes_while_it_is_listed},
            {"two_programs_put_the_same", t_two_programs_put_the_same})
