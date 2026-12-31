#include <dirent.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include <utime.h>

#include "ctest/ctest.h"
#include "tools/eventcopy/tests/ec_test_kit.h"
#include "tools/machinewatch/childrun.h"

extern int32_t pipe(int32_t fds[2]);
extern pid_t fork(void);
extern int32_t lstat(const char *path, struct stat *buf);
extern int32_t dup(int32_t old_fd);
extern int32_t symlink(const char *target, const char *linkpath);

static char aux_path[EC_PATH_ROOM];
static char aux_sub[EC_PATH_ROOM];
static char copied_buf[EC_LINE_ROOM];
static char blob_hex[EC_HEX_BYTES];
static char err_out[1024];

static ec_ask_msg big_send_ask;
static ec_ask_msg big_recv_ask;

static void fill_blob_id(uint8_t out[SHA256_BYTES], uint32_t num) {
    memset(out, 0, SHA256_BYTES);
    out[28] = (uint8_t)((num >> 24) & 0xffu);
    out[29] = (uint8_t)((num >> 16) & 0xffu);
    out[30] = (uint8_t)((num >> 8) & 0xffu);
    out[31] = (uint8_t)(num & 0xffu);
}

static void write_ask_child(int32_t write_fd, uint32_t count) {
    static char err_buf[EC_ERR_ROOM];
    big_send_ask.have = 42u;
    memset(big_send_ask.sum, 'a', EC_BLOB_LEN);
    big_send_ask.sum[EC_BLOB_LEN] = '\0';
    big_send_ask.blobs.count = count;
    for (uint32_t idx = 0u; idx < count; idx++) fill_blob_id(big_send_ask.blobs.ids[idx], idx);
    bool good = ec_write_ask(write_fd, &big_send_ask, err_buf);
    (void)close(write_fd);
    _exit(good ? 0 : 1);
}

static bool check_many_ask(const uint8_t check_id[SHA256_BYTES]) {
    return big_recv_ask.have == 42u && big_recv_ask.blobs.count == 8192u &&
           ec_blob_contains(&big_recv_ask.blobs, check_id);
}

static void test_many_blobs_over_4096(ctest_t *test) {
    static char err_buf[EC_ERR_ROOM];
    uint8_t check_id[SHA256_BYTES];
    int32_t pipe_fd[2];
    int32_t status = 0;
    CHECK(test, EC_MAX_BLOBS >= 262144);
    CHECK(test, pipe(pipe_fd) == 0);
    pid_t child = fork();
    if (child == 0) {
        (void)close(pipe_fd[0]);
        write_ask_child(pipe_fd[1], 8192u);
    }
    (void)close(pipe_fd[1]);
    ec_reset_reader();
    err_buf[0] = '\0';
    CHECK(test, ec_read_ask(pipe_fd[0], &big_recv_ask, err_buf));
    (void)close(pipe_fd[0]);
    (void)waitpid(child, &status, 0);
    fill_blob_id(check_id, 8191u);
    CHECK(test, child > 0);
    CHECK(test, WIFEXITED(status));
    CHECK_EQ_I64(test, WEXITSTATUS(status), 0);
    CHECK(test, check_many_ask(check_id));
}

static void write_overflow_ask_child(int32_t write_fd) {
    static char line[96];
    const char *head = "{\"have\":0,\"sum\":\"0000\",\"blobs\":[";
    (void)tk_write_all(write_fd, head, strlen(head));
    for (uint32_t idx = 0u; idx <= EC_MAX_BLOBS; idx++) {
        uint8_t raw[SHA256_BYTES];
        char hex[EC_HEX_BYTES];
        fill_blob_id(raw, idx);
        ec_hex_of(raw, hex);
        int32_t len = snprintf(line, sizeof line, "%s\"%s\"", idx > 0u ? "," : "", hex);
        if (len <= 0 || !tk_write_all(write_fd, line, (size_t)len)) break;
    }
    (void)tk_write_all(write_fd, "]}\n", 3u);
    (void)close(write_fd);
    _exit(0);
}

static void test_ask_blob_overflow_refused(ctest_t *test) {
    static char err_buf[EC_ERR_ROOM];
    int32_t pipe_fd[2];
    int32_t status = 0;
    CHECK(test, pipe(pipe_fd) == 0);
    pid_t child = fork();
    if (child == 0) {
        (void)close(pipe_fd[0]);
        write_overflow_ask_child(pipe_fd[1]);
    }
    (void)close(pipe_fd[1]);
    ec_reset_reader();
    err_buf[0] = '\0';
    CHECK(test, !ec_read_ask(pipe_fd[0], &big_recv_ask, err_buf));
    (void)close(pipe_fd[0]);
    CHECK(test, child > 0 && waitpid(child, &status, 0) == child);
    CHECK(test, strstr(err_buf, "262145") != NULL);
}

static void run_take_broken_stdout_child(const char *home) {
    static ec_options opts;
    int32_t pipe_fd[2];
    if (pipe(pipe_fd) != 0) _exit(99);
    (void)close(pipe_fd[0]);
    eck_init_opts(&opts, home, false);
    opts.custom_fds = true;
    opts.in_fd = STDIN_FILENO;
    opts.out_fd = pipe_fd[1];
    int32_t code = ec_cmd_take(&opts);
    (void)close(pipe_fd[1]);
    _exit(code);
}

static void test_sigpipe_take_writes_status(ctest_t *test) {
    int32_t status = 0;
    CHECK(test, eck_setup("sigtake"));
    pid_t child = fork();
    if (child == 0) run_take_broken_stdout_child(eck_home);
    CHECK(test, child > 0 && waitpid(child, &status, 0) == child);
    CHECK(test, WIFEXITED(status) && WEXITSTATUS(status) == EC_FAILED);
    CHECK(test, eck_read_status(eck_buf, sizeof eck_buf));
    CHECK(test, strncmp(eck_buf, "FAIL ", 5u) == 0);
}

static bool wait_clock_started;

static uint64_t wait_pidfile_clock(void *ctx) {
    const char *pid_file = (const char *)ctx;
    static char tmp_buf[64];
    size_t len = 0u;
    if (!wait_clock_started) {
        wait_clock_started = true;
        return 1000u;
    }
    if (tk_read_text(pid_file, tmp_buf, sizeof tmp_buf, &len) && memchr(tmp_buf, '\n', len) != NULL) {
        return 2000u;
    }
    return 1000u;
}

static void run_pump_closed_stderr_child(const char *noisy_path) {
    int32_t pipe_fd[2];
    if (pipe(pipe_fd) != 0) _exit(99);
    (void)close(pipe_fd[0]);
    (void)dup2(pipe_fd[1], STDERR_FILENO);
    (void)close(pipe_fd[1]);
    wait_clock_started = false;
    char *give_argv[2] = {(char *)(uintptr_t)noisy_path, NULL};
    char *take_argv[2] = {"cat", NULL};
    childrun_pair pair = {give_argv, take_argv, 500u, NULL, false, wait_pidfile_clock, aux_sub};
    _exit(childrun_pump(&pair));
}

static bool child_pid_dead(const char *pid_file) {
    size_t len = 0u;
    if (!tk_read_text(pid_file, copied_buf, sizeof copied_buf, &len) || len == 0u) return false;
    (void)snprintf(aux_path, sizeof aux_path, "/proc/%d/stat", (int)strtol(copied_buf, NULL, 10));
    return !(tk_read_text(aux_path, err_out, sizeof err_out, &len) && strstr(err_out, ") Z ") == NULL);
}

static void test_sigpipe_join_kills_grandchild(ctest_t *test) {
    int32_t status = 0;
    CHECK(test, eck_setup("sigjoin"));
    (void)tk_join_path(eck_room, "gc.pid", aux_sub, sizeof aux_sub);
    (void)tk_join_path(eck_room, "noisy", aux_path, sizeof aux_path);
    (void)snprintf(copied_buf, sizeof copied_buf,
                   "#!/bin/sh\necho err >&2\nsleep 60 &\necho $! > '%s.t' && mv '%s.t' '%s'\nwait\n",
                   aux_sub, aux_sub, aux_sub);
    eck_put_script(aux_path, copied_buf);
    pid_t child = fork();
    if (child == 0) run_pump_closed_stderr_child(aux_path);
    CHECK(test, child > 0 && waitpid(child, &status, 0) == child);
    CHECK(test, WIFEXITED(status) && WEXITSTATUS(status) == EC_FAILED);
    CHECK(test, child_pid_dead(aux_sub));
}

static void test_log_blocked_no_initial_status(ctest_t *test) {
    static ec_options opts;
    CHECK(test, eck_setup("logblk1"));
    (void)tk_join_path(eck_home, "log", aux_path, sizeof aux_path);
    CHECK_EQ_I64(test, mkdir(aux_path, 0700), 0);
    CHECK_EQ_I64(test, eck_copy(false), EC_FAILED);
    CHECK(test, !eck_read_status(eck_buf, sizeof eck_buf));
    eck_init_opts(&opts, eck_home, false);
    CHECK_EQ_I64(test, ec_cmd_age(&opts), EC_FAILED);
    CHECK_EQ_I64(test, rmdir(aux_path), 0);
}

static void test_log_blocked_keeps_old_status(ctest_t *test) {
    static ec_options opts;
    static ec_options give_opts;
    CHECK(test, eck_setup("logblk2"));
    CHECK_EQ_I64(test, eck_copy(false), EC_DONE);
    CHECK(test, eck_read_status(eck_buf, sizeof eck_buf));
    CHECK_EQ_I64(test, strncmp(eck_buf, "ok ", 3u), 0);
    (void)tk_join_path(eck_home, "log", aux_path, sizeof aux_path);
    CHECK_EQ_I64(test, unlink(aux_path), 0);
    CHECK_EQ_I64(test, mkdir(aux_path, 0700), 0);
    eck_init_opts(&give_opts, eck_src, false);
    eck_init_opts(&opts, eck_home, false);
    opts.now_s = ECK_NOW_S + 120;
    CHECK_EQ_I64(test, eck_run_pair(&give_opts, &opts), EC_FAILED);
    CHECK(test, eck_read_status(err_out, sizeof err_out));
    CHECK_EQ_I64(test, strcmp(err_out, eck_buf), 0);
    CHECK_EQ_I64(test, rmdir(aux_path), 0);
}

static void test_blocked_status_whole_log_fail(ctest_t *test) {
    static const char *const NAMES[] = {"STATUS.next", "whole.next", "log"};
    for (size_t idx = 0u; idx < sizeof NAMES / sizeof NAMES[0]; idx++) {
        CHECK(test, eck_setup("blocked"));
        (void)tk_join_path(eck_home, NAMES[idx], aux_path, sizeof aux_path);
        CHECK_EQ_I64(test, mkdir(aux_path, 0700), 0);
        CHECK_EQ_I64(test, eck_copy(false), EC_FAILED);
        CHECK_EQ_I64(test, rmdir(aux_path), 0);
    }
}

static void test_unreadable_blobs_dir_fails(ctest_t *test) {
    static ec_options opts;
    CHECK(test, eck_setup("unreadbl"));
    CHECK(test, eck_add_blob("hi", 2u, blob_hex));
    (void)tk_join_path(eck_src, "blobs", aux_path, sizeof aux_path);
    CHECK_EQ_I64(test, chmod(aux_path, 0), 0);
    int32_t give_rc = eck_copy(false);
    (void)chmod(aux_path, 0700);
    CHECK_EQ_I64(test, give_rc, EC_FAILED);
    CHECK_EQ_I64(test, eck_copy(false), EC_DONE);
    (void)tk_join_path(eck_home, "blobs", aux_sub, sizeof aux_sub);
    CHECK_EQ_I64(test, chmod(aux_sub, 0), 0);
    eck_init_opts(&opts, eck_home, false);
    int32_t check_rc = ec_cmd_check(&opts);
    (void)chmod(aux_sub, 0700);
    CHECK_EQ_I64(test, check_rc, EC_FAILED);
}

static void test_size_less_than_have_refused(ctest_t *test) {
    size_t len = 0u;
    const char *msg =
        "{\"answer\":\"more\",\"size\":4,"
        "\"sum\":\"03ac674216f3e15c761ee1a5e255f067953623c8b388b4459e13f978d7c846f4\","
        "\"proof\":null,\"program\":\"\"}\n";
    CHECK(test, eck_setup("shorter"));
    eck_put_events("1234567\n", 8u);
    CHECK_EQ_I64(test, eck_copy(false), EC_DONE);
    CHECK_EQ_I64(test, eck_run_raw_take(msg, strlen(msg)), EC_FAILED);
    CHECK(test, eck_read_copied(copied_buf, sizeof copied_buf, &len) && len == 8u);
    CHECK(test, eck_read_status(eck_buf, sizeof eck_buf) && strstr(eck_buf, "shorter") != NULL);
}

static void test_badgood_and_most_overflow(ctest_t *test) {
    static ec_options opts;
    int64_t parsed = 0;
    CHECK(test, eck_setup("badgood"));
    (void)tk_join_path(eck_home, "STATUS", aux_path, sizeof aux_path);
    eck_put_text(aux_path, "FAIL at=2027-01-15T08:00:00Z badgood=2099-01-01T00:00:00Z msg\n");
    eck_init_opts(&opts, eck_home, false);
    CHECK_EQ_I64(test, ec_cmd_age(&opts), EC_FAILED);
    CHECK(test, !ec_parse_most("18446744073709551615", &parsed));
    CHECK(test, ec_parse_most("1800", &parsed) && parsed == 1800);
}

static void clear_room_capture(const char *room, char *err_buf, size_t cap) {
    static char err_file[EC_PATH_ROOM];
    static ec_options opts;
    size_t len = 0u;
    eck_init_opts(&opts, eck_src, false);
    opts.room = room;
    opts.quiet_stderr = false;
    (void)tk_join_path(eck_room, "clean-err", err_file, sizeof err_file);
    (void)fflush(stderr);
    int32_t saved = dup(STDERR_FILENO);
    FILE *file = freopen(err_file, "wb", stderr);
    if (file != NULL) ec_clear_room(&opts);
    (void)fflush(stderr);
    if (saved >= 0) {
        (void)dup2(saved, STDERR_FILENO);
        (void)close(saved);
    }
    if (!tk_read_text(err_file, err_buf, cap, &len)) err_buf[0] = '\0';
}

static void test_room_unreadable_and_ro_subdir(ctest_t *test) {
    struct stat info;
    CHECK(test, eck_setup("roomperm"));
    (void)tk_join_path(eck_room, "room", aux_path, sizeof aux_path);
    (void)snprintf(aux_sub, sizeof aux_sub, "%s/eventcopy-mode/sub", aux_path);
    CHECK(test, tk_mkdir_p(aux_sub, 0700));
    (void)snprintf(copied_buf, sizeof copied_buf, "%s/file", aux_sub);
    eck_put_text(copied_buf, "x");
    (void)snprintf(copied_buf, sizeof copied_buf, "%s/eventcopy-mode", aux_path);
    struct utimbuf old_time = {1, 1};
    CHECK_EQ_I64(test, utime(copied_buf, &old_time), 0);
    CHECK_EQ_I64(test, chmod(aux_sub, 0), 0);
    clear_room_capture(aux_path, err_out, sizeof err_out);
    CHECK(test, lstat(aux_sub, &info) == 0 && strstr(err_out, "sub") != NULL);
    CHECK_EQ_I64(test, chmod(aux_sub, 0555), 0);
    clear_room_capture(aux_path, err_out, sizeof err_out);
    CHECK_EQ_I64(test, chmod(aux_sub, 0700), 0);
    CHECK(test, lstat(aux_sub, &info) == 0 && strstr(err_out, "sub") != NULL);
}

static void test_room_deep_dir_left(ctest_t *test) {
    struct stat info;
    struct utimbuf old_time = {1, 1};
    CHECK(test, eck_setup("roomdeep"));
    (void)tk_join_path(eck_room, "room", aux_path, sizeof aux_path);
    (void)snprintf(aux_sub, sizeof aux_sub, "%s/eventcopy-deep", aux_path);
    (void)snprintf(copied_buf, sizeof copied_buf, "%s", aux_sub);
    for (int32_t level = 0; level < 20; level++) {
        size_t cur = strlen(copied_buf);
        (void)snprintf(copied_buf + cur, sizeof copied_buf - cur, "/d%d", level);
    }
    CHECK(test, tk_mkdir_p(copied_buf, 0700));
    (void)snprintf(copied_buf + strlen(copied_buf), sizeof copied_buf - strlen(copied_buf), "/leaf");
    eck_put_text(copied_buf, "x");
    CHECK_EQ_I64(test, utime(aux_sub, &old_time), 0);
    clear_room_capture(aux_path, err_out, sizeof err_out);
    CHECK(test, lstat(aux_sub, &info) == 0 && strstr(err_out, "d0") != NULL);
}

static void setup_symlink_victim(char victim[EC_PATH_ROOM], char precious[EC_PATH_ROOM]) {
    (void)tk_join_path(eck_room, "victim", victim, EC_PATH_ROOM);
    (void)tk_mkdir_p(victim, 0700);
    (void)tk_join_path(victim, "precious", precious, EC_PATH_ROOM);
    eck_put_text(precious, "keep");
}

static void test_room_symlinks_never_followed(ctest_t *test) {
    struct stat info;
    static char victim[EC_PATH_ROOM];
    static char precious[EC_PATH_ROOM];
    struct utimbuf old_time = {1, 1};
    CHECK(test, eck_setup("roomsym"));
    setup_symlink_victim(victim, precious);
    (void)tk_join_path(eck_room, "room", aux_path, sizeof aux_path);
    (void)snprintf(aux_sub, sizeof aux_sub, "%s/eventcopy-parent", aux_path);
    CHECK(test, tk_mkdir_p(aux_sub, 0700));
    (void)snprintf(copied_buf, sizeof copied_buf, "%s/eventcopy-race", aux_path);
    CHECK_EQ_I64(test, symlink(victim, copied_buf), 0);
    (void)snprintf(copied_buf, sizeof copied_buf, "%s/sub", aux_sub);
    CHECK_EQ_I64(test, symlink(victim, copied_buf), 0);
    CHECK_EQ_I64(test, utime(aux_sub, &old_time), 0);
    clear_room_capture(aux_path, err_out, sizeof err_out);
    CHECK(test, lstat(precious, &info) == 0 && lstat(copied_buf, &info) == 0 && S_ISLNK(info.st_mode));
    CHECK(test, strstr(err_out, "eventcopy-race") != NULL && strstr(err_out, "sub") != NULL);
}

static int32_t run_pump_capture_err(const char *script_path, const char *err_file) {
    int32_t saved = dup(STDERR_FILENO);
    FILE *file = freopen(err_file, "wb", stderr);
    char *give_argv[2] = {(char *)(uintptr_t)script_path, NULL};
    char *take_argv[2] = {"true", NULL};
    childrun_pair pair = {give_argv, take_argv, 5000u, NULL, false, NULL, NULL};
    int32_t code = file != NULL ? childrun_pump(&pair) : 1;
    (void)fflush(stderr);
    if (saved >= 0) {
        (void)dup2(saved, STDERR_FILENO);
        (void)close(saved);
    }
    return code;
}

static void test_giver_stderr_not_truncated(ctest_t *test) {
    static char err_file[EC_PATH_ROOM];
    static char script_path[EC_PATH_ROOM];
    static char body[1024];
    size_t len = 0u;
    CHECK(test, eck_setup("longerr"));
    (void)tk_join_path(eck_room, "err.txt", err_file, sizeof err_file);
    (void)tk_join_path(eck_room, "noisy", script_path, sizeof script_path);
    memset(body, 'A', 600u);
    memcpy(body + 600u, "TAIL_MARKER\n", 13u);
    (void)snprintf(copied_buf, sizeof copied_buf, "#!/bin/sh\nprintf '%%s' '%s' >&2\n", body);
    eck_put_script(script_path, copied_buf);
    CHECK_EQ_I64(test, run_pump_capture_err(script_path, err_file), 0);
    CHECK(test, tk_read_text(err_file, err_out, sizeof err_out, &len) && strstr(err_out, "TAIL_MARKER") != NULL);
}

static void test_join_settings_longer_than_the_room(ctest_t *test) {
    static char long_set[EC_CHUNK];
    static const char head[] = "give true\ntake true\n";
    static ec_options opts;
    CHECK(test, eck_setup("longset"));
    (void)tk_join_path(eck_room, "join-long", aux_path, sizeof aux_path);
    memset(long_set, '#', sizeof long_set);
    memcpy(long_set, head, strlen(head));
    memset(&opts, 0, sizeof opts);
    opts.settings = aux_path;
    eck_put_bytes(aux_path, long_set, sizeof long_set - 1u);
    CHECK_EQ_I64(test, ec_cmd_join(&opts), EC_DONE);
    eck_put_bytes(aux_path, long_set, sizeof long_set);
    CHECK_EQ_I64(test, ec_cmd_join(&opts), EC_USAGE);
    CHECK_EQ_STR(test, opts.error, "cannot read settings");
}

CTEST_SUITE(
    "eventcopy_edges",
    {"many_blobs_over_4096", test_many_blobs_over_4096},
    {"ask_blob_overflow_refused", test_ask_blob_overflow_refused},
    {"sigpipe_take_writes_status", test_sigpipe_take_writes_status},
    {"sigpipe_join_kills_grandchild", test_sigpipe_join_kills_grandchild},
    {"log_blocked_no_initial_status", test_log_blocked_no_initial_status},
    {"log_blocked_keeps_old_status", test_log_blocked_keeps_old_status},
    {"blocked_status_whole_log_fail", test_blocked_status_whole_log_fail},
    {"unreadable_blobs_dir_fails", test_unreadable_blobs_dir_fails},
    {"size_less_than_have_refused", test_size_less_than_have_refused},
    {"badgood_and_most_overflow", test_badgood_and_most_overflow},
    {"room_unreadable_and_ro_subdir", test_room_unreadable_and_ro_subdir},
    {"room_deep_dir_left", test_room_deep_dir_left},
    {"room_symlinks_never_followed", test_room_symlinks_never_followed},
    {"join_settings_longer_than_the_room", test_join_settings_longer_than_the_room},
    {"giver_stderr_not_truncated", test_giver_stderr_not_truncated})
