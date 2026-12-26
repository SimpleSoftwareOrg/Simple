#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "tools/lake/sessionplay/sessionplay.h"

static const char *const MACHINES_HEAD = "name\tcpu_milli\tspeed\tmemory_kib\tspace_kib\tdisk_ops\tnet_kib\theld_s\n";
static const char *const PROFILES_HEAD =
    "account\twindow_s\tleft_ppm\tfresh_ppm\thour_ppm\tkind\trest_ms\trest_cpu_milli\trest_memory_kib\trest_space_kib\t"
    "safe_peak_kib\tpeak_kib\tpeak_count\tpeak_ms\tbuild_count\tbuild_ms\tbuild_cpu_milli\tbuild_memory_kib\tbuild_space_kib\n";

static sessionplay_machines g_machines;
static sessionplay_profiles g_profiles;

static uint32_t read_machines_str(const char *text) {
    return sessionplay_read_machines(core_str_from_cstr(text), &g_machines);
}

static uint32_t read_profiles_str(const char *text) {
    return sessionplay_read_profiles(core_str_from_cstr(text), &g_profiles);
}

static void t_valid_machines_and_optional_empty(ctest_t *test) {
    const char *text =
        "name\tcpu_milli\tspeed\tmemory_kib\tspace_kib\tdisk_ops\tnet_kib\theld_s\n"
        "node1\t8000\t1000\t64000\t500000\t\t\t60\n"
        "node2\t4000\t500\t32000\t250000\t200\t1000\t0\n";
    CHECK_EQ_U64(test, read_machines_str(text), 0);
    CHECK_EQ_U64(test, g_machines.count, 2);
    CHECK_EQ_U64(test, g_machines.rows[0].machine.size.processor_milli, 8000);
    CHECK_EQ_U64(test, g_machines.rows[0].machine.size.disk_operations_per_s, 0);
    CHECK_EQ_U64(test, g_machines.rows[0].machine.size.network_kib_per_s, 0);
    CHECK_EQ_U64(test, g_machines.rows[1].machine.speed_milli, 500);
    CHECK_EQ_U64(test, g_machines.rows[1].machine.size.disk_operations_per_s, 200);
    CHECK_EQ_U64(test, g_machines.rows[1].machine.size.network_kib_per_s, 1000);
    CHECK_EQ_U64(test, g_machines.rows[1].machine.held_s, 0);
}

static void check_refused_machine(ctest_t *test, const char *row) {
    static char buf[512];
    size_t head_len = strlen(MACHINES_HEAD);
    size_t row_len = strlen(row);
    memcpy(buf, MACHINES_HEAD, head_len);
    memcpy(buf + head_len, row, row_len + 1u);
    CHECK_EQ_U64(test, read_machines_str(buf), 2);
}

static void check_accepted_machine(ctest_t *test, const char *row) {
    static char buf[512];
    size_t head_len = strlen(MACHINES_HEAD);
    size_t row_len = strlen(row);
    memcpy(buf, MACHINES_HEAD, head_len);
    memcpy(buf + head_len, row, row_len + 1u);
    CHECK_EQ_U64(test, read_machines_str(buf), 0);
}

static void t_refuse_machines_lines(ctest_t *test) {
    CHECK_EQ_U64(test, read_machines_str("wrong\n"), 1);
    check_refused_machine(test, "node1\t999\t1000\t100\t100\t\t\t0\n");
    check_accepted_machine(test, "node1\t4294967294\t100\t4294967294\t4294967294\t4294967294\t4294967294\t4294967294\n");
    check_refused_machine(test, "node1\t4294967295\t1000\t100\t100\t\t\t0\n");
    check_refused_machine(test, "node1\t1000\t99\t100\t100\t\t\t0\n");
    check_refused_machine(test, "node1\t1000\t100001\t100\t100\t\t\t0\n");
    check_refused_machine(test, "node1\t1000\t1000\t0\t100\t\t\t0\n");
    check_refused_machine(test, "node1\t1000\t1000\t4294967295\t100\t\t\t0\n");
    check_refused_machine(test, "node1\t1000\t1000\t100\t0\t\t\t0\n");
    check_refused_machine(test, "node1\t1000\t1000\t100\t4294967295\t\t\t0\n");
    check_refused_machine(test, "node1\t1000\t1000\t100\t100\t4294967295\t\t0\n");
    check_refused_machine(test, "node1\t1000\t1000\t100\t100\t\t4294967295\t0\n");
    check_refused_machine(test, "node1\t1000\t1000\t100\t100\t\t\t4294967295\n");
    check_refused_machine(test, "node1\t1000\t1000\t100\t100\t\t\t\n");
    check_refused_machine(test, "node1\t1000\t1000\t100\t100\t\t\t01\n");
    check_refused_machine(test, "node1\t1000\t1000\t100\t100\t\t\t0");
    check_refused_machine(test, "\t1000\t1000\t100\t100\t\t\t0\n");
    check_accepted_machine(test, "abcdefghijklmnopqrstuvwxyz012345\t1000\t1000\t100\t100\t\t\t0\n");
    check_refused_machine(test, "abcdefghijklmnopqrstuvwxyz0123456\t1000\t1000\t100\t100\t\t\t0\n");
    CHECK_EQ_U64(test,
                 read_machines_str("name\tcpu_milli\tspeed\tmemory_kib\tspace_kib\tdisk_ops\tnet_kib\theld_s\n"
                                   "node1\t1000\t1000\t100\t100\t\t\t0\n"
                                   "node1\t1000\t1000\t100\t100\t\t\t0\n"),
                 3);
}

static void t_valid_profiles(ctest_t *test) {
    const char *text =
        "account\twindow_s\tleft_ppm\tfresh_ppm\thour_ppm\tkind\trest_ms\trest_cpu_milli\trest_memory_kib\trest_space_kib\t"
        "safe_peak_kib\tpeak_kib\tpeak_count\tpeak_ms\tbuild_count\tbuild_ms\tbuild_cpu_milli\tbuild_memory_kib\tbuild_space_kib\n"
        "acct_a\t3600\t1000000\t1000000\t100000\t0\t60000\t100\t500\t100\t2000\t1800\t2\t1000\t1\t5000\t1000\t1000\t200\n"
        "acct_b\t8640000\t0\t0\t1000000000\t7\t86400000\t0\t1\t0\t0\t0\t16\t86400000\t16\t86400000\t0\t0\t0\n";
    CHECK_EQ_U64(test, read_profiles_str(text), 0);
    CHECK_EQ_U64(test, g_profiles.count, 2);
    CHECK_EQ_U64(test, g_profiles.rows[0].window_s, 3600);
    CHECK_EQ_U64(test, g_profiles.rows[0].hour_ppm, 100000);
    CHECK_EQ_U64(test, g_profiles.rows[0].build_count, 1);
    CHECK_EQ_U64(test, g_profiles.rows[1].kind, 7);
    CHECK_EQ_U64(test, g_profiles.rows[1].peak_count, 16);
    CHECK_EQ_U64(test, g_profiles.rows[1].build_count, 16);
}

static void check_refused_profile(ctest_t *test, const char *row) {
    static char buf[512];
    size_t head_len = strlen(PROFILES_HEAD);
    size_t row_len = strlen(row);
    memcpy(buf, PROFILES_HEAD, head_len);
    memcpy(buf + head_len, row, row_len + 1u);
    CHECK_EQ_U64(test, read_profiles_str(buf), 2);
}

static void check_accepted_profile(ctest_t *test, const char *row) {
    static char buf[512];
    size_t head_len = strlen(PROFILES_HEAD);
    size_t row_len = strlen(row);
    memcpy(buf, PROFILES_HEAD, head_len);
    memcpy(buf + head_len, row, row_len + 1u);
    CHECK_EQ_U64(test, read_profiles_str(buf), 0);
}

static void t_refuse_profiles_boundaries(ctest_t *test) {
    CHECK_EQ_U64(test, read_profiles_str("bad\n"), 1);
    check_refused_profile(test, "a\t0\t1\t1\t1\t0\t100\t0\t1\t0\t1\t1\t0\t0\t0\t0\t0\t0\t0\n");
    check_refused_profile(test, "a\t8640001\t1\t1\t1\t0\t100\t0\t1\t0\t1\t1\t0\t0\t0\t0\t0\t0\t0\n");
    check_refused_profile(test, "a\t3600\t1000001\t1\t1\t0\t100\t0\t1\t0\t1\t1\t0\t0\t0\t0\t0\t0\t0\n");
    check_refused_profile(test, "a\t3600\t1\t1000001\t1\t0\t100\t0\t1\t0\t1\t1\t0\t0\t0\t0\t0\t0\t0\n");
    check_refused_profile(test, "a\t3600\t1\t1\t1000000001\t0\t100\t0\t1\t0\t1\t1\t0\t0\t0\t0\t0\t0\t0\n");
    check_refused_profile(test, "a\t3600\t1\t1\t1\t8\t100\t0\t1\t0\t1\t1\t0\t0\t0\t0\t0\t0\t0\n");
    check_refused_profile(test, "a\t3600\t1\t1\t1\t0\t0\t0\t1\t0\t1\t1\t0\t0\t0\t0\t0\t0\t0\n");
    check_refused_profile(test, "a\t3600\t1\t1\t1\t0\t86400001\t0\t1\t0\t1\t1\t0\t0\t0\t0\t0\t0\t0\n");
    check_refused_profile(test, "a\t3600\t1\t1\t1\t0\t100\t0\t0\t0\t1\t1\t0\t0\t0\t0\t0\t0\t0\n");
    check_accepted_profile(test, "a\t3600\t1\t1\t1\t0\t100\t0\t4294967294\t0\t1\t1\t0\t0\t0\t0\t0\t0\t0\n");
    check_refused_profile(test, "a\t3600\t1\t1\t1\t0\t100\t0\t4294967295\t0\t1\t1\t0\t0\t0\t0\t0\t0\t0\n");
    check_refused_profile(test, "a\t3600\t1\t1\t1\t0\t100\t0\t1\t0\t1\t1\t17\t0\t0\t0\t0\t0\t0\n");
    check_refused_profile(test, "a\t3600\t1\t1\t1\t0\t100\t0\t1\t0\t1\t1\t0\t86400001\t0\t0\t0\t0\t0\n");
    check_refused_profile(test, "a\t3600\t1\t1\t1\t0\t100\t0\t1\t0\t1\t1\t0\t0\t1\t0\t0\t0\t0\n");
    check_refused_profile(test, "a\t3600\t1\t1\t1\t0\t100\t0\t1\t0\t1\t1\t0\t0\t1\t86400001\t0\t0\t0\n");
    check_refused_profile(test, "a\t3600\t1\t1\t1\t0\t100\t0\t1\t0\t1\t1\t0\t0\t17\t10\t0\t0\t0\n");
}

static void t_refuse_profiles_names_and_cpu(ctest_t *test) {
    check_refused_profile(test, "\t3600\t1\t1\t1\t0\t100\t0\t1\t0\t1\t1\t0\t0\t0\t0\t0\t0\t0\n");
    check_accepted_profile(test, "abcdefghijklmnopqrstuvwxyz012345\t3600\t1\t1\t1\t0\t100\t0\t1\t0\t1\t1\t0\t0\t0\t0\t0\t0\t0\n");
    check_refused_profile(test, "abcdefghijklmnopqrstuvwxyz0123456\t3600\t1\t1\t1\t0\t100\t0\t1\t0\t1\t1\t0\t0\t0\t0\t0\t0\t0\n");
    check_accepted_profile(test, "a\t3600\t1\t1\t1\t0\t1000\t4294967294\t1\t0\t1\t1\t0\t0\t1\t1000\t4294967294\t0\t0\n");
    check_refused_profile(test, "a\t3600\t1\t1\t1\t0\t1001\t4294967294\t1\t0\t1\t1\t0\t0\t0\t0\t0\t0\t0\n");
    check_refused_profile(test, "a\t3600\t1\t1\t1\t0\t100\t0\t1\t0\t1\t1\t0\t0\t1\t1001\t4294967294\t0\t0\n");
    CHECK_EQ_U64(test,
                 read_profiles_str("account\twindow_s\tleft_ppm\tfresh_ppm\thour_ppm\tkind\trest_ms\trest_cpu_milli\t"
                                   "rest_memory_kib\trest_space_kib\tsafe_peak_kib\tpeak_kib\tpeak_count\tpeak_ms\t"
                                   "build_count\tbuild_ms\tbuild_cpu_milli\tbuild_memory_kib\tbuild_space_kib\n"
                                   "dup\t3600\t1\t1\t1\t0\t100\t0\t1\t0\t1\t1\t0\t0\t0\t0\t0\t0\t0\n"
                                   "dup\t3600\t1\t1\t1\t0\t100\t0\t1\t0\t1\t1\t0\t0\t0\t0\t0\t0\t0\n"),
                 3);
}

static size_t append_profile_row(char *buf, size_t pos, uint32_t index) {
    const char *tail = "\t3600\t1\t1\t1\t0\t100\t0\t1\t0\t1\t1\t0\t0\t0\t0\t0\t0\t0\n";
    size_t tail_len = strlen(tail);
    buf[pos++] = (char)('a' + (index / 26u));
    buf[pos++] = (char)('a' + (index % 26u));
    memcpy(buf + pos, tail, tail_len);
    return pos + tail_len;
}

static void t_row_counts_at_and_above_limit(ctest_t *test) {
    static char text[16384];
    size_t pos = strlen(MACHINES_HEAD);
    memcpy(text, MACHINES_HEAD, pos);
    for (uint32_t index = 0; index < SESSIONPLAY_MACHINES; index++) {
        const char *tail = "\t1000\t1000\t100\t100\t\t\t0\n";
        size_t tail_len = strlen(tail);
        text[pos++] = (char)('a' + index);
        memcpy(text + pos, tail, tail_len);
        pos += tail_len;
    }
    text[pos] = '\0';
    CHECK_EQ_U64(test, read_machines_str(text), 0);
    CHECK_EQ_U64(test, g_machines.count, SESSIONPLAY_MACHINES);
    const char *extra = "Z\t1000\t1000\t100\t100\t\t\t0\n";
    memcpy(text + pos, extra, strlen(extra) + 1u);
    CHECK_EQ_U64(test, read_machines_str(text), SESSIONPLAY_MACHINES + 2u);
    pos = strlen(PROFILES_HEAD);
    memcpy(text, PROFILES_HEAD, pos);
    for (uint32_t index = 0; index < SESSIONPLAY_ACCOUNTS; index++) pos = append_profile_row(text, pos, index);
    text[pos] = '\0';
    CHECK_EQ_U64(test, read_profiles_str(text), 0);
    CHECK_EQ_U64(test, g_profiles.count, SESSIONPLAY_ACCOUNTS);
    pos = append_profile_row(text, pos, SESSIONPLAY_ACCOUNTS);
    text[pos] = '\0';
    CHECK_EQ_U64(test, read_profiles_str(text), SESSIONPLAY_ACCOUNTS + 2u);
}

typedef struct field_limit {
    uint32_t field;
    const char *least;
    const char *below;
    const char *most;
    const char *above;
} field_limit;

static uint32_t read_profile_with(uint32_t changed, const char *value) {
    static const char *const usual[19] = {"a", "1", "0", "0", "0", "0", "1", "0", "1", "0", "0", "0", "0", "0", "1", "1", "0", "0", "0"};
    static char text[1024];
    core_buf_t buf;
    (void)core_buf_init(&buf, text, sizeof text);
    core_buf_put_str(&buf, core_str_from_cstr(PROFILES_HEAD));
    for (uint32_t field = 0; field < 19; field++) {
        if (field != 0) core_buf_put_char(&buf, '\t');
        core_buf_put_str(&buf, core_str_from_cstr(field == changed ? value : usual[field]));
    }
    core_buf_put_char(&buf, '\n');
    return read_profiles_str(core_buf_cstr(&buf));
}

static void t_every_profile_field_at_and_beyond_its_limits(ctest_t *test) {
    static const field_limit limits[] = {{1, "1", "0", "8640000", "8640001"},
                                         {2, "0", "", "1000000", "1000001"},
                                         {3, "0", "", "1000000", "1000001"},
                                         {4, "0", "", "1000000000", "1000000001"},
                                         {5, "0", "", "7", "8"},
                                         {6, "1", "0", "86400000", "86400001"},
                                         {7, "0", "", "4294967294", "4294967295"},
                                         {8, "1", "0", "4294967294", "4294967295"},
                                         {9, "0", "", "4294967294", "4294967295"},
                                         {10, "0", "", "4294967294", "4294967295"},
                                         {11, "0", "", "4294967294", "4294967295"},
                                         {12, "0", "", "16", "17"},
                                         {13, "0", "", "86400000", "86400001"},
                                         {14, "0", "", "16", "17"},
                                         {15, "1", "0", "86400000", "86400001"},
                                         {16, "0", "", "4294967294", "4294967295"},
                                         {17, "0", "", "4294967294", "4294967295"},
                                         {18, "0", "", "4294967294", "4294967295"}};
    for (uint32_t index = 0; index < sizeof limits / sizeof limits[0]; index++) {
        const field_limit *limit = &limits[index];
        CHECK_EQ_U64(test, read_profile_with(limit->field, limit->least), 0);
        CHECK_EQ_U64(test, read_profile_with(limit->field, limit->below), 2);
        CHECK_EQ_U64(test, read_profile_with(limit->field, limit->most), 0);
        CHECK_EQ_U64(test, read_profile_with(limit->field, limit->above), 2);
    }
}

static void t_machine_figures_at_their_limits(ctest_t *test) {
    check_accepted_machine(test, "node1\t1000\t100\t1\t1\t0\t0\t0\n");
    check_accepted_machine(test, "node1\t1000\t100000\t1\t1\t0\t0\t0\n");
}

CTEST_SUITE("sessionplay_read",
            {"valid_machines_and_optional_empty", t_valid_machines_and_optional_empty},
            {"refuse_machines_lines", t_refuse_machines_lines},
            {"valid_profiles", t_valid_profiles},
            {"refuse_profiles_boundaries", t_refuse_profiles_boundaries},
            {"refuse_profiles_names_and_cpu", t_refuse_profiles_names_and_cpu},
            {"row_counts_at_and_above_limit", t_row_counts_at_and_above_limit},
            {"every_profile_field_at_and_beyond_its_limits", t_every_profile_field_at_and_beyond_its_limits},
            {"machine_figures_at_their_limits", t_machine_figures_at_their_limits})
