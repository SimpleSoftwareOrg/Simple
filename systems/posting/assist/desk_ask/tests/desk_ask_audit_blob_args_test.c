#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/assist/desk_ask/tests/desk_ask_bench.h"

static desk_ask_bench desk_ask_audit_blob_args_bench;
static char desk_ask_audit_blob_args_hex[33];
static char desk_ask_audit_blob_args_text[512];

static void desk_ask_audit_blob_args_expect(ctest_t *test, const char *args) {
    desk_ask_bench_call call = {.tool = 12u, .caller = 4u, .person = DESK_ASK_BENCH_WORKER,
                                .conn = 1u, .args = args};
    assist_desk_blob_audited audit;
    CHECK(test, desk_ask_bench_open(&desk_ask_audit_blob_args_bench));
    CHECK_EQ_I64(test, desk_ask_bench_set_caller(&desk_ask_audit_blob_args_bench,
                                                 DESK_ASK_BENCH_WORKER, 1u), EVTEST_OK);
    CHECK_EQ_I64(test, desk_ask_bench_ask(&desk_ask_audit_blob_args_bench, &call), EVTEST_OK);
    CHECK_EQ_U64(test, desk_ask_audit_blob_args_bench.reply_error, 1u);
    CHECK_EQ_STR(test, desk_ask_audit_blob_args_bench.reply_text, "invalid_argument");
    CHECK(test, desk_ask_bench_blob_audit(&desk_ask_audit_blob_args_bench, &audit));
    CHECK_EQ_U64(test, audit.outcome, 4u);
    CHECK_EQ_U64(test, audit.reason, 3u);
    CHECK_EQ_U64(test, desk_ask_bench_count(&desk_ask_audit_blob_args_bench, ASSIST_LEASE_EXPIRED), 0u);
    CHECK(test, desk_ask_bench_records_valid(&desk_ask_audit_blob_args_bench));
}

static void t_desk_ask_audit_blob_duplicate_key_invalid_argument(ctest_t *test) {
    desk_ask_audit_blob_args_expect(test,
        "{\"job_id\":\"11111111111111111111111111111111\","
        "\"job_id\":\"11111111111111111111111111111111\",\"lease_seq\":1,"
        "\"hash\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"}");
}

static void t_desk_ask_audit_blob_non_object_invalid_argument(ctest_t *test) {
    desk_ask_audit_blob_args_expect(test, "[]");
}

static void t_desk_ask_audit_blob_job_id_missing_invalid_argument(ctest_t *test) {
    desk_ask_audit_blob_args_expect(test,
        "{\"lease_seq\":1,"
        "\"hash\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"}");
}

static void t_desk_ask_audit_blob_job_id_wrong_type_invalid_argument(ctest_t *test) {
    desk_ask_audit_blob_args_expect(test,
        "{\"job_id\":1,\"lease_seq\":1,"
        "\"hash\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"}");
}

static void t_desk_ask_audit_blob_job_id_wrong_length_invalid_argument(ctest_t *test) {
    desk_ask_audit_blob_args_expect(test,
        "{\"job_id\":\"1111111111111111111111111111111\",\"lease_seq\":1,"
        "\"hash\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"}");
}

static void t_desk_ask_audit_blob_job_id_nonhex_invalid_argument(ctest_t *test) {
    desk_ask_audit_blob_args_expect(test,
        "{\"job_id\":\"gggggggggggggggggggggggggggggggg\",\"lease_seq\":1,"
        "\"hash\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"}");
}

static void t_desk_ask_audit_blob_job_id_uppercase_invalid_argument(ctest_t *test) {
    desk_ask_audit_blob_args_expect(test,
        "{\"job_id\":\"AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA\",\"lease_seq\":1,"
        "\"hash\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"}");
}

static void t_desk_ask_audit_blob_job_id_zero_invalid_argument(ctest_t *test) {
    desk_ask_audit_blob_args_expect(test,
        "{\"job_id\":\"00000000000000000000000000000000\",\"lease_seq\":1,"
        "\"hash\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"}");
}

static void t_desk_ask_audit_blob_lease_seq_missing_invalid_argument(ctest_t *test) {
    desk_ask_audit_blob_args_expect(test,
        "{\"job_id\":\"11111111111111111111111111111111\","
        "\"hash\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"}");
}

static void t_desk_ask_audit_blob_lease_seq_wrong_type_invalid_argument(ctest_t *test) {
    desk_ask_audit_blob_args_expect(test,
        "{\"job_id\":\"11111111111111111111111111111111\",\"lease_seq\":\"1\","
        "\"hash\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"}");
}

static void t_desk_ask_audit_blob_lease_seq_zero_invalid_argument(ctest_t *test) {
    desk_ask_audit_blob_args_expect(test,
        "{\"job_id\":\"11111111111111111111111111111111\",\"lease_seq\":0,"
        "\"hash\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"}");
}

static void t_desk_ask_audit_blob_lease_seq_negative_invalid_argument(ctest_t *test) {
    desk_ask_audit_blob_args_expect(test,
        "{\"job_id\":\"11111111111111111111111111111111\",\"lease_seq\":-1,"
        "\"hash\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"}");
}

static void t_desk_ask_audit_blob_lease_seq_over_int64_invalid_argument(ctest_t *test) {
    desk_ask_audit_blob_args_expect(test,
        "{\"job_id\":\"11111111111111111111111111111111\",\"lease_seq\":9223372036854775808,"
        "\"hash\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"}");
}

static void t_desk_ask_audit_blob_hash_missing_invalid_argument(ctest_t *test) {
    desk_ask_audit_blob_args_expect(test,
        "{\"job_id\":\"11111111111111111111111111111111\",\"lease_seq\":1}");
}

static void t_desk_ask_audit_blob_hash_wrong_type_invalid_argument(ctest_t *test) {
    desk_ask_audit_blob_args_expect(test,
        "{\"job_id\":\"11111111111111111111111111111111\",\"lease_seq\":1,\"hash\":1}");
}

static void t_desk_ask_audit_blob_hash_wrong_length_invalid_argument(ctest_t *test) {
    desk_ask_audit_blob_args_expect(test,
        "{\"job_id\":\"11111111111111111111111111111111\",\"lease_seq\":1,"
        "\"hash\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"}");
}

static void t_desk_ask_audit_blob_hash_nonhex_invalid_argument(ctest_t *test) {
    desk_ask_audit_blob_args_expect(test,
        "{\"job_id\":\"11111111111111111111111111111111\",\"lease_seq\":1,"
        "\"hash\":\"gggggggggggggggggggggggggggggggggggggggggggggggggggggggggggggggg\"}");
}

static void t_desk_ask_audit_blob_hash_uppercase_invalid_argument(ctest_t *test) {
    desk_ask_audit_blob_args_expect(test,
        "{\"job_id\":\"11111111111111111111111111111111\",\"lease_seq\":1,"
        "\"hash\":\"AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA\"}");
}

static void t_desk_ask_audit_blob_hash_zero_invalid_argument(ctest_t *test) {
    desk_ask_audit_blob_args_expect(test,
        "{\"job_id\":\"11111111111111111111111111111111\",\"lease_seq\":1,"
        "\"hash\":\"0000000000000000000000000000000000000000000000000000000000000000\"}");
}

static void desk_ask_audit_blob_state_setup(ctest_t *test) {
    desk_ask_bench_job_spec spec = {.num = 1u, .channel = 7u, .approved = 1u,
                                    .due_utc = 1800000050, .text = "Blob audit post",
                                    .playbook_byte = 0xAAu};
    uint8_t job_id[ASSIST_ID_BYTES];
    uint8_t pub_id[ASSIST_ID_BYTES];
    desk_ask_bench_call claim = {.tool = 0u, .caller = 4u, .person = DESK_ASK_BENCH_WORKER,
                                 .conn = 1u, .now_utc = DESK_ASK_BENCH_START_UTC, .args = "{}"};
    CHECK(test, desk_ask_bench_open(&desk_ask_audit_blob_args_bench));
    CHECK_EQ_I64(test, desk_ask_bench_set_caller(&desk_ask_audit_blob_args_bench,
                                                 DESK_ASK_BENCH_WORKER, 1u), EVTEST_OK);
    CHECK(test, desk_ask_bench_seed_job(&spec, job_id, pub_id));
    CHECK_EQ_I64(test, desk_ask_bench_ask(&desk_ask_audit_blob_args_bench, &claim), EVTEST_OK);
    CHECK_EQ_U64(test, desk_ask_audit_blob_args_bench.reply_error, 0u);
    desk_ask_bench_hex(job_id, ASSIST_ID_BYTES, desk_ask_audit_blob_args_hex);
}

static void t_desk_ask_audit_blob_job_not_active_not_found(ctest_t *test) {
    desk_ask_bench_call call;
    assist_desk_blob_audited audit;
    desk_ask_audit_blob_state_setup(test);
    desk_ask_bench_jobs()->open_jobs[0].state = DESK_JOB_REPORTED;
    (void)snprintf(desk_ask_audit_blob_args_text, sizeof desk_ask_audit_blob_args_text,
                   "{\"job_id\":\"%s\",\"lease_seq\":1,"
                   "\"hash\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"}",
                   desk_ask_audit_blob_args_hex);
    call = (desk_ask_bench_call){.tool = 12u, .caller = 4u, .person = DESK_ASK_BENCH_WORKER,
                                 .conn = 2u, .now_utc = DESK_ASK_BENCH_START_UTC + 10,
                                 .args = desk_ask_audit_blob_args_text};
    CHECK_EQ_I64(test, desk_ask_bench_ask(&desk_ask_audit_blob_args_bench, &call), EVTEST_OK);
    CHECK_EQ_U64(test, desk_ask_audit_blob_args_bench.reply_error, 1u);
    CHECK_EQ_STR(test, desk_ask_audit_blob_args_bench.reply_text, "not_found");
    CHECK(test, desk_ask_bench_blob_audit(&desk_ask_audit_blob_args_bench, &audit));
    CHECK_EQ_U64(test, audit.outcome, 3u);
    CHECK_EQ_U64(test, audit.reason, 4u);
    CHECK(test, desk_ask_bench_records_valid(&desk_ask_audit_blob_args_bench));
}

CTEST_SUITE("desk_ask_audit_blob_args",
            {"blob_duplicate_key_invalid_argument", t_desk_ask_audit_blob_duplicate_key_invalid_argument},
            {"blob_non_object_invalid_argument", t_desk_ask_audit_blob_non_object_invalid_argument},
            {"blob_job_id_missing_invalid_argument", t_desk_ask_audit_blob_job_id_missing_invalid_argument},
            {"blob_job_id_wrong_type_invalid_argument", t_desk_ask_audit_blob_job_id_wrong_type_invalid_argument},
            {"blob_job_id_wrong_length_invalid_argument",
             t_desk_ask_audit_blob_job_id_wrong_length_invalid_argument},
            {"blob_job_id_nonhex_invalid_argument", t_desk_ask_audit_blob_job_id_nonhex_invalid_argument},
            {"blob_job_id_uppercase_invalid_argument",
             t_desk_ask_audit_blob_job_id_uppercase_invalid_argument},
            {"blob_job_id_zero_invalid_argument", t_desk_ask_audit_blob_job_id_zero_invalid_argument},
            {"blob_lease_seq_missing_invalid_argument", t_desk_ask_audit_blob_lease_seq_missing_invalid_argument},
            {"blob_lease_seq_wrong_type_invalid_argument",
             t_desk_ask_audit_blob_lease_seq_wrong_type_invalid_argument},
            {"blob_lease_seq_zero_invalid_argument", t_desk_ask_audit_blob_lease_seq_zero_invalid_argument},
            {"blob_lease_seq_negative_invalid_argument",
             t_desk_ask_audit_blob_lease_seq_negative_invalid_argument},
            {"blob_lease_seq_over_int64_invalid_argument",
             t_desk_ask_audit_blob_lease_seq_over_int64_invalid_argument},
            {"blob_hash_missing_invalid_argument", t_desk_ask_audit_blob_hash_missing_invalid_argument},
            {"blob_hash_wrong_type_invalid_argument", t_desk_ask_audit_blob_hash_wrong_type_invalid_argument},
            {"blob_hash_wrong_length_invalid_argument", t_desk_ask_audit_blob_hash_wrong_length_invalid_argument},
            {"blob_hash_nonhex_invalid_argument", t_desk_ask_audit_blob_hash_nonhex_invalid_argument},
            {"blob_hash_uppercase_invalid_argument", t_desk_ask_audit_blob_hash_uppercase_invalid_argument},
            {"blob_hash_zero_invalid_argument", t_desk_ask_audit_blob_hash_zero_invalid_argument},
            {"blob_job_not_active_not_found", t_desk_ask_audit_blob_job_not_active_not_found})
