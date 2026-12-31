#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "tools/machinewatch/tests/mw_test_kit.h"
#include "tools/machinewatch/timerutil.h"

extern int32_t symlink(const char *target, const char *linkpath);

static char rules_buf[2048];
static char path_one[MW_PATH_ROOM];
static char path_two[MW_PATH_ROOM];
static char big_buf[3072];

static void test_calm_machine_empty_list(ctest_t *test) {
    mwk_proc_spec proc = {5, "sleep", "/bin/sleep\09\0", 13u, 10.0, 0.0};
    CHECK(test, mwk_setup("calm"));
    mwk_add_proc(&proc);
    (void)snprintf(rules_buf, sizeof rules_buf, "floor %s 0\nheld 1\nlate sleep 60\nspent 60\nask fine true", mwk_room);
    CHECK(test, mwk_look(rules_buf, (double)MWK_NOW_S));
    CHECK_EQ_U64(test, mwk_ctx.alarm_count, 0u);
}

static void test_disk_below_floor(ctest_t *test) {
    CHECK(test, mwk_setup("disklow"));
    (void)snprintf(rules_buf, sizeof rules_buf, "floor %s 1000000", mwk_room);
    CHECK(test, mwk_look(rules_buf, (double)MWK_NOW_S));
    CHECK_EQ_U64(test, mwk_ctx.alarm_count, 1u);
    CHECK(test, strcmp(mwk_ctx.alarms[0].kind, "disk-low") == 0);
    CHECK(test, strstr(mwk_ctx.alarms[0].words, "the floor is 1000000 GB") != NULL);
}

static void test_missing_folder_disk_unknown(ctest_t *test) {
    CHECK(test, mwk_setup("diskunk"));
    CHECK(test, mwk_look("floor /nowhere/at/all 1", (double)MWK_NOW_S));
    CHECK_EQ_U64(test, mwk_ctx.alarm_count, 1u);
    CHECK(test, strcmp(mwk_ctx.alarms[0].kind, "disk-unknown") == 0);
    CHECK(test, strcmp(mwk_ctx.alarms[0].subject, "/nowhere/at/all") == 0);
}

static void test_deleted_file_held_counts_once(ctest_t *test) {
    mwk_proc_spec first = {5, "writer", "/bin/writer\0", 12u, 10.0, 0.0};
    mwk_proc_spec second = {6, "other", "/bin/other\0", 11u, 10.0, 0.0};
    CHECK(test, mwk_setup("held"));
    mwk_add_proc(&first);
    mwk_add_proc(&second);
    (void)tk_join_path(mwk_room, "gone (deleted)", path_one, sizeof path_one);
    memset(big_buf, 'x', sizeof big_buf);
    mwk_put_bytes(path_one, big_buf, sizeof big_buf);
    (void)snprintf(path_two, sizeof path_two, "%s/5/fd/3", mwk_proc);
    CHECK_EQ_I64(test, symlink(path_one, path_two), 0);
    (void)snprintf(path_two, sizeof path_two, "%s/6/fd/3", mwk_proc);
    CHECK_EQ_I64(test, symlink(path_one, path_two), 0);
    (void)snprintf(path_two, sizeof path_two, "%s/5/fd/5", mwk_proc);
    CHECK_EQ_I64(test, symlink("/memfd:x (deleted)", path_two), 0);
    (void)tk_join_path(mwk_room, "still-there", path_one, sizeof path_one);
    mwk_put_bytes(path_one, big_buf, sizeof big_buf);
    (void)snprintf(path_two, sizeof path_two, "%s/5/fd/4", mwk_proc);
    CHECK_EQ_I64(test, symlink(path_one, path_two), 0);
    CHECK(test, mwk_look("held 0.000001", (double)MWK_NOW_S));
    CHECK_EQ_U64(test, mwk_ctx.alarm_count, 1u);
    CHECK(test, strcmp(mwk_ctx.alarms[0].kind, "deleted-file") == 0);
    CHECK(test, mwk_look("held 0.1", (double)MWK_NOW_S));
    CHECK_EQ_U64(test, mwk_ctx.alarm_count, 0u);
}

static void test_command_past_limit_no_words(ctest_t *test) {
    mwk_proc_spec first = {5, "clang", "/usr/bin/clang\0--token=abc\0", 27u, 1900.0, 0.0};
    mwk_proc_spec second = {6, "clang", "/usr/bin/clang\0", 15u, 1700.0, 0.0};
    CHECK(test, mwk_setup("late"));
    mwk_add_proc(&first);
    mwk_add_proc(&second);
    CHECK(test, mwk_look("late clang 1800", (double)MWK_NOW_S));
    CHECK_EQ_U64(test, mwk_ctx.alarm_count, 1u);
    CHECK(test, strcmp(mwk_ctx.alarms[0].subject, "clang 5") == 0);
    CHECK(test, strstr(mwk_ctx.look_buf, "abc") == NULL);
    CHECK(test, strstr(mwk_ctx.alarms[0].words, "open for 31 min 40 s, the limit is 30 min 0 s") != NULL);
}

static void test_script_known_by_own_name(ctest_t *test) {
    mwk_proc_spec proc = {5, "node", "/usr/bin/node\0-I\0/srv/slow.js\0x\0", 32u, 100.0, 0.0};
    CHECK(test, mwk_setup("script"));
    mwk_add_proc(&proc);
    CHECK(test, mwk_look("late slow.js 60", (double)MWK_NOW_S));
    CHECK_EQ_U64(test, mwk_ctx.alarm_count, 1u);
    CHECK(test, strcmp(mwk_ctx.alarms[0].subject, "slow.js 5") == 0);
}

static void test_words_behind_script_ignored(ctest_t *test) {
    mwk_proc_spec proc = {5, "bash", "/bin/bash\0build.sh\0clang\0", 25u, 100.0, 99.0};
    CHECK(test, mwk_setup("words"));
    mwk_add_proc(&proc);
    CHECK(test, mwk_look("late clang 60\nspent 60\nfine clang", (double)MWK_NOW_S));
    CHECK_EQ_U64(test, mwk_ctx.alarm_count, 1u);
    CHECK(test, strcmp(mwk_ctx.alarms[0].kind, "command-busy") == 0);
    CHECK(test, strcmp(mwk_ctx.alarms[0].subject, "bash 5") == 0);
}

static void test_busy_command_skips_fine(ctest_t *test) {
    mwk_proc_spec first = {5, "loop", "/bin/loop\0", 10u, 10.0, 7300.0};
    mwk_proc_spec second = {6, "server", "/bin/server\0", 12u, 10.0, 9999.0};
    CHECK(test, mwk_setup("busy"));
    mwk_add_proc(&first);
    mwk_add_proc(&second);
    CHECK(test, mwk_look("spent 7200\nfine server", (double)MWK_NOW_S));
    CHECK_EQ_U64(test, mwk_ctx.alarm_count, 1u);
    CHECK(test, strcmp(mwk_ctx.alarms[0].subject, "loop 5") == 0);
}

static void test_check_says_no_or_missing(ctest_t *test) {
    CHECK(test, mwk_setup("ask"));
    CHECK(test, mwk_look("ask good true\nask bad sh -c 'echo too old; exit 1'\nask gone /nowhere/program", (double)MWK_NOW_S));
    CHECK_EQ_U64(test, mwk_ctx.alarm_count, 2u);
    CHECK(test, strcmp(mwk_ctx.alarms[0].subject, "bad") == 0);
    CHECK(test, strcmp(mwk_ctx.alarms[0].words, "too old") == 0);
    CHECK(test, strcmp(mwk_ctx.alarms[1].subject, "gone") == 0);
    CHECK(test, strstr(mwk_ctx.alarms[1].words, "does not start:") != NULL);
}

static void test_other_watcher_list_taken(ctest_t *test) {
    CHECK(test, mwk_setup("other"));
    (void)tk_join_path(mwk_room, "other", path_one, sizeof path_one);
    mwk_put_text(path_one, "look-1\thwwarn\t5\t1\nalarm-1\tdisk-fills\tone disk 0\t7\t9\t\tA disk fills\tsoon\n");
    (void)snprintf(rules_buf, sizeof rules_buf, "look cat %s", path_one);
    CHECK(test, mwk_look(rules_buf, (double)MWK_NOW_S));
    CHECK_EQ_U64(test, mwk_ctx.alarm_count, 1u);
    CHECK(test, strcmp(mwk_ctx.alarms[0].kind, "disk-fills") == 0);
    CHECK(test, strcmp(mwk_ctx.alarms[0].subject, "one disk 0") == 0);
}

static void test_watcher_fails_or_cut_list(ctest_t *test) {
    static const char *const BAD[] = {"look-1\thwwarn\t5\t\n", "look-1\thwwarn\t5\t2\nalarm-1\tdisk-fills\tone\t7\t\t\tA\t\n", "", "look-1\thwwarn\t5\t0"};
    CHECK(test, mwk_setup("cut"));
    (void)tk_join_path(mwk_room, "cut", path_one, sizeof path_one);
    (void)snprintf(rules_buf, sizeof rules_buf, "look cat %s", path_one);
    for (size_t idx = 0; idx < sizeof BAD / sizeof BAD[0]; idx++) {
        mwk_put_text(path_one, BAD[idx]);
        CHECK(test, mwk_look(rules_buf, (double)MWK_NOW_S));
        CHECK_EQ_U64(test, mwk_ctx.alarm_count, 1u);
        CHECK(test, strcmp(mwk_ctx.alarms[0].kind, "watcher-fails") == 0);
    }
    CHECK(test, mwk_look("look false", (double)MWK_NOW_S));
    CHECK(test, strcmp(mwk_ctx.alarms[0].subject, "false") == 0);
}

static void test_alarm_begin_time_stays(ctest_t *test) {
    mwk_proc_spec proc = {5, "slow", "/bin/slow\0", 10u, 100.0, 0.0};
    CHECK(test, mwk_setup("begin"));
    mwk_add_proc(&proc);
    CHECK(test, mwk_look("late slow 60", (double)MWK_NOW_S));
    CHECK(test, mwk_look("late slow 60", (double)(MWK_NOW_S + 500)));
    CHECK_EQ_U64(test, mwk_ctx.alarms[0].since_ms, (uint64_t)MWK_NOW_S * 1000u);
}

static void test_too_many_alarms_capped(ctest_t *test) {
    CHECK(test, mwk_setup("toomany"));
    for (int32_t pid = 10; pid < 310; pid++) {
        mwk_proc_spec proc = {pid, "slow", "/bin/slow\0", 10u, 100.0, 0.0};
        mwk_add_proc(&proc);
    }
    CHECK(test, mwk_look("late slow 60", (double)MWK_NOW_S));
    CHECK_EQ_U64(test, mwk_ctx.alarm_count, 256u);
    CHECK(test, strcmp(mwk_ctx.alarms[255].kind, "too-many") == 0);
}

static void test_no_command_words_in_alarm(ctest_t *test) {
    mwk_proc_spec first = {5, "bash", "/bin/bash\0-c\0TOKEN=secret2 ./serve\0", 35u, 100.0, 99.0};
    mwk_proc_spec second = {6, "nodetool", "nodetool\0-pw\0secret3\0repair\0", 28u, 100.0, 99.0};
    mwk_proc_spec third = {7, "node", "/usr/bin/node\0/srv/secret4\0", 27u, 10.0, 99.0};
    CHECK(test, mwk_setup("nowords"));
    mwk_add_proc(&first);
    mwk_add_proc(&second);
    mwk_add_proc(&third);
    CHECK(test, mwk_look("late bash 60\nspent 60", (double)MWK_NOW_S));
    CHECK_EQ_U64(test, mwk_ctx.alarm_count, 3u);
    CHECK(test, strstr(mwk_ctx.look_buf, "secret") == NULL);
}

static bool gate_clock_started;

static uint64_t gate_clock_ms(void *ctx) {
    const char *pid_file = (const char *)ctx;
    static char tmp_buf[64];
    size_t len = 0u;
    if (!gate_clock_started) {
        gate_clock_started = true;
        return 1000u;
    }
    if (tk_read_text(pid_file, tmp_buf, sizeof tmp_buf, &len) && memchr(tmp_buf, '\n', len) != NULL) {
        return 2000u;
    }
    return 1000u;
}

static void test_hanging_check_killed_with_child(ctest_t *test) {
    size_t len = 0u;
    CHECK(test, mwk_setup("hang"));
    (void)tk_join_path(mwk_room, "child.pid", path_one, sizeof path_one);
    (void)snprintf(rules_buf, sizeof rules_buf, "sleep 60 & echo $! > %s.t && mv %s.t %s && wait", path_one, path_one, path_one);
    gate_clock_started = false;
    char *argv[4] = {"sh", "-c", rules_buf, NULL};
    childrun_spec spec = {argv, big_buf, sizeof big_buf, 500u, false, true, false, gate_clock_ms, path_one};
    childrun_result ran = childrun_run(&spec);
    CHECK(test, ran.started && ran.timed_out);
    CHECK(test, tk_read_text(path_one, path_two, sizeof path_two, &len) && len > 0u);
    (void)snprintf(rules_buf, sizeof rules_buf, "/proc/%d/stat", (int)strtol(path_two, NULL, 10));
    bool alive = tk_read_text(rules_buf, big_buf, sizeof big_buf, &len) && strstr(big_buf, ") Z ") == NULL;
    CHECK(test, !alive);
}

static void test_nobody_asks_and_tell(ctest_t *test) {
    CHECK(test, mwk_setup("asked"));
    CHECK(test, mwk_look("asked 600", (double)MWK_NOW_S));
    CHECK_EQ_U64(test, mwk_ctx.alarm_count, 0u);
    CHECK(test, mwk_look("asked 600", (double)(MWK_NOW_S + 700)));
    CHECK(test, strcmp(mwk_ctx.alarms[0].kind, "nobody-asks") == 0);
    mwk_ctx.now_s = (double)MWK_NOW_S;
    CHECK_EQ_I64(test, mw_run_tell(&mwk_ctx), MW_DONE);
    CHECK(test, mwk_look("asked 600", (double)(MWK_NOW_S + 500)));
    CHECK_EQ_U64(test, mwk_ctx.alarm_count, 0u);
    CHECK(test, mwk_look("asked 600", (double)(MWK_NOW_S + 700)));
    CHECK(test, strcmp(mwk_ctx.alarms[0].kind, "nobody-asks") == 0);
}

static void test_also_file_optional_rules(ctest_t *test) {
    mwk_proc_spec proc = {5, "slow", "/bin/slow\0", 10u, 100.0, 0.0};
    CHECK(test, mwk_setup("also"));
    mwk_add_proc(&proc);
    CHECK(test, mwk_look("also extra", (double)MWK_NOW_S));
    CHECK_EQ_U64(test, mwk_ctx.alarm_count, 0u);
    (void)tk_join_path(mwk_room, "extra", path_one, sizeof path_one);
    mwk_put_text(path_one, "late slow 60\n");
    CHECK(test, mwk_look("also extra", (double)MWK_NOW_S));
    CHECK_EQ_U64(test, mwk_ctx.alarm_count, 1u);
}

static void test_wrong_settings_refused(ctest_t *test) {
    static const char *const BAD[] = {"floor /\n", "state x y\n", "unknown 5\n", "", "ask name\n"};
    CHECK(test, mwk_setup("badset"));
    (void)tk_join_path(mwk_room, "bad", path_one, sizeof path_one);
    for (size_t idx = 0; idx < sizeof BAD / sizeof BAD[0]; idx++) {
        mwk_put_text(path_one, BAD[idx]);
        CHECK(test, !mw_settings_load(&mwk_ctx.settings, path_one));
    }
}

CTEST_SUITE(
    "machinewatch",
    {"calm_machine_empty_list", test_calm_machine_empty_list},
    {"disk_below_floor", test_disk_below_floor},
    {"missing_folder_disk_unknown", test_missing_folder_disk_unknown},
    {"deleted_file_held_counts_once", test_deleted_file_held_counts_once},
    {"command_past_limit_no_words", test_command_past_limit_no_words},
    {"script_known_by_own_name", test_script_known_by_own_name},
    {"words_behind_script_ignored", test_words_behind_script_ignored},
    {"busy_command_skips_fine", test_busy_command_skips_fine},
    {"check_says_no_or_missing", test_check_says_no_or_missing},
    {"other_watcher_list_taken", test_other_watcher_list_taken},
    {"watcher_fails_or_cut_list", test_watcher_fails_or_cut_list},
    {"alarm_begin_time_stays", test_alarm_begin_time_stays},
    {"too_many_alarms_capped", test_too_many_alarms_capped},
    {"no_command_words_in_alarm", test_no_command_words_in_alarm},
    {"hanging_check_killed_with_child", test_hanging_check_killed_with_child},
    {"nobody_asks_and_tell", test_nobody_asks_and_tell},
    {"also_file_optional_rules", test_also_file_optional_rules},
    {"wrong_settings_refused", test_wrong_settings_refused})
