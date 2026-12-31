#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include <utime.h>

#include "lib/io/posix_flock/posix_flock.h"
#include "ctest/ctest.h"
#include "tools/eventcopy/tests/ec_test_kit.h"
#include "tools/machinewatch/childrun.h"

extern int32_t symlink(const char *target, const char *linkpath);
extern int32_t lstat(const char *path, struct stat *buf);
extern int32_t dup(int32_t old_fd);
extern int32_t setenv(const char *name, const char *value, int32_t overwrite);
extern int32_t pipe(int32_t fds[2]);
extern pid_t fork(void);

static char aux_path[EC_PATH_ROOM];
static char aux_two[EC_PATH_ROOM];
static char copied_buf[EC_LINE_ROOM];
static char long_blob[3000016];
static char blob_hex[EC_HEX_BYTES];
static char script_buf[2048];
static pflock held_lock;

static void test_room_cleaned_old_rests_gone(ctest_t *test) {
    struct stat info;
    static char old_file[EC_PATH_ROOM];
    static ec_options give_opts;
    static ec_options take_opts;
    CHECK(test, eck_setup("room"));
    (void)tk_join_path(eck_room, "scan-room", aux_path, sizeof aux_path);
    CHECK(test, tk_mkdir_p(aux_path, 0700));
    (void)tk_join_path(aux_path, "eventcopy-old", old_file, sizeof old_file);
    eck_put_text(old_file, "x");
    struct utimbuf old_time = {1, 1};
    CHECK_EQ_I64(test, utime(old_file, &old_time), 0);
    (void)tk_join_path(aux_path, "eventcopy-link", aux_two, sizeof aux_two);
    CHECK_EQ_I64(test, symlink("nowhere", aux_two), 0);
    CHECK(test, eck_add_blob("text", 4u, blob_hex));
    eck_init_opts(&give_opts, eck_src, true);
    eck_init_opts(&take_opts, eck_home, false);
    give_opts.room = aux_path;
    CHECK_EQ_I64(test, eck_run_pair(&give_opts, &take_opts), EC_DONE);
    CHECK_EQ_U64(test, eck_count_prefix(aux_path, "eventcopy-"), 1u);
    CHECK(test, lstat(old_file, &info) != 0);
    CHECK(test, lstat(aux_two, &info) == 0 && S_ISLNK(info.st_mode));
}

static void test_secret_over_two_runs(ctest_t *test) {
    size_t len = 0;
    CHECK(test, eck_setup("tworuns"));
    eck_put_events("one\nsecret", 10u);
    CHECK_EQ_I64(test, eck_copy(true), EC_DONE);
    eck_put_events("one\nsecret-word\n", 16u);
    CHECK_EQ_I64(test, eck_copy(true), EC_FAILED);
    CHECK(test, eck_read_copied(copied_buf, sizeof copied_buf, &len) && strstr(copied_buf, "-word") == NULL);
}

static void test_program_found_in_path(ctest_t *test) {
    static char env_path[2048];
    static ec_cmd_vec vec;
    static ec_options give_opts;
    static ec_options take_opts;
    CHECK(test, eck_setup("inpath"));
    (void)snprintf(env_path, sizeof env_path, "%s:%s", eck_room, getenv("PATH") != NULL ? getenv("PATH") : "");
    CHECK_EQ_I64(test, setenv("PATH", env_path, 1), 0);
    CHECK(test, ec_split_cmd("take home --prove 'env prove'", &vec) && vec.count == 4u);
    eck_init_opts(&give_opts, eck_src, false);
    eck_init_opts(&take_opts, eck_home, false);
    give_opts.prove = "prove";
    take_opts.prove = vec.argv[3];
    CHECK_EQ_I64(test, eck_run_pair(&give_opts, &take_opts), EC_DONE);
    CHECK(test, eck_read_status(eck_buf, sizeof eck_buf) && strstr(eck_buf, "proof=same") != NULL);
}

static void test_second_run_leaves_first_locked(ctest_t *test) {
    struct stat info;
    CHECK(test, eck_setup("locked"));
    CHECK_EQ_I64(test, eck_copy(true), EC_DONE);
    (void)tk_join_path(eck_home, "part/at-work", aux_path, sizeof aux_path);
    eck_put_text(aux_path, "busy");
    (void)tk_join_path(eck_home, "lock", aux_two, sizeof aux_two);
    CHECK(test, pflock_init_real(&held_lock));
    ports_lock_t lock = pflock_port(&held_lock);
    CHECK_EQ_I64(test, lock.ops->acquire(lock.ctx, core_str_from_cstr(aux_two), 1u), PORTS_LOCK_OK);
    CHECK_EQ_I64(test, eck_copy(true), EC_LOCKED);
    CHECK_EQ_I64(test, lock.ops->release(lock.ctx), PORTS_LOCK_OK);
    CHECK(test, stat(aux_path, &info) == 0);
}

static void test_source_ends_at_once_fails(ctest_t *test) {
    CHECK(test, eck_setup("dead"));
    CHECK_EQ_I64(test, eck_run_raw_take("", 0u), EC_FAILED);
}

static void test_broken_proof_is_failure(ctest_t *test) {
    CHECK(test, eck_setup("broken"));
    CHECK_EQ_I64(test, eck_copy(true), EC_DONE);
    eck_put_events("one\ntwo\nbroken\n", 15u);
    CHECK_EQ_I64(test, eck_copy(true), EC_FAILED);
    CHECK(test, eck_read_status(eck_buf, sizeof eck_buf) && strstr(eck_buf, "proof=fails") != NULL);
}

static void test_different_digest_fails(ctest_t *test) {
    static ec_options give_opts;
    static ec_options take_opts;
    CHECK(test, eck_setup("diff"));
    (void)tk_join_path(eck_room, "other", aux_path, sizeof aux_path);
    (void)snprintf(script_buf, sizeof script_buf, "#!/bin/sh\nout=$('%s' \"$1\")\nprintf '%%sx\\n' \"$out\"\n", eck_prove);
    eck_put_script(aux_path, script_buf);
    eck_init_opts(&give_opts, eck_src, false);
    eck_init_opts(&take_opts, eck_home, false);
    give_opts.prove = aux_path;
    CHECK_EQ_I64(test, eck_run_pair(&give_opts, &take_opts), EC_DONE);
    CHECK(test, eck_read_status(eck_buf, sizeof eck_buf) && strstr(eck_buf, "proof=alone") != NULL);
    give_opts.prove = eck_prove;
    (void)snprintf(script_buf, sizeof script_buf,
                   "#!/bin/sh\ndig=$(basename \"$1\" | sha256sum | cut -d' ' -f1)\nprintf 'records=2 torn=0 skipped=0 digest=%%s\\n' \"$dig\"\n");
    eck_put_script(aux_path, script_buf);
    give_opts.prove = aux_path;
    take_opts.prove = aux_path;
    CHECK_EQ_I64(test, eck_run_pair(&give_opts, &take_opts), EC_FAILED);
    CHECK(test, eck_read_status(eck_buf, sizeof eck_buf) && strstr(eck_buf, "proof=differs") != NULL);
}

static void test_side_ends_early_rollback(ctest_t *test) {
    size_t len = 0;
    const char *msg = "{\"answer\":\"more\",\"size\":100,\"sum\":\"0000\",\"proof\":null,\"program\":\"\"}\npart";
    CHECK(test, eck_setup("early"));
    CHECK_EQ_I64(test, eck_copy(true), EC_DONE);
    CHECK_EQ_I64(test, eck_run_raw_take(msg, strlen(msg)), EC_FAILED);
    CHECK(test, eck_read_copied(copied_buf, sizeof copied_buf, &len) && strcmp(copied_buf, "one\ntwo\n") == 0);
}

static void test_silent_source_times_out(ctest_t *test) {
    static ec_options opts;
    CHECK(test, eck_setup("timeout"));
    eck_init_opts(&opts, eck_home, false);
    (void)tk_join_path(eck_room, "slow", aux_path, sizeof aux_path);
    eck_put_text(aux_path, "give cat\ntake cat\nseconds 0\n");
    opts.settings = aux_path;
    CHECK_EQ_I64(test, ec_cmd_join(&opts), EC_FAILED);
}

static void test_age_told_after_half_hour(ctest_t *test) {
    static ec_options opts;
    CHECK(test, eck_setup("age"));
    eck_init_opts(&opts, eck_home, false);
    CHECK_EQ_I64(test, ec_cmd_age(&opts), EC_FAILED);
    CHECK_EQ_I64(test, eck_copy(true), EC_DONE);
    opts.now_s = ECK_NOW_S + 1700;
    CHECK_EQ_I64(test, ec_cmd_age(&opts), EC_DONE);
    opts.now_s = ECK_NOW_S + 1900;
    CHECK_EQ_I64(test, ec_cmd_age(&opts), EC_FAILED);
}

static void test_failed_run_keeps_good_time(ctest_t *test) {
    static ec_options opts;
    CHECK(test, eck_setup("keepgood"));
    CHECK_EQ_I64(test, eck_copy(true), EC_DONE);
    (void)tk_join_path(eck_home, "STATUS", aux_path, sizeof aux_path);
    eck_put_text(aux_path, "ok good=2020-01-02T03:04:05Z events=8 new=8 blobs=0\n");
    eck_put_events("one\ntwo\nbroken\n", 15u);
    CHECK_EQ_I64(test, eck_copy(true), EC_FAILED);
    CHECK(test, eck_read_status(eck_buf, sizeof eck_buf) && strstr(eck_buf, "good=2020-01-02T03:04:05Z ") != NULL);
    eck_init_opts(&opts, eck_home, false);
    opts.now_s = ECK_NOW_S + 1900;
    CHECK_EQ_I64(test, ec_cmd_age(&opts), EC_FAILED);
}

static void test_bad_sum_rolled_back(ctest_t *test) {
    size_t len = 0;
    const char *msg =
        "{\"answer\":\"more\",\"size\":12,"
        "\"sum\":\"0000000000000000000000000000000000000000000000000000000000000000\","
        "\"proof\":null,\"program\":\"\"}\nnew\n";
    CHECK(test, eck_setup("badsum"));
    CHECK_EQ_I64(test, eck_copy(true), EC_DONE);
    CHECK_EQ_I64(test, eck_run_raw_take(msg, strlen(msg)), EC_FAILED);
    CHECK(test, eck_read_status(eck_buf, sizeof eck_buf) && strstr(eck_buf, "differs from the source") != NULL);
    CHECK(test, eck_read_copied(copied_buf, sizeof copied_buf, &len) && strcmp(copied_buf, "one\ntwo\n") == 0);
}

static void test_secret_end_of_long_blob(ctest_t *test) {
    CHECK(test, eck_setup("longend"));
    memset(long_blob, 'x', 3000000u);
    memcpy(long_blob + 3000000u, "secret-word", 11u);
    CHECK(test, eck_add_blob(long_blob, 3000011u, blob_hex));
    CHECK_EQ_I64(test, eck_copy(true), EC_DONE);
    CHECK(test, eck_read_status(eck_buf, sizeof eck_buf) && strstr(eck_buf, "blobs=0 new_blobs=0 held=1") != NULL);
}

static int32_t run_check_capture(ec_options *opts, char *out, size_t cap) {
    static char cap_path[EC_PATH_ROOM];
    size_t len = 0u;
    (void)tk_join_path(eck_room, "check-out", cap_path, sizeof cap_path);
    (void)fflush(stdout);
    int32_t saved = dup(STDOUT_FILENO);
    FILE *file = freopen(cap_path, "wb", stdout);
    int32_t code = file != NULL ? ec_cmd_check(opts) : EC_USAGE;
    (void)fflush(stdout);
    if (saved >= 0) {
        (void)dup2(saved, STDOUT_FILENO);
        (void)close(saved);
    }
    if (!tk_read_text(cap_path, out, cap, &len)) out[0] = '\0';
    return code;
}

static void test_check_rehashes_all_blobs(ctest_t *test) {
    static ec_options opts;
    CHECK(test, eck_setup("check"));
    CHECK(test, eck_add_blob("text", 4u, blob_hex));
    CHECK_EQ_I64(test, eck_copy(true), EC_DONE);
    eck_init_opts(&opts, eck_home, false);
    CHECK_EQ_I64(test, run_check_capture(&opts, copied_buf, sizeof copied_buf), EC_DONE);
    CHECK(test, strstr(copied_buf, "blobs=1 bad=0") != NULL);
    (void)snprintf(aux_path, sizeof aux_path, "%s/blobs/%s", eck_home, blob_hex);
    CHECK_EQ_I64(test, chmod(aux_path, 0600), 0);
    eck_put_text(aux_path, "rot!");
    CHECK_EQ_I64(test, run_check_capture(&opts, copied_buf, sizeof copied_buf), EC_FAILED);
    CHECK(test, strstr(copied_buf, "blobs=1 bad=1") != NULL);
}

static void test_wrong_settings_refused(ctest_t *test) {
    static const char *const BAD[] = {"give x\n", "give x\ntake y\nother z\n", "give x\ngive x\ntake y\n"};
    static ec_options opts;
    CHECK(test, eck_setup("badset"));
    (void)tk_join_path(eck_room, "bad", aux_path, sizeof aux_path);
    for (size_t idx = 0; idx < sizeof BAD / sizeof BAD[0]; idx++) {
        eck_init_opts(&opts, eck_home, false);
        opts.settings = aux_path;
        eck_put_text(aux_path, BAD[idx]);
        CHECK_EQ_I64(test, ec_cmd_join(&opts), EC_USAGE);
    }
}

CTEST_SUITE(
    "eventcopy_more",
    {"room_cleaned_old_rests_gone", test_room_cleaned_old_rests_gone},
    {"secret_over_two_runs", test_secret_over_two_runs},
    {"program_found_in_path", test_program_found_in_path},
    {"second_run_leaves_first_locked", test_second_run_leaves_first_locked},
    {"source_ends_at_once_fails", test_source_ends_at_once_fails},
    {"broken_proof_is_failure", test_broken_proof_is_failure},
    {"different_digest_fails", test_different_digest_fails},
    {"side_ends_early_rollback", test_side_ends_early_rollback},
    {"silent_source_times_out", test_silent_source_times_out},
    {"age_told_after_half_hour", test_age_told_after_half_hour},
    {"failed_run_keeps_good_time", test_failed_run_keeps_good_time},
    {"bad_sum_rolled_back", test_bad_sum_rolled_back},
    {"secret_end_of_long_blob", test_secret_end_of_long_blob},
    {"check_rehashes_all_blobs", test_check_rehashes_all_blobs},
    {"wrong_settings_refused", test_wrong_settings_refused})
