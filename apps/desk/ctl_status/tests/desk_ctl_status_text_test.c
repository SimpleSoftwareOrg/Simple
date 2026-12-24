#include <string.h>

#include "apps/desk/ctl_status/desk_ctl_status.h"
#include "ctest/ctest.h"

static club_calls_state desk_ctl_status_text_test_club;
static run_state desk_ctl_status_text_test_run;

static void desk_ctl_status_text_test_expect(ctest_t *test, const core_buf_t *out,
                                             const char *expected) {
    core_str_t got = core_buf_str(out);
    CHECK_EQ_MEM(test, got.ptr, got.len, expected, strlen(expected));
}

static void t_desk_ctl_status_put_kv_line(ctest_t *test) {
    char buf[64];
    core_buf_t out;
    CHECK(test, core_buf_init(&out, buf, sizeof buf));
    desk_ctl_status_put_kv(&out, "monitor", "up");
    desk_ctl_status_text_test_expect(test, &out, "monitor=up\n");
}

static void t_desk_ctl_status_put_u64_line(ctest_t *test) {
    char buf[64];
    core_buf_t out;
    CHECK(test, core_buf_init(&out, buf, sizeof buf));
    desk_ctl_status_put_u64(&out, "settings_errors", UINT64_MAX);
    desk_ctl_status_text_test_expect(test, &out, "settings_errors=18446744073709551615\n");
}

static void t_desk_st_put_i64_lines(ctest_t *test) {
    char buf[160];
    core_buf_t out;
    CHECK(test, core_buf_init(&out, buf, sizeof buf));
    desk_st_put_i64(&out, "delta", -5);
    desk_st_put_i64(&out, "zero", 0);
    desk_st_put_i64(&out, "floor", INT64_MIN);
    desk_ctl_status_text_test_expect(test, &out,
                                     "delta=-5\nzero=0\nfloor=-9223372036854775808\n");
}

static void t_desk_st_lock_reason_name_table(ctest_t *test) {
    CHECK_EQ_STR(test, desk_st_lock_reason_name(0u), "none");
    CHECK_EQ_STR(test, desk_st_lock_reason_name(5u), "rest");
    CHECK_EQ_STR(test, desk_st_lock_reason_name(8u), "signin");
    CHECK_EQ_STR(test, desk_st_lock_reason_name(9u), "unknown");
}

static void t_desk_ctl_status_refusal_stop_name(ctest_t *test) {
    CHECK_EQ_U64(test, WORK_STOP_VERIFIER_REFUSED, 10u);
    CHECK_EQ_STR(test, desk_ctl_status_stop_reason_name(WORK_STOP_VERIFIER_REFUSED), "verifier_refused");
    CHECK_EQ_STR(test, desk_ctl_status_stop_reason_name(9u), "vm_gone");
    CHECK_EQ_STR(test, desk_ctl_status_stop_reason_name(WORK_STOP_MAX + 1u), "unknown");
}

static void t_desk_ctl_status_control_missing_name(ctest_t *test) {
    CHECK_EQ_U64(test, WORK_STOP_CONTROL_MISSING, 11u);
    CHECK_EQ_STR(test, desk_ctl_status_stop_reason_name(WORK_STOP_CONTROL_MISSING), "control_missing");
}

static void t_desk_st_claim_outcome_name_table(ctest_t *test) {
    CHECK_EQ_STR(test, desk_st_claim_outcome_name(0u), "none");
    CHECK_EQ_STR(test, desk_st_claim_outcome_name(4u), "refused");
    CHECK_EQ_STR(test, desk_st_claim_outcome_name(5u), "failed");
    CHECK_EQ_STR(test, desk_st_claim_outcome_name(6u), "none");
}

static void t_desk_st_report_outcome_name_table(ctest_t *test) {
    CHECK_EQ_STR(test, desk_st_report_outcome_name(0u), "none");
    CHECK_EQ_STR(test, desk_st_report_outcome_name(4u), "not_allowed");
    CHECK_EQ_STR(test, desk_st_report_outcome_name(5u), "none");
}

static void t_desk_st_put_job_none(ctest_t *test) {
    char buf[96];
    core_buf_t out;
    CHECK(test, core_buf_init(&out, buf, sizeof buf));
    desk_st_put_job(&out, NULL, NULL);
    desk_ctl_status_text_test_expect(test, &out, "job=none\njob_step=0\njob_phase=idle\n");
}

static void t_desk_st_put_job_club_active(ctest_t *test) {
    char buf[160];
    core_buf_t out;
    club_calls_state *club = &desk_ctl_status_text_test_club;
    memset(club, 0, sizeof *club);
    club->has_active_job = 1u;
    for (uint32_t index = 0u; index < WORK_CLUB_ID_BYTES; index++) {
        club->active_job.job_id[index] = (uint8_t)(index + 1u);
    }
    CHECK(test, core_buf_init(&out, buf, sizeof buf));
    desk_st_put_job(&out, club, NULL);
    desk_ctl_status_text_test_expect(test, &out,
                                     "job=0102030405060708090a0b0c0d0e0f10\njob_step=0\njob_phase=idle\n");
}

static void t_desk_st_put_job_run_active(ctest_t *test) {
    char buf[160];
    core_buf_t out;
    run_state *run = &desk_ctl_status_text_test_run;
    memset(run, 0, sizeof *run);
    run->active = 1u;
    run->run_phase = RUN_STATE_RUNNING;
    run->step_index = 7u;
    for (uint32_t index = 0u; index < WORK_JOB_ID_BYTES; index++) {
        run->active_job_id[index] = (uint8_t)(0x21u + index);
    }
    CHECK(test, core_buf_init(&out, buf, sizeof buf));
    desk_st_put_job(&out, NULL, run);
    desk_ctl_status_text_test_expect(test, &out,
                                     "job=2122232425262728292a2b2c2d2e2f30\njob_step=7\njob_phase=running\n");
}

static void t_desk_st_put_site_u64_field(ctest_t *test) {
    char buf[96];
    core_buf_t out;
    CHECK(test, core_buf_init(&out, buf, sizeof buf));
    desk_st_put_site_u64(&out, core_str_from_cstr("site_alpha"), "rest_length_s", 7200u);
    desk_ctl_status_text_test_expect(test, &out, "site.site_alpha.rest_length_s=7200\n");
}

static void t_desk_st_put_site_str_field(ctest_t *test) {
    char buf[96];
    core_buf_t out;
    CHECK(test, core_buf_init(&out, buf, sizeof buf));
    desk_st_put_site_str(&out, core_str_from_cstr("site_alpha"), "stopped", "true");
    desk_ctl_status_text_test_expect(test, &out, "site.site_alpha.stopped=true\n");
}

static void t_desk_st_club_stop_name_table(ctest_t *test) {
    static const char *const names[] = {"none", "other", "withdrawn", "cancelled", "moved", "event_gone",
                                        "event_over", "not_public", "not_approved", "changed", "channel_off",
                                        "closed", "not_known", "other", "other"};
    for (uint8_t code = 0u; code < 15u; code++) CHECK_EQ_STR(test, desk_st_club_stop_name(code), names[code]);
    CHECK_EQ_STR(test, desk_st_club_stop_name(255u), "other");
}

CTEST_SUITE("desk_ctl_status_text",
            {"desk_ctl_status_put_kv_line", t_desk_ctl_status_put_kv_line},
            {"desk_ctl_status_put_u64_line", t_desk_ctl_status_put_u64_line},
            {"desk_st_put_i64_lines", t_desk_st_put_i64_lines},
            {"desk_st_lock_reason_name_table", t_desk_st_lock_reason_name_table},
            {"desk_ctl_status_refusal_stop_name", t_desk_ctl_status_refusal_stop_name},
            {"desk_ctl_status_control_missing_name", t_desk_ctl_status_control_missing_name},
            {"desk_st_claim_outcome_name_table", t_desk_st_claim_outcome_name_table},
            {"desk_st_club_stop_name_table", t_desk_st_club_stop_name_table},
            {"desk_st_report_outcome_name_table", t_desk_st_report_outcome_name_table},
            {"desk_st_put_job_none", t_desk_st_put_job_none},
            {"desk_st_put_job_club_active", t_desk_st_put_job_club_active},
            {"desk_st_put_job_run_active", t_desk_st_put_job_run_active},
            {"desk_st_put_site_u64_field", t_desk_st_put_site_u64_field},
            {"desk_st_put_site_str_field", t_desk_st_put_site_str_field})
