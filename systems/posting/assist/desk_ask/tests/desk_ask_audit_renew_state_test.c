#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/assist/desk_ask/tests/desk_ask_bench.h"

static desk_ask_bench desk_ask_audit_renew_state_bench;
static char desk_ask_audit_renew_state_args[1024];
static char desk_ask_audit_renew_state_job_hex[33];
static char desk_ask_audit_renew_state_pub_hex[33];

static void desk_ask_audit_renew_state_setup(ctest_t *test) {
    desk_ask_bench_job_spec spec = {.num = 1u, .channel = 7u, .approved = 1u,
                                    .due_utc = 1800000050, .text = "Renew audit post",
                                    .playbook_byte = 0xAAu};
    uint8_t job_id[ASSIST_ID_BYTES];
    uint8_t pub_id[ASSIST_ID_BYTES];
    CHECK(test, desk_ask_bench_open(&desk_ask_audit_renew_state_bench));
    CHECK_EQ_I64(test, desk_ask_bench_set_caller(&desk_ask_audit_renew_state_bench,
                                                 DESK_ASK_BENCH_WORKER, 1u), EVTEST_OK);
    CHECK(test, desk_ask_bench_seed_job(&spec, job_id, pub_id));
    desk_ask_bench_hex(job_id, ASSIST_ID_BYTES, desk_ask_audit_renew_state_job_hex);
    desk_ask_bench_hex(pub_id, ASSIST_ID_BYTES, desk_ask_audit_renew_state_pub_hex);
}

static void desk_ask_audit_renew_state_claim(ctest_t *test) {
    desk_ask_bench_call call = {.tool = 0u, .caller = 4u, .person = DESK_ASK_BENCH_WORKER,
                                .conn = 1u, .now_utc = DESK_ASK_BENCH_START_UTC, .args = "{}"};
    CHECK_EQ_I64(test, desk_ask_bench_ask(&desk_ask_audit_renew_state_bench, &call), EVTEST_OK);
    CHECK_EQ_U64(test, desk_ask_audit_renew_state_bench.reply_error, 0u);
}

static void desk_ask_audit_renew_state_check(ctest_t *test, const char *text,
                                             uint8_t outcome, uint8_t reason) {
    assist_desk_audited audit;
    CHECK_EQ_U64(test, desk_ask_audit_renew_state_bench.reply_error, 1u);
    CHECK_EQ_STR(test, desk_ask_audit_renew_state_bench.reply_text, text);
    CHECK(test, desk_ask_bench_audit(&desk_ask_audit_renew_state_bench, &audit));
    CHECK_EQ_U64(test, audit.outcome, outcome);
    CHECK_EQ_U64(test, audit.reason, reason);
    CHECK_EQ_U64(test, desk_ask_bench_count(&desk_ask_audit_renew_state_bench, ASSIST_LEASE_RENEWED), 0u);
    CHECK(test, desk_ask_bench_records_valid(&desk_ask_audit_renew_state_bench));
}

static void desk_ask_audit_renew_state_build(const char *job_hex, const char *lease_seq) {
    (void)snprintf(desk_ask_audit_renew_state_args, sizeof desk_ask_audit_renew_state_args,
                   "{\"job_id\":\"%s\",\"lease_seq\":%s}", job_hex, lease_seq);
}

static void t_desk_ask_audit_renew_history_reported_lease_lost(ctest_t *test) {
    desk_ask_bench_call report;
    desk_ask_bench_call renew;
    desk_ask_audit_renew_state_setup(test);
    desk_ask_audit_renew_state_claim(test);
    (void)snprintf(desk_ask_audit_renew_state_args, sizeof desk_ask_audit_renew_state_args,
                   "{\"job_id\":\"%s\",\"pub_id\":\"%s\",\"lease_seq\":1,"
                   "\"result\":\"failed\",\"stop_reason\":0,\"submitted\":false,"
                   "\"evidence_hashes\":[]}", desk_ask_audit_renew_state_job_hex,
                   desk_ask_audit_renew_state_pub_hex);
    report = (desk_ask_bench_call){.tool = 1u, .caller = 4u, .person = DESK_ASK_BENCH_WORKER,
                                   .conn = 2u, .now_utc = DESK_ASK_BENCH_START_UTC + 10,
                                   .args = desk_ask_audit_renew_state_args};
    CHECK_EQ_I64(test, desk_ask_bench_ask(&desk_ask_audit_renew_state_bench, &report), EVTEST_OK);
    CHECK_EQ_U64(test, desk_ask_audit_renew_state_bench.reply_error, 0u);
    desk_ask_audit_renew_state_build(desk_ask_audit_renew_state_job_hex, "1");
    renew = (desk_ask_bench_call){.tool = 2u, .caller = 4u, .person = DESK_ASK_BENCH_WORKER,
                                  .conn = 3u, .now_utc = DESK_ASK_BENCH_START_UTC + 20,
                                  .args = desk_ask_audit_renew_state_args};
    CHECK_EQ_I64(test, desk_ask_bench_ask(&desk_ask_audit_renew_state_bench, &renew), EVTEST_OK);
    desk_ask_audit_renew_state_check(test, "lease_lost", 2u, 5u);
}

static void t_desk_ask_audit_renew_missing_job_job_unknown(ctest_t *test) {
    desk_ask_bench_call renew;
    desk_ask_audit_renew_state_setup(test);
    desk_ask_audit_renew_state_build("99999999999999999999999999999999", "1");
    renew = (desk_ask_bench_call){.tool = 2u, .caller = 4u, .person = DESK_ASK_BENCH_WORKER,
                                  .conn = 2u, .now_utc = DESK_ASK_BENCH_START_UTC + 10,
                                  .args = desk_ask_audit_renew_state_args};
    CHECK_EQ_I64(test, desk_ask_bench_ask(&desk_ask_audit_renew_state_bench, &renew), EVTEST_OK);
    desk_ask_audit_renew_state_check(test, "job_unknown", 3u, 4u);
}

static void t_desk_ask_audit_renew_unclaimed_job_lease_lost(ctest_t *test) {
    desk_ask_bench_call renew;
    desk_ask_audit_renew_state_setup(test);
    desk_ask_audit_renew_state_build(desk_ask_audit_renew_state_job_hex, "1");
    renew = (desk_ask_bench_call){.tool = 2u, .caller = 4u, .person = DESK_ASK_BENCH_WORKER,
                                  .conn = 2u, .now_utc = DESK_ASK_BENCH_START_UTC + 10,
                                  .args = desk_ask_audit_renew_state_args};
    CHECK_EQ_I64(test, desk_ask_bench_ask(&desk_ask_audit_renew_state_bench, &renew), EVTEST_OK);
    desk_ask_audit_renew_state_check(test, "lease_lost", 2u, 5u);
}

static void t_desk_ask_audit_renew_worker_mismatch_lease_lost(ctest_t *test) {
    desk_ask_bench_call renew;
    desk_ask_audit_renew_state_setup(test);
    desk_ask_audit_renew_state_claim(test);
    CHECK_EQ_I64(test, desk_ask_bench_set_caller(&desk_ask_audit_renew_state_bench, 88u, 1u), EVTEST_OK);
    desk_ask_audit_renew_state_build(desk_ask_audit_renew_state_job_hex, "1");
    renew = (desk_ask_bench_call){.tool = 2u, .caller = 4u, .person = 88u,
                                  .conn = 2u, .now_utc = DESK_ASK_BENCH_START_UTC + 10,
                                  .args = desk_ask_audit_renew_state_args};
    CHECK_EQ_I64(test, desk_ask_bench_ask(&desk_ask_audit_renew_state_bench, &renew), EVTEST_OK);
    desk_ask_audit_renew_state_check(test, "lease_lost", 2u, 5u);
}

static void t_desk_ask_audit_renew_lease_seq_mismatch_lease_lost(ctest_t *test) {
    desk_ask_bench_call renew;
    desk_ask_audit_renew_state_setup(test);
    desk_ask_audit_renew_state_claim(test);
    desk_ask_audit_renew_state_build(desk_ask_audit_renew_state_job_hex, "2");
    renew = (desk_ask_bench_call){.tool = 2u, .caller = 4u, .person = DESK_ASK_BENCH_WORKER,
                                  .conn = 2u, .now_utc = DESK_ASK_BENCH_START_UTC + 10,
                                  .args = desk_ask_audit_renew_state_args};
    CHECK_EQ_I64(test, desk_ask_bench_ask(&desk_ask_audit_renew_state_bench, &renew), EVTEST_OK);
    desk_ask_audit_renew_state_check(test, "lease_lost", 2u, 5u);
}

static void t_desk_ask_audit_renew_job_state_not_claimed_lease_lost(ctest_t *test) {
    desk_ask_bench_call renew;
    desk_ask_audit_renew_state_setup(test);
    desk_ask_audit_renew_state_claim(test);
    desk_ask_bench_jobs()->open_jobs[0].state = DESK_JOB_UNCLAIMED;
    desk_ask_audit_renew_state_build(desk_ask_audit_renew_state_job_hex, "1");
    renew = (desk_ask_bench_call){.tool = 2u, .caller = 4u, .person = DESK_ASK_BENCH_WORKER,
                                  .conn = 2u, .now_utc = DESK_ASK_BENCH_START_UTC + 10,
                                  .args = desk_ask_audit_renew_state_args};
    CHECK_EQ_I64(test, desk_ask_bench_ask(&desk_ask_audit_renew_state_bench, &renew), EVTEST_OK);
    desk_ask_audit_renew_state_check(test, "lease_lost", 2u, 5u);
}

static void t_desk_ask_audit_renew_expired_lease_leaves_no_renew(ctest_t *test) {
    desk_ask_bench_call renew;
    assist_lease_expired expired;
    desk_ask_audit_renew_state_setup(test);
    desk_ask_audit_renew_state_claim(test);
    desk_ask_audit_renew_state_build(desk_ask_audit_renew_state_job_hex, "1");
    renew = (desk_ask_bench_call){.tool = 2u, .caller = 4u, .person = DESK_ASK_BENCH_WORKER,
                                  .conn = 2u, .now_utc = DESK_ASK_BENCH_START_UTC + 900,
                                  .args = desk_ask_audit_renew_state_args};
    CHECK_EQ_I64(test, desk_ask_bench_ask(&desk_ask_audit_renew_state_bench, &renew), EVTEST_OK);
    desk_ask_audit_renew_state_check(test, "lease_lost", 2u, 5u);
    CHECK_EQ_U64(test, desk_ask_bench_count(&desk_ask_audit_renew_state_bench, ASSIST_LEASE_EXPIRED), 1u);
    CHECK(test, desk_ask_bench_expired(&desk_ask_audit_renew_state_bench, &expired));
    CHECK_EQ_U64(test, expired.lease_seq, 1u);
}

CTEST_SUITE("desk_ask_audit_renew_state",
            {"renew_history_reported_lease_lost", t_desk_ask_audit_renew_history_reported_lease_lost},
            {"renew_missing_job_job_unknown", t_desk_ask_audit_renew_missing_job_job_unknown},
            {"renew_unclaimed_job_lease_lost", t_desk_ask_audit_renew_unclaimed_job_lease_lost},
            {"renew_worker_mismatch_lease_lost", t_desk_ask_audit_renew_worker_mismatch_lease_lost},
            {"renew_lease_seq_mismatch_lease_lost", t_desk_ask_audit_renew_lease_seq_mismatch_lease_lost},
            {"renew_job_state_not_claimed_lease_lost",
             t_desk_ask_audit_renew_job_state_not_claimed_lease_lost},
            {"renew_expired_lease_leaves_no_renew", t_desk_ask_audit_renew_expired_lease_leaves_no_renew})
