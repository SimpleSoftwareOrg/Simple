#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include "lib/io/posix_flock/posix_flock.h"
#include "ctest/ctest.h"
#include "tools/machinewatch/tests/mw_test_kit.h"

static char rules_buf[2048];
static char extra_path[MW_PATH_ROOM];
static char fill_buf[16384];
static pflock held_lock;

static void set_one_from(const char *extra) {
    (void)snprintf(rules_buf, sizeof rules_buf, "%slog %s\nfrom one cat %s/one", extra, mwk_log, mwk_room);
}

static void test_gather_alarm_open_over_once(ctest_t *test) {
    size_t len = 0;
    CHECK(test, mwk_setup("openover"));
    set_one_from("");
    mwk_write_told("one", MWK_NOW_S, "alarm-1\tdisk-low\t/\t1\t\t\tA title\t\n", 1u);
    CHECK_EQ_I64(test, mwk_gather(rules_buf, MWK_NOW_S), MW_DONE);
    CHECK_EQ_I64(test, mwk_gather(rules_buf, MWK_NOW_S + 60), MW_DONE);
    mwk_write_told("one", MWK_NOW_S + 120, "", 0u);
    CHECK_EQ_I64(test, mwk_gather(rules_buf, MWK_NOW_S + 120), MW_DONE);
    CHECK_EQ_I64(test, mwk_gather(rules_buf, MWK_NOW_S + 180), MW_DONE);
    CHECK(test, tk_read_text(mwk_log, mwk_buf, sizeof mwk_buf, &len));
    CHECK_EQ_U64(test, mwk_count_substr(mwk_buf, "\topen\tdisk-low\t/"), 1u);
    CHECK_EQ_U64(test, mwk_count_substr(mwk_buf, "\tover\tdisk-low\t/"), 1u);
}

static void test_gather_quiet_half_hour(ctest_t *test) {
    size_t len = 0;
    CHECK(test, mwk_setup("quiet"));
    set_one_from("");
    mwk_write_told("one", MWK_NOW_S, "alarm-1\tdisk-low\t/\t1\t\t\tA title\t\n", 1u);
    CHECK_EQ_I64(test, mwk_gather(rules_buf, MWK_NOW_S), MW_DONE);
    mwk_write_told("one", MWK_NOW_S, "", 0u);
    CHECK_EQ_I64(test, mwk_gather(rules_buf, MWK_NOW_S), MW_DONE);
    mwk_write_told("one", MWK_NOW_S + 120, "alarm-1\tdisk-low\t/\t1\t\t\tA title\t\n", 1u);
    CHECK_EQ_I64(test, mwk_gather(rules_buf, MWK_NOW_S + 120), MW_DONE);
    mwk_write_told("one", MWK_NOW_S + 120, "", 0u);
    CHECK_EQ_I64(test, mwk_gather(rules_buf, MWK_NOW_S + 120), MW_DONE);
    mwk_write_told("one", MWK_NOW_S + 1860, "alarm-1\tdisk-low\t/\t1\t\t\tA title\t\n", 1u);
    CHECK_EQ_I64(test, mwk_gather(rules_buf, MWK_NOW_S + 1860), MW_DONE);
    CHECK(test, tk_read_text(mwk_log, mwk_buf, sizeof mwk_buf, &len));
    CHECK_EQ_U64(test, mwk_count_substr(mwk_buf, "\topen\tdisk-low\t/"), 2u);
}

static void test_gather_silent_ten_minutes(ctest_t *test) {
    size_t len = 0;
    CHECK(test, mwk_setup("silent"));
    set_one_from("");
    mwk_write_told("one", MWK_NOW_S, "", 0u);
    CHECK_EQ_I64(test, mwk_gather(rules_buf, MWK_NOW_S), MW_DONE);
    CHECK_EQ_I64(test, mwk_gather(rules_buf, MWK_NOW_S + 590), MW_DONE);
    CHECK(test, tk_read_text(mwk_log, mwk_buf, sizeof mwk_buf, &len) && len == 0u);
    CHECK_EQ_I64(test, mwk_gather(rules_buf, MWK_NOW_S + 610), MW_DONE);
    CHECK_EQ_I64(test, mwk_gather(rules_buf, MWK_NOW_S + 700), MW_DONE);
    mwk_write_told("one", MWK_NOW_S + 800, "", 0u);
    CHECK_EQ_I64(test, mwk_gather(rules_buf, MWK_NOW_S + 800), MW_DONE);
    CHECK(test, tk_read_text(mwk_log, mwk_buf, sizeof mwk_buf, &len));
    CHECK_EQ_U64(test, mwk_count_substr(mwk_buf, "\topen\tmachine-silent\tone"), 1u);
    CHECK_EQ_U64(test, mwk_count_substr(mwk_buf, "\tover\tmachine-silent\tone"), 1u);
}

static void check_skew_dir(ctest_t *test, int64_t hours) {
    size_t len = 0u;
    int64_t start_s = MWK_NOW_S + hours;
    (void)tk_join_path(mwk_state, "told", extra_path, sizeof extra_path);
    (void)unlink(extra_path);
    mwk_clear_log();
    mwk_write_told("one", MWK_NOW_S + hours * 3600, "", 0u);
    CHECK_EQ_I64(test, mwk_gather(rules_buf, start_s), MW_DONE);
    CHECK_EQ_I64(test, mwk_gather(rules_buf, start_s + 500), MW_DONE);
    CHECK(test, tk_read_text(mwk_log, mwk_buf, sizeof mwk_buf, &len) && len == 0u);
    CHECK_EQ_I64(test, mwk_gather(rules_buf, start_s + 700), MW_DONE);
    mwk_write_told("one", MWK_NOW_S + hours * 3600 + 5, "", 0u);
    CHECK_EQ_I64(test, mwk_gather(rules_buf, start_s + 800), MW_DONE);
    CHECK(test, tk_read_text(mwk_log, mwk_buf, sizeof mwk_buf, &len));
    CHECK_EQ_U64(test, mwk_count_substr(mwk_buf, "\topen\tmachine-silent\tone"), 1u);
    CHECK_EQ_U64(test, mwk_count_substr(mwk_buf, "\tover\tmachine-silent\tone"), 1u);
}

static void test_gather_clock_skew_silence(ctest_t *test) {
    CHECK(test, mwk_setup("skew"));
    set_one_from("");
    check_skew_dir(test, 24);
    check_skew_dir(test, -24);
}

static void test_gather_custom_limits(ctest_t *test) {
    size_t len = 0;
    CHECK(test, mwk_setup("limits"));
    set_one_from("silent 60\nquiet 60\n");
    mwk_write_told("one", MWK_NOW_S, "", 0u);
    CHECK_EQ_I64(test, mwk_gather(rules_buf, MWK_NOW_S), MW_DONE);
    CHECK_EQ_I64(test, mwk_gather(rules_buf, MWK_NOW_S + 90), MW_DONE);
    mwk_write_told("one", MWK_NOW_S + 91, "", 0u);
    CHECK_EQ_I64(test, mwk_gather(rules_buf, MWK_NOW_S + 91), MW_DONE);
    CHECK_EQ_I64(test, mwk_gather(rules_buf, MWK_NOW_S + 170), MW_DONE);
    CHECK(test, tk_read_text(mwk_log, mwk_buf, sizeof mwk_buf, &len));
    CHECK_EQ_U64(test, mwk_count_substr(mwk_buf, "\topen\tmachine-silent\tone"), 2u);
}

static void test_gather_bad_list_hides_none(ctest_t *test) {
    size_t len = 0;
    CHECK(test, mwk_setup("badlist"));
    (void)tk_join_path(mwk_room, "one", extra_path, sizeof extra_path);
    mwk_put_text(extra_path, "look-1\tw\t5\t\n");
    mwk_write_told("two", MWK_NOW_S, "alarm-1\tdisk-low\t/\t1\t\t\tA title\t\n", 1u);
    (void)snprintf(rules_buf, sizeof rules_buf, "log %s\nfrom one cat %s/one\nfrom two cat %s/two", mwk_log, mwk_room, mwk_room);
    CHECK_EQ_I64(test, mwk_gather(rules_buf, MWK_NOW_S), MW_DONE);
    CHECK(test, tk_read_text(mwk_log, mwk_buf, sizeof mwk_buf, &len));
    CHECK(test, strstr(mwk_buf, "two\topen\tdisk-low\t/") != NULL);
}

static void test_gather_too_many_no_over(ctest_t *test) {
    size_t len = 0;
    CHECK(test, mwk_setup("gtoomany"));
    set_one_from("");
    mwk_write_told("one", MWK_NOW_S, "alarm-1\tdisk-low\t/\t1\t\t\tA title\t\n", 1u);
    CHECK_EQ_I64(test, mwk_gather(rules_buf, MWK_NOW_S), MW_DONE);
    mwk_write_told("one", MWK_NOW_S + 60, "alarm-1\ttoo-many\tmachinewatch\t1\t\t\tMore\t\n", 1u);
    CHECK_EQ_I64(test, mwk_gather(rules_buf, MWK_NOW_S + 60), MW_DONE);
    CHECK(test, tk_read_text(mwk_log, mwk_buf, sizeof mwk_buf, &len));
    CHECK(test, strstr(mwk_buf, "too-many") != NULL);
    CHECK(test, strstr(mwk_buf, "\tover\tdisk-low") == NULL);
}

static void test_gather_memory_blocked_no_log(ctest_t *test) {
    struct stat info;
    CHECK(test, mwk_setup("memblk"));
    set_one_from("");
    mwk_write_told("one", MWK_NOW_S, "alarm-1\tdisk-low\t/\t1\t\t\tA title\t\n", 1u);
    (void)tk_join_path(mwk_state, "told.next", extra_path, sizeof extra_path);
    CHECK_EQ_I64(test, mkdir(extra_path, MWK_DIR_MODE), 0);
    CHECK_EQ_I64(test, mwk_gather(rules_buf, MWK_NOW_S), MW_USAGE);
    CHECK(test, stat(mwk_log, &info) != 0);
    CHECK_EQ_I64(test, rmdir(extra_path), 0);
    CHECK_EQ_I64(test, mwk_gather(rules_buf, MWK_NOW_S), MW_DONE);
}

static void test_gather_half_line_preserved(ctest_t *test) {
    size_t len = 0;
    CHECK(test, mwk_setup("half"));
    set_one_from("");
    mwk_put_text(mwk_log, "2027-");
    mwk_write_told("one", MWK_NOW_S, "alarm-1\tdisk-low\t/\t1\t\t\tA title\t\n", 1u);
    CHECK_EQ_I64(test, mwk_gather(rules_buf, MWK_NOW_S), MW_DONE);
    CHECK(test, tk_read_text(mwk_log, mwk_buf, sizeof mwk_buf, &len));
    CHECK(test, strstr(mwk_buf, "2027-\n2027-01-15T08:00:00Z\tone\topen\tdisk-low") != NULL);
}

static void test_gather_efbig_leaves_nothing(ctest_t *test) {
    struct stat info;
    CHECK(test, mwk_setup("efbig"));
    set_one_from("");
    size_t used = 0;
    for (uint32_t idx = 0; idx < 100u; idx++) {
        used += (size_t)snprintf(fill_buf + used, sizeof fill_buf - used, "alarm-1\tdisk-low\t/%u\t1\t\t\tA title\t\n", idx);
    }
    mwk_write_told("one", MWK_NOW_S, fill_buf, 100u);
    memset(fill_buf, 'x', 99u);
    fill_buf[99] = '\n';
    mwk_put_bytes(mwk_log, fill_buf, 100u);
    pid_t child = fork();
    if (child == 0) {
        struct rlimit lim = {2048u, 2048u};
        (void)signal(SIGXFSZ, SIG_IGN);
        (void)setrlimit(RLIMIT_FSIZE, &lim);
        _exit(mwk_gather(rules_buf, MWK_NOW_S));
    }
    int32_t status = 0;
    CHECK(test, child > 0 && waitpid(child, &status, 0) == child);
    CHECK(test, WIFEXITED(status) && WEXITSTATUS(status) == MW_USAGE);
    CHECK(test, stat(mwk_log, &info) == 0 && info.st_size == 100);
}

static void test_gather_unchanged_list_silent(ctest_t *test) {
    size_t len = 0;
    CHECK(test, mwk_setup("same"));
    set_one_from("");
    mwk_write_told("one", MWK_NOW_S, "alarm-1\tdisk-low\t/\t1\t\t\tA title\t\n", 1u);
    CHECK_EQ_I64(test, mwk_gather(rules_buf, MWK_NOW_S), MW_DONE);
    CHECK_EQ_I64(test, mwk_gather(rules_buf, MWK_NOW_S + 700), MW_DONE);
    CHECK(test, tk_read_text(mwk_log, mwk_buf, sizeof mwk_buf, &len));
    CHECK(test, strstr(mwk_buf, "\topen\tmachine-silent\tone") != NULL);
}

static void test_gather_two_at_once_locked(ctest_t *test) {
    CHECK(test, mwk_setup("lock"));
    set_one_from("");
    mwk_write_told("one", MWK_NOW_S, "", 0u);
    CHECK_EQ_I64(test, mwk_gather(rules_buf, MWK_NOW_S), MW_DONE);
    (void)tk_join_path(mwk_state, "lock", extra_path, sizeof extra_path);
    CHECK(test, pflock_init_real(&held_lock));
    ports_lock_t lock = pflock_port(&held_lock);
    CHECK_EQ_I64(test, lock.ops->acquire(lock.ctx, core_str_from_cstr(extra_path), 1u), PORTS_LOCK_OK);
    CHECK_EQ_I64(test, mwk_gather(rules_buf, MWK_NOW_S), MW_LOCKED);
    CHECK_EQ_I64(test, lock.ops->release(lock.ctx), PORTS_LOCK_OK);
}

static void test_gather_never_answered_silent(ctest_t *test) {
    size_t len = 0;
    CHECK(test, mwk_setup("never"));
    mwk_write_told("two", MWK_NOW_S, "", 0u);
    (void)snprintf(rules_buf, sizeof rules_buf, "log %s\nfrom one cat %s/one\nfrom two cat %s/two", mwk_log, mwk_room, mwk_room);
    CHECK_EQ_I64(test, mwk_gather(rules_buf, MWK_NOW_S), MW_DONE);
    mwk_write_told("two", MWK_NOW_S + 610, "", 0u);
    CHECK_EQ_I64(test, mwk_gather(rules_buf, MWK_NOW_S + 610), MW_DONE);
    CHECK(test, tk_read_text(mwk_log, mwk_buf, sizeof mwk_buf, &len));
    CHECK(test, strstr(mwk_buf, "\topen\tmachine-silent\tone") != NULL);
}

static void test_gather_silent_alarms_stay_open(ctest_t *test) {
    size_t len = 0;
    CHECK(test, mwk_setup("stay"));
    set_one_from("");
    mwk_write_told("one", MWK_NOW_S, "alarm-1\tdisk-low\t/\t1\t\t\tA title\t\n", 1u);
    CHECK_EQ_I64(test, mwk_gather(rules_buf, MWK_NOW_S), MW_DONE);
    (void)tk_join_path(mwk_room, "one", extra_path, sizeof extra_path);
    (void)unlink(extra_path);
    CHECK_EQ_I64(test, mwk_gather(rules_buf, MWK_NOW_S + 60), MW_DONE);
    CHECK_EQ_I64(test, mwk_gather(rules_buf, MWK_NOW_S + 700), MW_DONE);
    CHECK(test, tk_read_text(mwk_log, mwk_buf, sizeof mwk_buf, &len));
    CHECK(test, strstr(mwk_buf, "\topen\tmachine-silent\tone") != NULL);
    CHECK(test, strstr(mwk_buf, "\tover\tdisk-low\t/") == NULL);
}

static void test_gather_needs_log_and_from(ctest_t *test) {
    CHECK(test, mwk_setup("needs"));
    (void)snprintf(rules_buf, sizeof rules_buf, "log %s", mwk_log);
    CHECK_EQ_I64(test, mwk_gather(rules_buf, MWK_NOW_S), MW_USAGE);
}

CTEST_SUITE(
    "machinewatch_more",
    {"gather_alarm_open_over_once", test_gather_alarm_open_over_once},
    {"gather_quiet_half_hour", test_gather_quiet_half_hour},
    {"gather_silent_ten_minutes", test_gather_silent_ten_minutes},
    {"gather_clock_skew_silence", test_gather_clock_skew_silence},
    {"gather_custom_limits", test_gather_custom_limits},
    {"gather_bad_list_hides_none", test_gather_bad_list_hides_none},
    {"gather_too_many_no_over", test_gather_too_many_no_over},
    {"gather_memory_blocked_no_log", test_gather_memory_blocked_no_log},
    {"gather_half_line_preserved", test_gather_half_line_preserved},
    {"gather_efbig_leaves_nothing", test_gather_efbig_leaves_nothing},
    {"gather_unchanged_list_silent", test_gather_unchanged_list_silent},
    {"gather_two_at_once_locked", test_gather_two_at_once_locked},
    {"gather_never_answered_silent", test_gather_never_answered_silent},
    {"gather_silent_alarms_stay_open", test_gather_silent_alarms_stay_open},
    {"gather_needs_log_and_from", test_gather_needs_log_and_from})
