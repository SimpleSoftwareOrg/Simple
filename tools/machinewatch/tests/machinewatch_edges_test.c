#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#include "ctest/ctest.h"
#include "tools/machinewatch/childrun.h"
#include "tools/machinewatch/tests/mw_test_kit.h"
#include "tools/machinewatch/timerutil.h"

static char rules_buf[2048];
static char extra_path[MW_PATH_ROOM];
static char large_rules[131072];
static char big_err[75000];
static char long_set[MW_TEXT_ROOM];
static char out_buf[MW_LOOK_ROOM];

static void write_raw_script(const char *path, const char *bytes, size_t len) {
    static char hdr[MW_PATH_ROOM + 64];
    (void)snprintf(hdr, sizeof hdr, "#!/bin/sh\ncat '%s.dat'\nexit 1\n", path);
    mwk_put_text(path, hdr);
    (void)snprintf(hdr, sizeof hdr, "%s.dat", path);
    mwk_put_bytes(hdr, bytes, len);
    (void)chmod(path, 0755);
}

static void test_invalid_utf8_and_c1_cleaned(ctest_t *test) {
    static const char *const RAW[] = {"\x80" "boom\n", "ok\xff" "bad\n", "a\xc2\x85" "b\n", "a\xc0\xaf" "b\n"};
    static const size_t LENS[] = {6u, 7u, 5u, 5u};
    CHECK(test, mwk_setup("utf8"));
    (void)tk_join_path(mwk_room, "bad.sh", extra_path, sizeof extra_path);
    for (size_t idx = 0u; idx < sizeof RAW / sizeof RAW[0]; idx++) {
        write_raw_script(extra_path, RAW[idx], LENS[idx]);
        (void)snprintf(rules_buf, sizeof rules_buf, "ask chk %s", extra_path);
        CHECK(test, mwk_look(rules_buf, (double)MWK_NOW_S));
        CHECK_EQ_U64(test, mwk_ctx.alarm_count, 1u);
    }
    (void)tk_join_path(mwk_room, "cfg", extra_path, sizeof extra_path);
    (void)snprintf(rules_buf, sizeof rules_buf, "state %s\nask \x80sub false\n", mwk_state);
    mwk_put_bytes(extra_path, rules_buf, strlen(rules_buf));
    CHECK(test, mw_settings_load(&mwk_ctx.settings, extra_path));
    CHECK_EQ_I64(test, mw_run_look(&mwk_ctx), MW_DONE);
}

static void test_answer_zero_and_negative(ctest_t *test) {
    static const double VALS[] = {0.0, 0.0001, -1.0};
    CHECK(test, mwk_setup("zeroans"));
    for (size_t idx = 0u; idx < sizeof VALS / sizeof VALS[0]; idx++) {
        (void)snprintf(rules_buf, sizeof rules_buf, "answer %.15g\nask hang sleep 60", VALS[idx]);
        CHECK(test, mwk_look(rules_buf, (double)MWK_NOW_S));
        CHECK_EQ_U64(test, mwk_ctx.alarm_count, 1u);
        (void)snprintf(extra_path, sizeof extra_path, "no answer within %.15g seconds", VALS[idx]);
        CHECK(test, strcmp(mwk_ctx.alarms[0].words, extra_path) == 0);
    }
}

static void test_stderr_last_line_past_64k(ctest_t *test) {
    CHECK(test, mwk_setup("bigerr"));
    (void)tk_join_path(mwk_room, "err.dat", extra_path, sizeof extra_path);
    memset(big_err, 'B', 70000u);
    memcpy(big_err + 70000u, "\nREAL_LAST_LINE\n", 16u);
    mwk_put_bytes(extra_path, big_err, 70016u);
    (void)tk_join_path(mwk_room, "err.sh", rules_buf, sizeof rules_buf);
    (void)snprintf(mwk_buf, 256u, "#!/bin/sh\ncat '%s' >&2\nexit 1\n", extra_path);
    mwk_put_text(rules_buf, mwk_buf);
    (void)chmod(rules_buf, 0755);
    char *argv[2] = {rules_buf, NULL};
    childrun_spec spec = {argv, out_buf, sizeof out_buf, 5000u, false, true, true, NULL, NULL};
    childrun_result res = childrun_run(&spec);
    CHECK(test, res.started && res.code == 1);
    CHECK(test, strstr(out_buf, "REAL_LAST_LINE") != NULL);
}

static void fill_fake_proc(uint32_t idx, int64_t pid, const char *name) {
    mw_proc *proc = &mwk_ctx.procs[idx];
    memset(proc, 0, sizeof *proc);
    proc->pid = pid;
    (void)snprintf(proc->comm, MW_COMM_ROOM, "%s", name);
    (void)snprintf(proc->names[0], MW_COMM_ROOM, "%s", name);
    proc->name_count = 1u;
    proc->age_s = 100.0;
}

static void test_many_procs_over_2048(ctest_t *test) {
    CHECK(test, mwk_setup("manyproc") && MW_MAX_PROCS >= 32768);
    mwk_ctx.alarm_count = 0u;
    mwk_ctx.proc_count = 2101u;
    for (uint32_t idx = 0u; idx < 2100u; idx++) fill_fake_proc(idx, (int64_t)(idx + 1u), "ok");
    fill_fake_proc(2100u, 99999, "badproc");
    (void)tk_join_path(mwk_room, "late.conf", extra_path, sizeof extra_path);
    (void)snprintf(rules_buf, sizeof rules_buf, "state %s\nlate badproc 1\n", mwk_state);
    mwk_put_text(extra_path, rules_buf);
    CHECK(test, mw_settings_load(&mwk_ctx.settings, extra_path));
    mw_check_late(&mwk_ctx);
    CHECK(test, mwk_ctx.alarm_count == 1u && strcmp(mwk_ctx.alarms[0].subject, "badproc 99999") == 0);
}

static void test_many_machines_over_64(ctest_t *test) {
    size_t used = 0u;
    size_t len = 0u;
    CHECK(test, mwk_setup("manymach"));
    used += (size_t)snprintf(large_rules + used, sizeof large_rules - used, "log %s\n", mwk_log);
    for (uint32_t idx = 0u; idx < 66u; idx++) {
        char name[16];
        char body[96];
        (void)snprintf(name, sizeof name, "m%u", idx);
        (void)snprintf(body, sizeof body, "alarm-1\tdisk-low\t/m%u\t1\t\t\tT\t\n", idx);
        mwk_write_told(name, MWK_NOW_S, body, 1u);
        used += (size_t)snprintf(large_rules + used, sizeof large_rules - used, "from m%u cat %s/m%u\n", idx, mwk_room, idx);
    }
    CHECK_EQ_I64(test, mwk_gather(large_rules, MWK_NOW_S), MW_DONE);
    CHECK(test, tk_read_text(mwk_log, mwk_buf, sizeof mwk_buf, &len));
    CHECK(test, strstr(mwk_buf, "\tm0\topen\t") != NULL);
    CHECK(test, strstr(mwk_buf, "\tm64\topen\t") != NULL);
    CHECK(test, strstr(mwk_buf, "\tm65\topen\t") != NULL);
}

static void test_many_table_entries_over_1024(ctest_t *test) {
    static char body[32768];
    size_t len = 0u;
    CHECK(test, mwk_setup("manytab"));
    size_t used = (size_t)snprintf(large_rules, sizeof large_rules, "log %s\n", mwk_log);
    for (uint32_t mach = 0u; mach < 5u; mach++) {
        size_t bused = 0u;
        char name[16];
        (void)snprintf(name, sizeof name, "tm%u", mach);
        for (uint32_t idx = 0u; idx < 220u; idx++) {
            bused += (size_t)snprintf(body + bused, sizeof body - bused, "alarm-1\tdisk-low\t/d%u\t1\t\t\tT\t\n", idx);
        }
        mwk_write_told(name, MWK_NOW_S, body, 220u);
        used += (size_t)snprintf(large_rules + used, sizeof large_rules - used, "from %s cat %s/%s\n", name, mwk_room, name);
    }
    CHECK_EQ_I64(test, mwk_gather(large_rules, MWK_NOW_S), MW_DONE);
    mwk_clear_log();
    CHECK_EQ_I64(test, mwk_gather(large_rules, MWK_NOW_S), MW_DONE);
    CHECK(test, tk_read_text(mwk_log, mwk_buf, sizeof mwk_buf, &len) && len == 0u);
}

static void test_non_numeric_and_abs_also(ctest_t *test) {
    static const char *const BAD[] = {
        "floor / abc\n", "spent abc\n", "late foo abc\n", "silent abc\n",
        "quiet abc\n", "answer abc\n", "held abc\n", "asked abc\n"
    };
    CHECK(test, mwk_setup("numabs"));
    (void)tk_join_path(mwk_room, "cfg", extra_path, sizeof extra_path);
    for (size_t idx = 0u; idx < sizeof BAD / sizeof BAD[0]; idx++) {
        (void)snprintf(rules_buf, sizeof rules_buf, "state %s\n%s", mwk_state, BAD[idx]);
        mwk_put_text(extra_path, rules_buf);
        CHECK(test, !mw_settings_load(&mwk_ctx.settings, extra_path));
    }
    (void)tk_join_path(mwk_room, "abs.conf", extra_path, sizeof extra_path);
    mwk_put_text(extra_path, "ask fromabs false\n");
    (void)snprintf(rules_buf, sizeof rules_buf, "also %s", extra_path);
    CHECK(test, mwk_look(rules_buf, (double)MWK_NOW_S));
    CHECK_EQ_U64(test, mwk_ctx.alarm_count, 1u);
    CHECK(test, strcmp(mwk_ctx.alarms[0].subject, "fromabs") == 0);
}

static void test_non_finite_floats_refused(ctest_t *test) {
    static const char *const BAD_NUMS[] = {"inf", "-inf", "+inf", "infinity", "nan", "-nan", "1e400", " 1", "0x1p2"};
    static const char *const BAD_RULES[] = {
        "answer inf\n", "spent inf\n", "late foo -inf\n",
        "floor / nan\n", "floor / -inf\n", "silent nan\n", "quiet inf\n"
    };
    double val = 0.0;
    CHECK(test, mwk_setup("nonfin"));
    for (size_t idx = 0u; idx < sizeof BAD_NUMS / sizeof BAD_NUMS[0]; idx++) {
        CHECK(test, !timerutil_parse_f64(core_str_from_cstr(BAD_NUMS[idx]), &val));
    }
    CHECK(test, timerutil_parse_f64(core_str_from_cstr("-1.5"), &val) && val == -1.5);
    (void)tk_join_path(mwk_room, "cfg", extra_path, sizeof extra_path);
    for (size_t idx = 0u; idx < sizeof BAD_RULES / sizeof BAD_RULES[0]; idx++) {
        (void)snprintf(rules_buf, sizeof rules_buf, "state %s\n%s", mwk_state, BAD_RULES[idx]);
        mwk_put_text(extra_path, rules_buf);
        CHECK(test, !mw_settings_load(&mwk_ctx.settings, extra_path));
    }
}

static void test_overlong_table_key_refused(ctest_t *test) {
    static char long_key[270];
    static mw_table tab;
    CHECK(test, mwk_setup("longkey"));
    memset(&tab, 0, sizeof tab);
    memset(long_key, 'm', 260u);
    long_key[260] = '\0';
    CHECK(test, !mw_table_set(&tab, long_key, 1));
    CHECK(test, tab.key_too_long && tab.count == 0u && mw_table_find(&tab, long_key) < 0);
    (void)snprintf(rules_buf, sizeof rules_buf, "log %s\nfrom %s true", mwk_log, long_key);
    CHECK_EQ_I64(test, mwk_gather(rules_buf, MWK_NOW_S), MW_USAGE);
    CHECK(test, strstr(mwk_ctx.settings.error, "too long") != NULL);
}

static void test_settings_longer_than_the_room_refused(ctest_t *test) {
    static const char tail[] = "\nfloor / 1000000\n";
    CHECK(test, mwk_setup("longset"));
    (void)tk_join_path(mwk_room, "cfg", extra_path, sizeof extra_path);
    memset(long_set, '#', sizeof long_set);
    memcpy(long_set + sizeof long_set - strlen(tail), tail, strlen(tail));
    mwk_put_bytes(extra_path, long_set, sizeof long_set);
    CHECK(test, !mw_settings_load(&mwk_ctx.settings, extra_path));
    CHECK(test, strstr(mwk_ctx.settings.error, "cannot read") != NULL);
    mwk_put_bytes(extra_path, long_set + 1u, sizeof long_set - 1u);
    (void)mw_settings_load(&mwk_ctx.settings, extra_path);
    CHECK(test, strstr(mwk_ctx.settings.error, "cannot read") == NULL);
}

static void test_stderr_single_line_keeps_tail(ctest_t *test) {
    CHECK(test, mwk_setup("singletail"));
    (void)tk_join_path(mwk_room, "one.dat", extra_path, sizeof extra_path);
    memset(big_err, 'B', 70000u);
    memcpy(big_err + 70000u, "ENDMARK", 7u);
    mwk_put_bytes(extra_path, big_err, 70007u);
    (void)tk_join_path(mwk_room, "one.sh", rules_buf, sizeof rules_buf);
    (void)snprintf(mwk_buf, 256u, "#!/bin/sh\ncat '%s' >&2\nexit 1\n", extra_path);
    mwk_put_text(rules_buf, mwk_buf);
    (void)chmod(rules_buf, 0755);
    char *argv[2] = {rules_buf, NULL};
    childrun_spec spec = {argv, out_buf, sizeof out_buf, 5000u, false, true, true, NULL, NULL};
    childrun_result res = childrun_run(&spec);
    CHECK(test, res.started && res.code == 1 && strstr(out_buf, "ENDMARK") != NULL);
    mw_pick_line(out_buf, true, extra_path, ALARMLINE_WORDS_MOST + 1u);
    CHECK(test, strstr(extra_path, "ENDMARK") != NULL);
}

static void test_stat_ending_in_paren(ctest_t *test) {
    CHECK(test, mwk_setup("statend"));
    (void)snprintf(extra_path, sizeof extra_path, "%s/5", mwk_proc);
    CHECK(test, tk_mkdir_p(extra_path, MWK_DIR_MODE));
    (void)tk_join_path(extra_path, "stat", rules_buf, sizeof rules_buf);
    mwk_put_text(rules_buf, "5 (weird)");
    CHECK(test, mwk_look("late weird 1", (double)MWK_NOW_S));
    CHECK_EQ_U64(test, mwk_ctx.alarm_count, 0u);
}

CTEST_SUITE(
    "machinewatch_edges",
    {"invalid_utf8_and_c1_cleaned", test_invalid_utf8_and_c1_cleaned},
    {"answer_zero_and_negative", test_answer_zero_and_negative},
    {"stderr_last_line_past_64k", test_stderr_last_line_past_64k},
    {"many_procs_over_2048", test_many_procs_over_2048},
    {"many_machines_over_64", test_many_machines_over_64},
    {"many_table_entries_over_1024", test_many_table_entries_over_1024},
    {"non_numeric_and_abs_also", test_non_numeric_and_abs_also},
    {"non_finite_floats_refused", test_non_finite_floats_refused},
    {"overlong_table_key_refused", test_overlong_table_key_refused},
    {"settings_longer_than_the_room_refused", test_settings_longer_than_the_room_refused},
    {"stderr_single_line_keeps_tail", test_stderr_single_line_keeps_tail},
    {"stat_ending_in_paren", test_stat_ending_in_paren})
