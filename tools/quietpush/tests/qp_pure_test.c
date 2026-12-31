#include <errno.h>
#include <math.h>
#include <signal.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/quietpush/quietpush.h"

static qp_state pure_state;
static char pure_buf[QP_WORK_BYTES];
static char pure_err[QP_TEXT_BYTES];

static void test_der_short_and_high_bit(ctest_t *test) {
    static const uint8_t short_der[] = {0x30, 0x07, 0x02, 0x01, 0x05, 0x02, 0x02, 0x00, 0xff};
    static uint8_t want[QP_SIG_BYTES];
    static uint8_t got[QP_SIG_BYTES];
    memset(want, 0, sizeof want);
    want[31] = 0x05;
    want[63] = 0xff;
    CHECK(test, qp_der_to_raw((core_str_t){(const char *)short_der, sizeof short_der}, got));
    CHECK_EQ_MEM(test, got, sizeof got, want, sizeof want);
}

static void test_der_invalid_and_long(ctest_t *test) {
    static uint8_t got[QP_SIG_BYTES];
    static const uint8_t bad_tag[] = {0x31, 0x06, 0x02, 0x01, 0x01, 0x02, 0x01, 0x01};
    static const uint8_t trunc_der[] = {0x30, 0x07, 0x02, 0x01, 0x05};
    static const uint8_t too_big[38] = {0x30, 0x24, 0x02, 0x21, 0x01, 0x00};
    static uint8_t long_len[134];
    CHECK(test, !qp_der_to_raw((core_str_t){(const char *)bad_tag, sizeof bad_tag}, got));
    CHECK(test, !qp_der_to_raw((core_str_t){(const char *)trunc_der, sizeof trunc_der}, got));
    CHECK(test, !qp_der_to_raw((core_str_t){(const char *)too_big, sizeof too_big}, got));
    memset(long_len, 0, sizeof long_len);
    long_len[0] = 0x30; long_len[1] = 0x81; long_len[2] = 0x83;
    long_len[3] = 0x02; long_len[4] = 0x40; long_len[68] = 0x01;
    long_len[69] = 0x02; long_len[70] = 0x3f; long_len[133] = 0x02;
    CHECK(test, qp_der_to_raw((core_str_t){(const char *)long_len, sizeof long_len}, got));
    CHECK_EQ_U64(test, got[31], 0x01);
    CHECK_EQ_U64(test, got[63], 0x02);
}

static void test_b64url_encode(ctest_t *test) {
    core_buf_t out;
    core_buf_start(&out, pure_buf, sizeof pure_buf);
    CHECK_EQ_U64(test, qp_b64url_encode((core_str_t){"\xfb\xff\xbf", 3}, &out), 4);
    CHECK_EQ_STR(test, core_buf_cstr(&out), "-_-_");
    core_buf_start(&out, pure_buf, sizeof pure_buf);
    CHECK_EQ_U64(test, qp_b64url_encode(core_str_from_cstr("a"), &out), 2);
    CHECK_EQ_STR(test, core_buf_cstr(&out), "YQ");
    core_buf_start(&out, pure_buf, sizeof pure_buf);
    CHECK_EQ_U64(test, qp_b64url_encode(core_str_from_cstr("ab"), &out), 3);
    CHECK_EQ_STR(test, core_buf_cstr(&out), "YWI");
}

static void test_utf8_and_ints(ctest_t *test) {
    int64_t num = 0;
    CHECK(test, qp_utf8_valid(core_str_from_cstr("https://example.org/\xc3\xbc")));
    CHECK(test, !qp_utf8_valid((core_str_t){"\xff\xfe", 2}));
    CHECK(test, qp_parse_number(core_str_from_cstr("  +00042 \n"), &num));
    CHECK_EQ_I64(test, num, 42);
    CHECK(test, qp_parse_number(core_str_from_cstr("-00005"), &num));
    CHECK_EQ_I64(test, num, -5);
    CHECK(test, !qp_parse_number(core_str_from_cstr("12x"), &num));
}

static void test_floats(ctest_t *test) {
    double flt = 0.0;
    CHECK(test, qp_parse_float(core_str_from_cstr("1800000000.75"), &flt));
    CHECK(test, flt > 1800000000.5);
    CHECK(test, qp_parse_float(core_str_from_cstr("-100"), &flt));
    CHECK(test, flt == -100.0);
    CHECK(test, !qp_parse_float(core_str_from_cstr("\\x31"), &flt));
    CHECK(test, !qp_parse_float(core_str_from_cstr("nan"), &flt));
    CHECK(test, !qp_parse_float(core_str_from_cstr("0x1p2"), &flt));
}

static void test_now_valid(ctest_t *test) {
    static const double good[] = {1800000000.75, -100.0, -62135596800.0, 253402279199.0};
    static const double bad[] = {-62135596801.0, 253402279200.0, 1e30, 9223372036854775800.0, (double)NAN, (double)INFINITY};
    size_t idx;
    for (idx = 0; idx < sizeof good / sizeof good[0]; idx += 1) CHECK(test, qp_now_valid(good[idx]));
    for (idx = 0; idx < sizeof bad / sizeof bad[0]; idx += 1) CHECK(test, !qp_now_valid(bad[idx]));
}

static void test_stamp_and_claims(ctest_t *test) {
    char stamp[QP_STAMP_BYTES];
    core_buf_t out;
    qp_format_stamp(1800000000, stamp);
    CHECK_EQ_STR(test, stamp, "2027-01-15T08:00:00Z");
    qp_format_stamp(0, stamp);
    CHECK_EQ_STR(test, stamp, "1970-01-01T00:00:00Z");
    qp_format_stamp(-100, stamp);
    CHECK_EQ_STR(test, stamp, "1969-12-31T23:58:20Z");
    core_buf_start(&out, pure_buf, sizeof pure_buf);
    CHECK(test, qp_build_claims(core_str_from_cstr("https://fcm.googleapis.com"), core_str_from_cstr("https://example.org"), 1800021600, &out));
    CHECK_EQ_STR(test, core_buf_cstr(&out), "{\"aud\":\"https://fcm.googleapis.com\",\"exp\":1800021600,\"sub\":\"https://example.org\"}");
}

static void test_settings_quotes_and_escapes(ctest_t *test) {
    core_buf_t err;
    core_buf_start(&err, pure_err, sizeof pure_err);
    CHECK(test, qp_parse_settings(core_str_from_cstr(
        "home /tmp/h\ncontact https://example.org\nline \"a\\$b\"\nline 'c\\d'\nleast 12.5\n"), &pure_state, &err));
    CHECK(test, pure_state.settings.least == 12.5);
    CHECK(test, qp_match_line(&pure_state.settings.lines, core_str_from_cstr("a$b"), &pure_state.match_mem));
    CHECK(test, !qp_match_line(&pure_state.settings.lines, core_str_from_cstr("axb"), &pure_state.match_mem));
    CHECK(test, qp_match_line(&pure_state.settings.lines, core_str_from_cstr("c7"), &pure_state.match_mem));
    CHECK(test, !qp_match_line(&pure_state.settings.lines, core_str_from_cstr("cx"), &pure_state.match_mem));
    CHECK_EQ_U64(test, pure_state.settings.hosts.count, 4);
}

static void test_settings_refusals_and_no_leak(ctest_t *test) {
    static const char *const bad_cases[] = {
        "home /tmp/h\ncontact https://secret.example\nline\n",
        "home /tmp/h\ncontact https://secret.example\nword x\n",
        "home /tmp/h\ncontact https://secret.example\nline [\n",
        "home /tmp/h\ncontact https://secret.example\n",
        "home /tmp/h\ncontact https://secret.example\nline \"open\n"
    };
    core_buf_t err;
    size_t idx;
    for (idx = 0; idx < sizeof bad_cases / sizeof bad_cases[0]; idx += 1) {
        core_buf_start(&err, pure_err, sizeof pure_err);
        CHECK(test, !qp_parse_settings(core_str_from_cstr(bad_cases[idx]), &pure_state, &err));
        CHECK(test, strstr(core_buf_cstr(&err), "secret.example") == NULL);
    }
    core_buf_start(&err, pure_err, sizeof pure_err);
    CHECK(test, !qp_parse_settings((core_str_t){"home /tmp/h\ncontact \xff\nline x\n", 31}, &pure_state, &err));
    core_buf_start(&err, pure_err, sizeof pure_err);
    CHECK(test, !qp_parse_settings((core_str_t){"home /tmp/h\ncontact https://example.org\nline a\0b\n", 49}, &pure_state, &err));
    core_buf_start(&err, pure_err, sizeof pure_err);
    CHECK(test, !qp_parse_settings((core_str_t){"home /tmp/h\ncontact https://example.org\nline a\nhost 127[.]0[.]0[.]1\0evil\n", 73}, &pure_state, &err));
}

typedef struct mock_proc_ctx {
    uint32_t closed_mask, wait_calls;
    bool saw_sigkill, waited_after_kill, reap_on_wait;
} mock_proc_ctx;

static int64_t mock_zero(void *ctx) { (void)ctx; return 0; }
static int64_t mock_zero_a(void *ctx, int32_t arg1) { (void)ctx; (void)arg1; return 0; }
static int64_t mock_close(void *ctx, int64_t descriptor) {
    mock_proc_ctx *mock = ctx;
    if (descriptor >= 10 && descriptor <= 14) mock->closed_mask |= 1u << (uint32_t)(descriptor - 10);
    return 0;
}
static int64_t mock_read(void *ctx, int32_t descriptor, void *buf, size_t cap) {
    (void)ctx; (void)descriptor; (void)buf; (void)cap;
    return 0;
}
static int64_t mock_kill(void *ctx, int64_t pid, int32_t sig) {
    mock_proc_ctx *mock = ctx;
    (void)pid;
    if (sig == SIGKILL) mock->saw_sigkill = true;
    return 0;
}
static int64_t mock_waitid(void *ctx, int64_t id_type, int64_t ident, int32_t opts) {
    mock_proc_ctx *mock = ctx;
    (void)id_type; (void)ident; (void)opts;
    mock->wait_calls += 1;
    if (mock->saw_sigkill) mock->waited_after_kill = true;
    return (mock->reap_on_wait && mock->saw_sigkill) ? 1 : -EINVAL;
}
static int64_t mock_wait4(void *ctx, int64_t pid, int32_t opts, pproc_wait_t *out) {
    mock_proc_ctx *mock = ctx;
    (void)pid; (void)opts;
    if (out != NULL) *out = (pproc_wait_t){0};
    return (mock->reap_on_wait && mock->saw_sigkill) ? 42 : -EINVAL;
}
static uint64_t mock_clock(void *ctx) { (void)ctx; return 1000; }

static void init_mock_sys(pproc_sys_t *sys) {
    *sys = pproc_sys_libc;
    sys->getpid = mock_zero;
    sys->sigaction_default = mock_zero_a;
    sys->close = mock_close;
    sys->read = mock_read;
    sys->kill = mock_kill;
    sys->waitid = mock_waitid;
    sys->wait4 = mock_wait4;
}

static void run_child_err_case(ctest_t *test, bool reap_on_wait) {
    static pproc_sys_t mock_sys;
    mock_proc_ctx mock = {.reap_on_wait = reap_on_wait};
    pproc_t proc;
    uint8_t out_room[16];
    qp_child_req req = {.output = out_room, .output_cap = sizeof out_room, .timeout_s = 10};
    init_mock_sys(&mock_sys);
    CHECK(test, pproc_init(&proc, &mock_sys, &mock));
    proc.pid = 42; proc.out_fd = 10; proc.err_fd = 11; proc.error_fd = 12; proc.in_fd = 13; proc.pidfd = 14;
    CHECK(test, !qp_drive_child(&proc, &req, mock_clock, &mock));
    CHECK(test, mock.saw_sigkill && mock.waited_after_kill);
    CHECK_EQ_U64(test, mock.closed_mask, 0x1fu);
    CHECK(test, proc.out_fd == -1 && proc.err_fd == -1 && proc.in_fd == -1 && proc.pidfd == -1);
}

static void test_child_wait_error_kills_and_closes(ctest_t *test) {
    run_child_err_case(test, false);
    run_child_err_case(test, true);
}

CTEST_SUITE("qp_pure",
    {"der_short_and_high_bit", test_der_short_and_high_bit},
    {"der_invalid_and_long", test_der_invalid_and_long},
    {"b64url_encode", test_b64url_encode},
    {"utf8_and_ints", test_utf8_and_ints},
    {"floats", test_floats},
    {"now_valid", test_now_valid},
    {"stamp_and_claims", test_stamp_and_claims},
    {"settings_quotes_and_escapes", test_settings_quotes_and_escapes},
    {"settings_refusals_and_no_leak", test_settings_refusals_and_no_leak},
    {"child_wait_error_kills_and_closes", test_child_wait_error_kills_and_closes})
