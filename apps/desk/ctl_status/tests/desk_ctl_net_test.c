#include <string.h>

#include "apps/desk/ctl_status/desk_ctl_status.h"
#include "ctest/ctest.h"
#include "lib/sim/simfs/simfs.h"

enum {
    DESK_NET_TEST_STORAGE_BYTES = 8192,
    DESK_NET_TEST_FILE_LIMIT = 1024
};

typedef struct desk_net_test_stat {
    desk_ctl_stat_rc result;
    int64_t mtime_sec;
} desk_net_test_stat;

typedef struct desk_net_test_case {
    const char *text;
    uint8_t write;
    uint8_t reserved[7];
    int64_t now_sec;
    int64_t mtime_sec;
    desk_ctl_stat_rc stat_rc;
} desk_net_test_case;

static simfs_t desk_net_test_fs;
static _Alignas(16) unsigned char desk_net_test_mem[DESK_NET_TEST_STORAGE_BYTES];
static char desk_net_test_out[256];

static desk_ctl_stat_rc desk_net_test_probe(void *context, const char *path,
                                            desk_ctl_stat_info *out_info) {
    desk_net_test_stat *stat = context;
    (void)path;
    memset(out_info, 0, sizeof *out_info);
    out_info->mtime_sec = stat->mtime_sec;
    return stat->result;
}

static const desk_ctl_stat_ops desk_net_test_ops = {.probe = desk_net_test_probe};

static bool desk_net_test_init(void) {
    return simfs_init(&desk_net_test_fs, desk_net_test_mem, sizeof desk_net_test_mem, 4u,
                      DESK_NET_TEST_FILE_LIMIT);
}

static bool desk_net_test_write(const char *text) {
    ports_kfs_t port = simfs_port(&desk_net_test_fs);
    return port.ops->replace(port.ctx, core_str_from_cstr("refused"), text, strlen(text),
                             0644u) == PORTS_KFS_OK;
}

static core_str_t desk_net_test_run(const desk_net_test_case *test_case) {
    desk_net_test_stat stat = {.result = test_case->stat_rc, .mtime_sec = test_case->mtime_sec};
    desk_ctl_net_input input;
    core_buf_t out;
    memset(&input, 0, sizeof input);
    if (test_case->write != 0u) (void)desk_net_test_write(test_case->text);
    input.files = simfs_port(&desk_net_test_fs);
    input.stat_port.ops = &desk_net_test_ops;
    input.stat_port.context = &stat;
    input.file_name = core_str_from_cstr("refused");
    input.full_path = core_str_from_cstr("/run/desk-net/refused");
    input.now_utc_s = test_case->now_sec;
    memset(desk_net_test_out, 0, sizeof desk_net_test_out);
    if (!core_buf_init(&out, desk_net_test_out, sizeof desk_net_test_out)) {
        return (core_str_t){desk_net_test_out, 0u};
    }
    desk_ctl_put_net_status(&input, &out);
    return core_buf_str(&out);
}

static void desk_net_test_expect(ctest_t *test, const char *expected) {
    CHECK_EQ_MEM(test, desk_net_test_out, strlen(desk_net_test_out), expected, strlen(expected));
}

static void t_desk_ctl_net_parse_counter_line(ctest_t *test) {
    uint64_t packets = 0u;
    uint64_t bytes = 0u;
    CHECK(test, desk_ctl_parse_net_counter(core_str_from_cstr("refused_count 123 456\n"), &packets, &bytes));
    CHECK_EQ_U64(test, packets, 123u);
    CHECK_EQ_U64(test, bytes, 456u);
    CHECK(test, desk_ctl_parse_net_counter(core_str_from_cstr("refused_count 7 9"), &packets, &bytes));
    CHECK_EQ_U64(test, packets, 7u);
    CHECK_EQ_U64(test, bytes, 9u);
    CHECK(test, !desk_ctl_parse_net_counter(core_str_from_cstr("refused_count 12"), &packets, &bytes));
    CHECK(test, !desk_ctl_parse_net_counter(core_str_from_cstr("refused_count 1 2 3\n"), &packets, &bytes));
    CHECK(test, !desk_ctl_parse_net_counter(core_str_from_cstr("refused_count 1 2\n\n"), &packets, &bytes));
}

static void t_desk_net_status_good_file(ctest_t *test) {
    desk_net_test_case test_case = {.text = "refused_count 123 456\n", .write = 1u,
                                    .now_sec = 1800000025, .mtime_sec = 1800000000,
                                    .stat_rc = DESK_CTL_STAT_REGULAR};
    CHECK(test, desk_net_test_init());
    (void)desk_net_test_run(&test_case);
    desk_net_test_expect(test, "refused_connections=123\nrefused_counter_age_s=25\n");
}

static void t_desk_net_status_missing_file(ctest_t *test) {
    desk_net_test_case test_case = {.write = 0u, .now_sec = 1800000025, .mtime_sec = 0,
                                    .stat_rc = DESK_CTL_STAT_MISSING};
    CHECK(test, desk_net_test_init());
    (void)desk_net_test_run(&test_case);
    desk_net_test_expect(test, "refused_connections=unknown\nrefused_counter_age_s=unknown\n"
                               "refused_counter_reason=missing\n");
}

static void t_desk_net_status_letters_bad(ctest_t *test) {
    desk_net_test_case test_case = {.text = "refused_count abc 456\n", .write = 1u,
                                    .now_sec = 1800000025, .mtime_sec = 1800000000,
                                    .stat_rc = DESK_CTL_STAT_REGULAR};
    CHECK(test, desk_net_test_init());
    (void)desk_net_test_run(&test_case);
    desk_net_test_expect(test, "refused_connections=unknown\nrefused_counter_age_s=unknown\n"
                               "refused_counter_reason=bad\n");
}

static void t_desk_net_status_25_digit_bad(ctest_t *test) {
    desk_net_test_case test_case = {.text = "refused_count 1234567890123456789012345 1\n", .write = 1u,
                                    .now_sec = 1800000025, .mtime_sec = 1800000000,
                                    .stat_rc = DESK_CTL_STAT_REGULAR};
    CHECK(test, desk_net_test_init());
    (void)desk_net_test_run(&test_case);
    desk_net_test_expect(test, "refused_connections=unknown\nrefused_counter_age_s=unknown\n"
                               "refused_counter_reason=bad\n");
}

static void t_desk_net_status_empty_file_bad(ctest_t *test) {
    desk_net_test_case test_case = {.text = "", .write = 1u,
                                    .now_sec = 1800000025, .mtime_sec = 1800000000,
                                    .stat_rc = DESK_CTL_STAT_REGULAR};
    CHECK(test, desk_net_test_init());
    (void)desk_net_test_run(&test_case);
    desk_net_test_expect(test, "refused_connections=unknown\nrefused_counter_age_s=unknown\n"
                               "refused_counter_reason=bad\n");
}

static void t_desk_net_status_age_from_mtime(ctest_t *test) {
    desk_net_test_case test_case = {.text = "refused_count 7 9\n", .write = 1u,
                                    .now_sec = 1800000100, .mtime_sec = 1800000042,
                                    .stat_rc = DESK_CTL_STAT_REGULAR};
    CHECK(test, desk_net_test_init());
    (void)desk_net_test_run(&test_case);
    desk_net_test_expect(test, "refused_connections=7\nrefused_counter_age_s=58\n");
}

static void t_desk_net_status_max_digits_ok(ctest_t *test) {
    desk_net_test_case test_case = {.text = "refused_count 18446744073709551615 18446744073709551615\n",
                                    .write = 1u, .now_sec = 1800000000, .mtime_sec = 1800000000,
                                    .stat_rc = DESK_CTL_STAT_REGULAR};
    CHECK(test, desk_net_test_init());
    (void)desk_net_test_run(&test_case);
    desk_net_test_expect(test, "refused_connections=18446744073709551615\nrefused_counter_age_s=0\n");
}

static void t_desk_net_status_too_long_bad(ctest_t *test) {
    desk_net_test_case test_case = {
        .text = "refused_count 12345678901234567890 1234567890123456789012345678901234567890\n",
        .write = 1u, .now_sec = 1800000025, .mtime_sec = 1800000000,
        .stat_rc = DESK_CTL_STAT_REGULAR};
    CHECK(test, desk_net_test_init());
    (void)desk_net_test_run(&test_case);
    desk_net_test_expect(test, "refused_connections=unknown\nrefused_counter_age_s=unknown\n"
                               "refused_counter_reason=bad\n");
}

CTEST_SUITE("desk_ctl_net",
            {"desk_ctl_net_parse_counter_line", t_desk_ctl_net_parse_counter_line},
            {"desk_net_status_good_file", t_desk_net_status_good_file},
            {"desk_net_status_missing_file", t_desk_net_status_missing_file},
            {"desk_net_status_letters_bad", t_desk_net_status_letters_bad},
            {"desk_net_status_25_digit_bad", t_desk_net_status_25_digit_bad},
            {"desk_net_status_empty_file_bad", t_desk_net_status_empty_file_bad},
            {"desk_net_status_age_from_mtime", t_desk_net_status_age_from_mtime},
            {"desk_net_status_max_digits_ok", t_desk_net_status_max_digits_ok},
            {"desk_net_status_too_long_bad", t_desk_net_status_too_long_bad})
