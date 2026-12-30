#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/assist/desk_ask/tests/desk_ask_bench.h"

static desk_ask_bench desk_ask_audit_report_fields_bench;
static char desk_ask_audit_report_fields_fill[600];
static char desk_ask_audit_report_fields_long[2048];

static void desk_ask_audit_report_fields_expect(ctest_t *test, const char *args) {
    desk_ask_bench_call call = {.tool = 1u, .caller = 4u, .person = DESK_ASK_BENCH_WORKER,
                                .conn = 1u, .args = args};
    assist_desk_audited audit;
    CHECK(test, desk_ask_bench_open(&desk_ask_audit_report_fields_bench));
    CHECK_EQ_I64(test, desk_ask_bench_set_caller(&desk_ask_audit_report_fields_bench,
                                                 DESK_ASK_BENCH_WORKER, 1u), EVTEST_OK);
    CHECK_EQ_I64(test, desk_ask_bench_ask(&desk_ask_audit_report_fields_bench, &call), EVTEST_OK);
    CHECK_EQ_U64(test, desk_ask_audit_report_fields_bench.reply_error, 1u);
    CHECK_EQ_STR(test, desk_ask_audit_report_fields_bench.reply_text, "invalid_argument");
    CHECK(test, desk_ask_bench_audit(&desk_ask_audit_report_fields_bench, &audit));
    CHECK_EQ_U64(test, audit.outcome, 4u);
    CHECK_EQ_U64(test, audit.reason, 3u);
    CHECK_EQ_U64(test, desk_ask_bench_count(&desk_ask_audit_report_fields_bench, ASSIST_JOB_REPORTED), 0u);
    CHECK_EQ_U64(test, desk_ask_bench_count(&desk_ask_audit_report_fields_bench, ASSIST_LEASE_EXPIRED), 0u);
    CHECK(test, desk_ask_bench_records_valid(&desk_ask_audit_report_fields_bench));
}


static void t_desk_ask_audit_report_url_wrong_type_invalid_argument(ctest_t *test) {
    desk_ask_audit_report_fields_expect(test,
        "{\"job_id\":\"11111111111111111111111111111111\","
        "\"pub_id\":\"22222222222222222222222222222222\",\"lease_seq\":1,"
        "\"result\":\"live\",\"stop_reason\":0,\"submitted\":false,"
        "\"url\":1,\"evidence_hashes\":[]}");
}

static void t_desk_ask_audit_report_url_present_non_live_invalid_argument(ctest_t *test) {
    desk_ask_audit_report_fields_expect(test,
        "{\"job_id\":\"11111111111111111111111111111111\","
        "\"pub_id\":\"22222222222222222222222222222222\",\"lease_seq\":1,"
        "\"result\":\"failed\",\"stop_reason\":0,\"submitted\":false,"
        "\"url\":\"\",\"evidence_hashes\":[]}");
}

static void t_desk_ask_audit_report_url_513_invalid_argument(ctest_t *test) {
    memset(desk_ask_audit_report_fields_fill, 'a', 513u);
    desk_ask_audit_report_fields_fill[513] = '\0';
    (void)snprintf(desk_ask_audit_report_fields_long, sizeof desk_ask_audit_report_fields_long,
                   "{\"job_id\":\"11111111111111111111111111111111\","
                   "\"pub_id\":\"22222222222222222222222222222222\",\"lease_seq\":1,"
                   "\"result\":\"live\",\"stop_reason\":0,\"submitted\":false,"
                   "\"url\":\"%s\",\"evidence_hashes\":[]}", desk_ask_audit_report_fields_fill);
    desk_ask_audit_report_fields_expect(test, desk_ask_audit_report_fields_long);
}

static void t_desk_ask_audit_report_url_nonprintable_invalid_argument(ctest_t *test) {
    desk_ask_audit_report_fields_expect(test,
        "{\"job_id\":\"11111111111111111111111111111111\","
        "\"pub_id\":\"22222222222222222222222222222222\",\"lease_seq\":1,"
        "\"result\":\"live\",\"stop_reason\":0,\"submitted\":false,"
        "\"url\":\"a\\nb\",\"evidence_hashes\":[]}");
}

static void t_desk_ask_audit_report_evidence_missing_invalid_argument(ctest_t *test) {
    desk_ask_audit_report_fields_expect(test,
        "{\"job_id\":\"11111111111111111111111111111111\","
        "\"pub_id\":\"22222222222222222222222222222222\",\"lease_seq\":1,"
        "\"result\":\"failed\",\"stop_reason\":0,\"submitted\":false}");
}

static void t_desk_ask_audit_report_evidence_wrong_type_invalid_argument(ctest_t *test) {
    desk_ask_audit_report_fields_expect(test,
        "{\"job_id\":\"11111111111111111111111111111111\","
        "\"pub_id\":\"22222222222222222222222222222222\",\"lease_seq\":1,"
        "\"result\":\"failed\",\"stop_reason\":0,\"submitted\":false,\"evidence_hashes\":{}}");
}

static void t_desk_ask_audit_report_evidence_nine_invalid_argument(ctest_t *test) {
    desk_ask_audit_report_fields_expect(test,
        "{\"job_id\":\"11111111111111111111111111111111\","
        "\"pub_id\":\"22222222222222222222222222222222\",\"lease_seq\":1,"
        "\"result\":\"failed\",\"stop_reason\":0,\"submitted\":false,\"evidence_hashes\":["
        "\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\","
        "\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\","
        "\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\","
        "\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\","
        "\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\","
        "\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\","
        "\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\","
        "\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\","
        "\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"]}");
}

static void t_desk_ask_audit_report_evidence_item_wrong_type_invalid_argument(ctest_t *test) {
    desk_ask_audit_report_fields_expect(test,
        "{\"job_id\":\"11111111111111111111111111111111\","
        "\"pub_id\":\"22222222222222222222222222222222\",\"lease_seq\":1,"
        "\"result\":\"failed\",\"stop_reason\":0,\"submitted\":false,\"evidence_hashes\":[1]}");
}

static void t_desk_ask_audit_report_evidence_item_short_invalid_argument(ctest_t *test) {
    desk_ask_audit_report_fields_expect(test,
        "{\"job_id\":\"11111111111111111111111111111111\","
        "\"pub_id\":\"22222222222222222222222222222222\",\"lease_seq\":1,"
        "\"result\":\"failed\",\"stop_reason\":0,\"submitted\":false,\"evidence_hashes\":[\"aa\"]}");
}

static void t_desk_ask_audit_report_evidence_item_nonhex_invalid_argument(ctest_t *test) {
    desk_ask_audit_report_fields_expect(test,
        "{\"job_id\":\"11111111111111111111111111111111\","
        "\"pub_id\":\"22222222222222222222222222222222\",\"lease_seq\":1,"
        "\"result\":\"failed\",\"stop_reason\":0,\"submitted\":false,\"evidence_hashes\":["
        "\"gggggggggggggggggggggggggggggggggggggggggggggggggggggggggggggggg\"]}");
}

static void t_desk_ask_audit_report_evidence_item_uppercase_invalid_argument(ctest_t *test) {
    desk_ask_audit_report_fields_expect(test,
        "{\"job_id\":\"11111111111111111111111111111111\","
        "\"pub_id\":\"22222222222222222222222222222222\",\"lease_seq\":1,"
        "\"result\":\"failed\",\"stop_reason\":0,\"submitted\":false,\"evidence_hashes\":["
        "\"AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA\"]}");
}

CTEST_SUITE("desk_ask_audit_report_fields",
            {"report_url_wrong_type_invalid_argument", t_desk_ask_audit_report_url_wrong_type_invalid_argument},
            {"report_url_present_non_live_invalid_argument", t_desk_ask_audit_report_url_present_non_live_invalid_argument},
            {"report_url_513_invalid_argument", t_desk_ask_audit_report_url_513_invalid_argument},
            {"report_url_nonprintable_invalid_argument", t_desk_ask_audit_report_url_nonprintable_invalid_argument},
            {"report_evidence_missing_invalid_argument", t_desk_ask_audit_report_evidence_missing_invalid_argument},
            {"report_evidence_wrong_type_invalid_argument", t_desk_ask_audit_report_evidence_wrong_type_invalid_argument},
            {"report_evidence_nine_invalid_argument", t_desk_ask_audit_report_evidence_nine_invalid_argument},
            {"report_evidence_item_wrong_type_invalid_argument", t_desk_ask_audit_report_evidence_item_wrong_type_invalid_argument},
            {"report_evidence_item_short_invalid_argument", t_desk_ask_audit_report_evidence_item_short_invalid_argument},
            {"report_evidence_item_nonhex_invalid_argument", t_desk_ask_audit_report_evidence_item_nonhex_invalid_argument},
            {"report_evidence_item_uppercase_invalid_argument", t_desk_ask_audit_report_evidence_item_uppercase_invalid_argument})
