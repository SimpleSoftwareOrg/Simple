#include <string.h>

#include "apps/desk/ctl_status/desk_ctl_status.h"
#include "ctest/ctest.h"

static void desk_ctl_status_read_test_expect(ctest_t *test, const core_buf_t *out,
                                             const char *expected) {
    core_str_t got = core_buf_str(out);
    CHECK_EQ_MEM(test, got.ptr, got.len, expected, strlen(expected));
}

static void t_desk_ctl_eval_status_text_missing(ctest_t *test) {
    char buf[128];
    core_buf_t out;
    bool running;
    CHECK(test, core_buf_init(&out, buf, sizeof buf));
    running = desk_ctl_eval_status_text((core_str_t){NULL, 0u}, 1800000000, 10u, &out);
    CHECK(test, !running);
    desk_ctl_status_read_test_expect(test, &out, "worker=not_running\nreason=missing\n");
}

static void t_desk_ctl_eval_status_text_bad_file(ctest_t *test) {
    char buf[128];
    core_buf_t out;
    bool running;
    core_str_t text = core_str_from_cstr("monitor=up\n");
    CHECK(test, core_buf_init(&out, buf, sizeof buf));
    running = desk_ctl_eval_status_text(text, 1800000000, 10u, &out);
    CHECK(test, !running);
    desk_ctl_status_read_test_expect(test, &out, "worker=not_running\nreason=bad_file\n");
}

static void t_desk_ctl_eval_status_text_running(ctest_t *test) {
    char buf[160];
    core_buf_t out;
    bool running;
    core_str_t text = core_str_from_cstr("updated_utc=1800000000\nmonitor=up\n");
    CHECK(test, core_buf_init(&out, buf, sizeof buf));
    running = desk_ctl_eval_status_text(text, 1800000010, 10u, &out);
    CHECK(test, running);
    desk_ctl_status_read_test_expect(test, &out,
                                     "worker=running\nupdated_utc=1800000000\nmonitor=up\n");
}

static void t_desk_ctl_eval_status_text_adds_newline(ctest_t *test) {
    char buf[160];
    core_buf_t out;
    bool running;
    core_str_t text = core_str_from_cstr("updated_utc=1800000000\nmonitor=up");
    CHECK(test, core_buf_init(&out, buf, sizeof buf));
    running = desk_ctl_eval_status_text(text, 1800000000, 10u, &out);
    CHECK(test, running);
    desk_ctl_status_read_test_expect(test, &out,
                                     "worker=running\nupdated_utc=1800000000\nmonitor=up\n");
}

static void t_desk_ctl_eval_status_text_stale(ctest_t *test) {
    char buf[160];
    core_buf_t out;
    bool running;
    core_str_t text = core_str_from_cstr("updated_utc=1800000000\nmonitor=up\n");
    CHECK(test, core_buf_init(&out, buf, sizeof buf));
    running = desk_ctl_eval_status_text(text, 1800000011, 10u, &out);
    CHECK(test, !running);
    desk_ctl_status_read_test_expect(test, &out,
                                     "worker=not_running\nreason=stale\nupdated_utc=1800000000\n");
}

static void t_desk_ctl_eval_status_text_negative_now_stale(ctest_t *test) {
    char buf[160];
    core_buf_t out;
    bool running;
    core_str_t text = core_str_from_cstr("updated_utc=1800000000\nmonitor=up\n");
    CHECK(test, core_buf_init(&out, buf, sizeof buf));
    running = desk_ctl_eval_status_text(text, -1, 10u, &out);
    CHECK(test, !running);
    desk_ctl_status_read_test_expect(test, &out,
                                     "worker=not_running\nreason=stale\nupdated_utc=1800000000\n");
}

static void t_desk_ctl_eval_status_text_null_out(ctest_t *test) {
    core_str_t text = core_str_from_cstr("updated_utc=1800000000\n");
    CHECK(test, !desk_ctl_eval_status_text(text, 1800000000, 10u, NULL));
}

static void t_desk_ctl_eval_status_text_local_checks_unchanged(ctest_t *test) {
    char buf[256];
    core_buf_t out;
    bool running;
    core_str_t text = core_str_from_cstr("updated_utc=1800000000\n"
                                        "local_checks_asked=3\n"
                                        "local_checks_matched=2\n"
                                        "local_checks_model=1\n"
                                        "local_checks_no=0\n");
    CHECK(test, core_buf_init(&out, buf, sizeof buf));
    running = desk_ctl_eval_status_text(text, 1800000000, 10u, &out);
    CHECK(test, running);
    desk_ctl_status_read_test_expect(test, &out,
                                     "worker=running\nupdated_utc=1800000000\n"
                                     "local_checks_asked=3\n"
                                     "local_checks_matched=2\n"
                                     "local_checks_model=1\n"
                                     "local_checks_no=0\n");
}

static void t_desk_ctl_eval_status_text_old_file_without_local_checks(ctest_t *test) {
    char buf[192];
    core_buf_t out;
    bool running;
    core_str_t text = core_str_from_cstr("updated_utc=1800000000\nmonitor=up\nlast_run_tokens_in=none\n");
    CHECK(test, core_buf_init(&out, buf, sizeof buf));
    running = desk_ctl_eval_status_text(text, 1800000000, 10u, &out);
    CHECK(test, running);
    desk_ctl_status_read_test_expect(test, &out,
                                     "worker=running\nupdated_utc=1800000000\nmonitor=up\n"
                                     "last_run_tokens_in=none\n");
}

CTEST_SUITE("desk_ctl_status_read",
            {"desk_ctl_eval_status_text_missing", t_desk_ctl_eval_status_text_missing},
            {"desk_ctl_eval_status_text_bad_file", t_desk_ctl_eval_status_text_bad_file},
            {"desk_ctl_eval_status_text_running", t_desk_ctl_eval_status_text_running},
            {"desk_ctl_eval_status_text_adds_newline", t_desk_ctl_eval_status_text_adds_newline},
            {"desk_ctl_eval_status_text_stale", t_desk_ctl_eval_status_text_stale},
            {"desk_ctl_eval_status_text_negative_now_stale", t_desk_ctl_eval_status_text_negative_now_stale},
            {"desk_ctl_eval_status_text_null_out", t_desk_ctl_eval_status_text_null_out},
            {"desk_ctl_eval_status_text_local_checks_unchanged",
             t_desk_ctl_eval_status_text_local_checks_unchanged},
            {"desk_ctl_eval_status_text_old_file_without_local_checks",
             t_desk_ctl_eval_status_text_old_file_without_local_checks})
