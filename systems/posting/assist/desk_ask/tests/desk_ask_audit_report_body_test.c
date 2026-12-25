#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/assist/desk_ask/tests/desk_ask_bench.h"

static desk_ask_bench desk_ask_audit_report_body_bench;
static char desk_ask_audit_report_body_fill[600];
static char desk_ask_audit_report_body_long[2048];

static void desk_ask_audit_report_body_expect(ctest_t *test, const char *args) {
    desk_ask_bench_call call = {.tool = 1u, .caller = 4u, .person = DESK_ASK_BENCH_WORKER,
                                .conn = 1u, .args = args};
    assist_desk_audited audit;
    CHECK(test, desk_ask_bench_open(&desk_ask_audit_report_body_bench));
    CHECK_EQ_I64(test, desk_ask_bench_set_caller(&desk_ask_audit_report_body_bench,
                                                 DESK_ASK_BENCH_WORKER, 1u), EVTEST_OK);
    CHECK_EQ_I64(test, desk_ask_bench_ask(&desk_ask_audit_report_body_bench, &call), EVTEST_OK);
    CHECK_EQ_U64(test, desk_ask_audit_report_body_bench.reply_error, 1u);
    CHECK_EQ_STR(test, desk_ask_audit_report_body_bench.reply_text, "invalid_argument");
    CHECK(test, desk_ask_bench_audit(&desk_ask_audit_report_body_bench, &audit));
    CHECK_EQ_U64(test, audit.outcome, 4u);
    CHECK_EQ_U64(test, audit.reason, 3u);
    CHECK_EQ_U64(test, desk_ask_bench_count(&desk_ask_audit_report_body_bench, ASSIST_JOB_REPORTED), 0u);
    CHECK_EQ_U64(test, desk_ask_bench_count(&desk_ask_audit_report_body_bench, ASSIST_LEASE_EXPIRED), 0u);
    CHECK(test, desk_ask_bench_records_valid(&desk_ask_audit_report_body_bench));
}


static void t_desk_ask_audit_report_result_missing_invalid_argument(ctest_t *test) {
    desk_ask_audit_report_body_expect(test,
        "{\"job_id\":\"11111111111111111111111111111111\","
        "\"pub_id\":\"22222222222222222222222222222222\",\"lease_seq\":1,"
        "\"stop_reason\":0,\"submitted\":false,\"evidence_hashes\":[]}");
}

static void t_desk_ask_audit_report_result_wrong_type_invalid_argument(ctest_t *test) {
    desk_ask_audit_report_body_expect(test,
        "{\"job_id\":\"11111111111111111111111111111111\","
        "\"pub_id\":\"22222222222222222222222222222222\",\"lease_seq\":1,"
        "\"result\":1,\"stop_reason\":0,\"submitted\":false,\"evidence_hashes\":[]}");
}

static void t_desk_ask_audit_report_result_unknown_invalid_argument(ctest_t *test) {
    desk_ask_audit_report_body_expect(test,
        "{\"job_id\":\"11111111111111111111111111111111\","
        "\"pub_id\":\"22222222222222222222222222222222\",\"lease_seq\":1,"
        "\"result\":\"scheduled\",\"stop_reason\":0,\"submitted\":false,\"evidence_hashes\":[]}");
}

static void t_desk_ask_audit_report_result_empty_invalid_argument(ctest_t *test) {
    desk_ask_audit_report_body_expect(test,
        "{\"job_id\":\"11111111111111111111111111111111\","
        "\"pub_id\":\"22222222222222222222222222222222\",\"lease_seq\":1,"
        "\"result\":\"\",\"stop_reason\":0,\"submitted\":false,\"evidence_hashes\":[]}");
}

static void t_desk_ask_audit_report_reason_wrong_type_invalid_argument(ctest_t *test) {
    desk_ask_audit_report_body_expect(test,
        "{\"job_id\":\"11111111111111111111111111111111\","
        "\"pub_id\":\"22222222222222222222222222222222\",\"lease_seq\":1,"
        "\"result\":\"failed\",\"reason\":5,\"stop_reason\":0,\"submitted\":false,\"evidence_hashes\":[]}");
}

static void t_desk_ask_audit_report_reason_65_invalid_argument(ctest_t *test) {
    memset(desk_ask_audit_report_body_fill, 'a', 65u);
    desk_ask_audit_report_body_fill[65] = '\0';
    (void)snprintf(desk_ask_audit_report_body_long, sizeof desk_ask_audit_report_body_long,
                   "{\"job_id\":\"11111111111111111111111111111111\","
                   "\"pub_id\":\"22222222222222222222222222222222\",\"lease_seq\":1,"
                   "\"result\":\"failed\",\"reason\":\"%s\",\"stop_reason\":0,"
                   "\"submitted\":false,\"evidence_hashes\":[]}", desk_ask_audit_report_body_fill);
    desk_ask_audit_report_body_expect(test, desk_ask_audit_report_body_long);
}

static void t_desk_ask_audit_report_stop_reason_missing_invalid_argument(ctest_t *test) {
    desk_ask_audit_report_body_expect(test,
        "{\"job_id\":\"11111111111111111111111111111111\","
        "\"pub_id\":\"22222222222222222222222222222222\",\"lease_seq\":1,"
        "\"result\":\"failed\",\"submitted\":false,\"evidence_hashes\":[]}");
}

static void t_desk_ask_audit_report_stop_reason_wrong_type_invalid_argument(ctest_t *test) {
    desk_ask_audit_report_body_expect(test,
        "{\"job_id\":\"11111111111111111111111111111111\","
        "\"pub_id\":\"22222222222222222222222222222222\",\"lease_seq\":1,"
        "\"result\":\"failed\",\"stop_reason\":\"0\",\"submitted\":false,\"evidence_hashes\":[]}");
}

static void t_desk_ask_audit_report_stop_reason_negative_invalid_argument(ctest_t *test) {
    desk_ask_audit_report_body_expect(test,
        "{\"job_id\":\"11111111111111111111111111111111\","
        "\"pub_id\":\"22222222222222222222222222222222\",\"lease_seq\":1,"
        "\"result\":\"failed\",\"stop_reason\":-1,\"submitted\":false,\"evidence_hashes\":[]}");
}

static void t_desk_ask_audit_report_stop_reason_12_invalid_argument(ctest_t *test) {
    desk_ask_audit_report_body_expect(test,
        "{\"job_id\":\"11111111111111111111111111111111\","
        "\"pub_id\":\"22222222222222222222222222222222\",\"lease_seq\":1,"
        "\"result\":\"failed\",\"stop_reason\":12,\"submitted\":false,\"evidence_hashes\":[]}");
}

static void t_desk_ask_audit_report_submitted_missing_invalid_argument(ctest_t *test) {
    desk_ask_audit_report_body_expect(test,
        "{\"job_id\":\"11111111111111111111111111111111\","
        "\"pub_id\":\"22222222222222222222222222222222\",\"lease_seq\":1,"
        "\"result\":\"failed\",\"stop_reason\":0,\"evidence_hashes\":[]}");
}

static void t_desk_ask_audit_report_submitted_wrong_type_invalid_argument(ctest_t *test) {
    desk_ask_audit_report_body_expect(test,
        "{\"job_id\":\"11111111111111111111111111111111\","
        "\"pub_id\":\"22222222222222222222222222222222\",\"lease_seq\":1,"
        "\"result\":\"failed\",\"stop_reason\":0,\"submitted\":1,\"evidence_hashes\":[]}");
}

static void t_desk_ask_audit_report_stopped_stop_zero_invalid_argument(ctest_t *test) {
    desk_ask_audit_report_body_expect(test,
        "{\"job_id\":\"11111111111111111111111111111111\","
        "\"pub_id\":\"22222222222222222222222222222222\",\"lease_seq\":1,"
        "\"result\":\"stopped\",\"stop_reason\":0,\"submitted\":true,\"evidence_hashes\":[]}");
}

static void t_desk_ask_audit_report_non_stopped_stop_one_invalid_argument(ctest_t *test) {
    desk_ask_audit_report_body_expect(test,
        "{\"job_id\":\"11111111111111111111111111111111\","
        "\"pub_id\":\"22222222222222222222222222222222\",\"lease_seq\":1,"
        "\"result\":\"failed\",\"stop_reason\":1,\"submitted\":false,\"evidence_hashes\":[]}");
}

CTEST_SUITE("desk_ask_audit_report_body",
            {"report_result_missing_invalid_argument", t_desk_ask_audit_report_result_missing_invalid_argument},
            {"report_result_wrong_type_invalid_argument", t_desk_ask_audit_report_result_wrong_type_invalid_argument},
            {"report_result_unknown_invalid_argument", t_desk_ask_audit_report_result_unknown_invalid_argument},
            {"report_result_empty_invalid_argument", t_desk_ask_audit_report_result_empty_invalid_argument},
            {"report_reason_wrong_type_invalid_argument", t_desk_ask_audit_report_reason_wrong_type_invalid_argument},
            {"report_reason_65_invalid_argument", t_desk_ask_audit_report_reason_65_invalid_argument},
            {"report_stop_reason_missing_invalid_argument", t_desk_ask_audit_report_stop_reason_missing_invalid_argument},
            {"report_stop_reason_wrong_type_invalid_argument", t_desk_ask_audit_report_stop_reason_wrong_type_invalid_argument},
            {"report_stop_reason_negative_invalid_argument", t_desk_ask_audit_report_stop_reason_negative_invalid_argument},
            {"report_stop_reason_12_invalid_argument", t_desk_ask_audit_report_stop_reason_12_invalid_argument},
            {"report_submitted_missing_invalid_argument", t_desk_ask_audit_report_submitted_missing_invalid_argument},
            {"report_submitted_wrong_type_invalid_argument", t_desk_ask_audit_report_submitted_wrong_type_invalid_argument},
            {"report_stopped_stop_zero_invalid_argument", t_desk_ask_audit_report_stopped_stop_zero_invalid_argument},
            {"report_non_stopped_stop_one_invalid_argument", t_desk_ask_audit_report_non_stopped_stop_one_invalid_argument})
