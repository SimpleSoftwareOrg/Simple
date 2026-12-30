#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/assist/desk_ask/tests/desk_ask_bench.h"

static desk_ask_bench desk_ask_audit_report_ids_bench;

static void desk_ask_audit_report_ids_expect(ctest_t *test, const char *args) {
    desk_ask_bench_call call = {.tool = 1u, .caller = 4u, .person = DESK_ASK_BENCH_WORKER,
                                .conn = 1u, .args = args};
    assist_desk_audited audit;
    CHECK(test, desk_ask_bench_open(&desk_ask_audit_report_ids_bench));
    CHECK_EQ_I64(test, desk_ask_bench_set_caller(&desk_ask_audit_report_ids_bench,
                                                 DESK_ASK_BENCH_WORKER, 1u), EVTEST_OK);
    CHECK_EQ_I64(test, desk_ask_bench_ask(&desk_ask_audit_report_ids_bench, &call), EVTEST_OK);
    CHECK_EQ_U64(test, desk_ask_audit_report_ids_bench.reply_error, 1u);
    CHECK_EQ_STR(test, desk_ask_audit_report_ids_bench.reply_text, "invalid_argument");
    CHECK(test, desk_ask_bench_audit(&desk_ask_audit_report_ids_bench, &audit));
    CHECK_EQ_U64(test, audit.outcome, 4u);
    CHECK_EQ_U64(test, audit.reason, 3u);
    CHECK_EQ_U64(test, desk_ask_bench_count(&desk_ask_audit_report_ids_bench, ASSIST_JOB_REPORTED), 0u);
    CHECK_EQ_U64(test, desk_ask_bench_count(&desk_ask_audit_report_ids_bench, ASSIST_LEASE_EXPIRED), 0u);
    CHECK(test, desk_ask_bench_records_valid(&desk_ask_audit_report_ids_bench));
}


static void t_desk_ask_audit_report_unknown_key_invalid_argument(ctest_t *test) {
    desk_ask_audit_report_ids_expect(test,
        "{\"job_id\":\"11111111111111111111111111111111\","
        "\"pub_id\":\"22222222222222222222222222222222\",\"lease_seq\":1,"
        "\"result\":\"failed\",\"stop_reason\":0,\"submitted\":false,"
        "\"evidence_hashes\":[],\"extra\":0}");
}

static void t_desk_ask_audit_report_job_id_missing_invalid_argument(ctest_t *test) {
    desk_ask_audit_report_ids_expect(test,
        "{\"pub_id\":\"22222222222222222222222222222222\",\"lease_seq\":1,"
        "\"result\":\"failed\",\"stop_reason\":0,\"submitted\":false,\"evidence_hashes\":[]}");
}

static void t_desk_ask_audit_report_job_id_wrong_type_invalid_argument(ctest_t *test) {
    desk_ask_audit_report_ids_expect(test,
        "{\"job_id\":1,\"pub_id\":\"22222222222222222222222222222222\",\"lease_seq\":1,"
        "\"result\":\"failed\",\"stop_reason\":0,\"submitted\":false,\"evidence_hashes\":[]}");
}

static void t_desk_ask_audit_report_job_id_wrong_length_invalid_argument(ctest_t *test) {
    desk_ask_audit_report_ids_expect(test,
        "{\"job_id\":\"1111111111111111111111111111111\","
        "\"pub_id\":\"22222222222222222222222222222222\",\"lease_seq\":1,"
        "\"result\":\"failed\",\"stop_reason\":0,\"submitted\":false,\"evidence_hashes\":[]}");
}

static void t_desk_ask_audit_report_job_id_nonhex_invalid_argument(ctest_t *test) {
    desk_ask_audit_report_ids_expect(test,
        "{\"job_id\":\"gggggggggggggggggggggggggggggggg\","
        "\"pub_id\":\"22222222222222222222222222222222\",\"lease_seq\":1,"
        "\"result\":\"failed\",\"stop_reason\":0,\"submitted\":false,\"evidence_hashes\":[]}");
}

static void t_desk_ask_audit_report_job_id_uppercase_invalid_argument(ctest_t *test) {
    desk_ask_audit_report_ids_expect(test,
        "{\"job_id\":\"AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA\","
        "\"pub_id\":\"22222222222222222222222222222222\",\"lease_seq\":1,"
        "\"result\":\"failed\",\"stop_reason\":0,\"submitted\":false,\"evidence_hashes\":[]}");
}

static void t_desk_ask_audit_report_job_id_zero_invalid_argument(ctest_t *test) {
    desk_ask_audit_report_ids_expect(test,
        "{\"job_id\":\"00000000000000000000000000000000\","
        "\"pub_id\":\"22222222222222222222222222222222\",\"lease_seq\":1,"
        "\"result\":\"failed\",\"stop_reason\":0,\"submitted\":false,\"evidence_hashes\":[]}");
}

static void t_desk_ask_audit_report_pub_id_missing_invalid_argument(ctest_t *test) {
    desk_ask_audit_report_ids_expect(test,
        "{\"job_id\":\"11111111111111111111111111111111\",\"lease_seq\":1,"
        "\"result\":\"failed\",\"stop_reason\":0,\"submitted\":false,\"evidence_hashes\":[]}");
}

static void t_desk_ask_audit_report_pub_id_wrong_type_invalid_argument(ctest_t *test) {
    desk_ask_audit_report_ids_expect(test,
        "{\"job_id\":\"11111111111111111111111111111111\",\"pub_id\":2,\"lease_seq\":1,"
        "\"result\":\"failed\",\"stop_reason\":0,\"submitted\":false,\"evidence_hashes\":[]}");
}

static void t_desk_ask_audit_report_pub_id_wrong_length_invalid_argument(ctest_t *test) {
    desk_ask_audit_report_ids_expect(test,
        "{\"job_id\":\"11111111111111111111111111111111\","
        "\"pub_id\":\"2222222222222222222222222222222\",\"lease_seq\":1,"
        "\"result\":\"failed\",\"stop_reason\":0,\"submitted\":false,\"evidence_hashes\":[]}");
}

static void t_desk_ask_audit_report_pub_id_nonhex_invalid_argument(ctest_t *test) {
    desk_ask_audit_report_ids_expect(test,
        "{\"job_id\":\"11111111111111111111111111111111\","
        "\"pub_id\":\"gggggggggggggggggggggggggggggggg\",\"lease_seq\":1,"
        "\"result\":\"failed\",\"stop_reason\":0,\"submitted\":false,\"evidence_hashes\":[]}");
}

static void t_desk_ask_audit_report_pub_id_uppercase_invalid_argument(ctest_t *test) {
    desk_ask_audit_report_ids_expect(test,
        "{\"job_id\":\"11111111111111111111111111111111\","
        "\"pub_id\":\"BBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBB\",\"lease_seq\":1,"
        "\"result\":\"failed\",\"stop_reason\":0,\"submitted\":false,\"evidence_hashes\":[]}");
}

static void t_desk_ask_audit_report_lease_seq_missing_invalid_argument(ctest_t *test) {
    desk_ask_audit_report_ids_expect(test,
        "{\"job_id\":\"11111111111111111111111111111111\","
        "\"pub_id\":\"22222222222222222222222222222222\","
        "\"result\":\"failed\",\"stop_reason\":0,\"submitted\":false,\"evidence_hashes\":[]}");
}

static void t_desk_ask_audit_report_lease_seq_wrong_type_invalid_argument(ctest_t *test) {
    desk_ask_audit_report_ids_expect(test,
        "{\"job_id\":\"11111111111111111111111111111111\","
        "\"pub_id\":\"22222222222222222222222222222222\",\"lease_seq\":\"1\","
        "\"result\":\"failed\",\"stop_reason\":0,\"submitted\":false,\"evidence_hashes\":[]}");
}

static void t_desk_ask_audit_report_lease_seq_zero_invalid_argument(ctest_t *test) {
    desk_ask_audit_report_ids_expect(test,
        "{\"job_id\":\"11111111111111111111111111111111\","
        "\"pub_id\":\"22222222222222222222222222222222\",\"lease_seq\":0,"
        "\"result\":\"failed\",\"stop_reason\":0,\"submitted\":false,\"evidence_hashes\":[]}");
}

static void t_desk_ask_audit_report_lease_seq_negative_invalid_argument(ctest_t *test) {
    desk_ask_audit_report_ids_expect(test,
        "{\"job_id\":\"11111111111111111111111111111111\","
        "\"pub_id\":\"22222222222222222222222222222222\",\"lease_seq\":-1,"
        "\"result\":\"failed\",\"stop_reason\":0,\"submitted\":false,\"evidence_hashes\":[]}");
}

static void t_desk_ask_audit_report_lease_seq_over_int64_invalid_argument(ctest_t *test) {
    desk_ask_audit_report_ids_expect(test,
        "{\"job_id\":\"11111111111111111111111111111111\","
        "\"pub_id\":\"22222222222222222222222222222222\",\"lease_seq\":9223372036854775808,"
        "\"result\":\"failed\",\"stop_reason\":0,\"submitted\":false,\"evidence_hashes\":[]}");
}

CTEST_SUITE("desk_ask_audit_report_ids",
            {"report_unknown_key_invalid_argument", t_desk_ask_audit_report_unknown_key_invalid_argument},
            {"report_job_id_missing_invalid_argument", t_desk_ask_audit_report_job_id_missing_invalid_argument},
            {"report_job_id_wrong_type_invalid_argument", t_desk_ask_audit_report_job_id_wrong_type_invalid_argument},
            {"report_job_id_wrong_length_invalid_argument", t_desk_ask_audit_report_job_id_wrong_length_invalid_argument},
            {"report_job_id_nonhex_invalid_argument", t_desk_ask_audit_report_job_id_nonhex_invalid_argument},
            {"report_job_id_uppercase_invalid_argument", t_desk_ask_audit_report_job_id_uppercase_invalid_argument},
            {"report_job_id_zero_invalid_argument", t_desk_ask_audit_report_job_id_zero_invalid_argument},
            {"report_pub_id_missing_invalid_argument", t_desk_ask_audit_report_pub_id_missing_invalid_argument},
            {"report_pub_id_wrong_type_invalid_argument", t_desk_ask_audit_report_pub_id_wrong_type_invalid_argument},
            {"report_pub_id_wrong_length_invalid_argument", t_desk_ask_audit_report_pub_id_wrong_length_invalid_argument},
            {"report_pub_id_nonhex_invalid_argument", t_desk_ask_audit_report_pub_id_nonhex_invalid_argument},
            {"report_pub_id_uppercase_invalid_argument", t_desk_ask_audit_report_pub_id_uppercase_invalid_argument},
            {"report_lease_seq_missing_invalid_argument", t_desk_ask_audit_report_lease_seq_missing_invalid_argument},
            {"report_lease_seq_wrong_type_invalid_argument", t_desk_ask_audit_report_lease_seq_wrong_type_invalid_argument},
            {"report_lease_seq_zero_invalid_argument", t_desk_ask_audit_report_lease_seq_zero_invalid_argument},
            {"report_lease_seq_negative_invalid_argument", t_desk_ask_audit_report_lease_seq_negative_invalid_argument},
            {"report_lease_seq_over_int64_invalid_argument", t_desk_ask_audit_report_lease_seq_over_int64_invalid_argument})
