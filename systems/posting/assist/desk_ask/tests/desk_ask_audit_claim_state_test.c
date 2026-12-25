#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/assist/desk_ask/tests/desk_ask_bench.h"

static desk_ask_bench desk_ask_audit_claim_state_bench;

static void desk_ask_audit_claim_state_setup(ctest_t *test) {
    desk_ask_bench_job_spec spec = {.num = 1u, .channel = 7u, .approved = 1u,
                                    .due_utc = 1800000050, .text = "Claim audit post",
                                    .playbook_byte = 0xAAu};
    uint8_t job_id[ASSIST_ID_BYTES];
    uint8_t pub_id[ASSIST_ID_BYTES];
    CHECK(test, desk_ask_bench_open(&desk_ask_audit_claim_state_bench));
    CHECK_EQ_I64(test, desk_ask_bench_set_caller(&desk_ask_audit_claim_state_bench,
                                                 DESK_ASK_BENCH_WORKER, 1u), EVTEST_OK);
    CHECK(test, desk_ask_bench_seed_job(&spec, job_id, pub_id));
}

static void desk_ask_audit_claim_state_claim(ctest_t *test, int64_t now_utc) {
    desk_ask_bench_call call = {.tool = 0u, .caller = 4u, .person = DESK_ASK_BENCH_WORKER,
                                .conn = 1u, .now_utc = now_utc, .args = "{}"};
    CHECK_EQ_I64(test, desk_ask_bench_ask(&desk_ask_audit_claim_state_bench, &call), EVTEST_OK);
}

static void desk_ask_audit_claim_state_check(ctest_t *test, const char *text,
                                             uint8_t outcome, uint8_t reason) {
    assist_desk_audited audit;
    CHECK_EQ_U64(test, desk_ask_audit_claim_state_bench.reply_error, 1u);
    CHECK_EQ_STR(test, desk_ask_audit_claim_state_bench.reply_text, text);
    CHECK(test, desk_ask_bench_audit(&desk_ask_audit_claim_state_bench, &audit));
    CHECK_EQ_U64(test, audit.outcome, outcome);
    CHECK_EQ_U64(test, audit.reason, reason);
    CHECK_EQ_U64(test, desk_ask_bench_count(&desk_ask_audit_claim_state_bench, ASSIST_JOB_CLAIMED), 0u);
    CHECK(test, desk_ask_bench_records_valid(&desk_ask_audit_claim_state_bench));
}

static void t_desk_ask_audit_claim_pub_missing_bad_content(ctest_t *test) {
    desk_ask_audit_claim_state_setup(test);
    desk_ask_bench_content()->pubs[0].used = 0u;
    desk_ask_audit_claim_state_claim(test, DESK_ASK_BENCH_START_UTC);
    desk_ask_audit_claim_state_check(test, "bad_content", 2u, 7u);
}

static void t_desk_ask_audit_claim_revision_mismatch_bad_content(ctest_t *test) {
    desk_ask_audit_claim_state_setup(test);
    desk_ask_bench_content()->posts[0].revision = 2u;
    desk_ask_bench_content()->pubs[0].revision = 2u;
    desk_ask_audit_claim_state_claim(test, DESK_ASK_BENCH_START_UTC);
    desk_ask_audit_claim_state_check(test, "bad_content", 2u, 7u);
}

static void t_desk_ask_audit_claim_post_id_mismatch_bad_content(ctest_t *test) {
    desk_ask_audit_claim_state_setup(test);
    desk_ask_bench_jobs()->open_jobs[0].post_id[0] = 0xEEu;
    desk_ask_audit_claim_state_claim(test, DESK_ASK_BENCH_START_UTC);
    desk_ask_audit_claim_state_check(test, "bad_content", 2u, 7u);
}

static void t_desk_ask_audit_claim_post_hash_branch_current_bad_content(ctest_t *test) {
    desk_ask_audit_claim_state_setup(test);
    desk_ask_bench_content()->posts[0].has_approval = 0u;
    desk_ask_audit_claim_state_claim(test, DESK_ASK_BENCH_START_UTC);
    desk_ask_audit_claim_state_check(test, "bad_content", 2u, 7u);
}

static void t_desk_ask_audit_claim_approval_hash_mismatch_bad_content(ctest_t *test) {
    desk_ask_audit_claim_state_setup(test);
    desk_ask_bench_jobs()->open_jobs[0].approval_hash[0] ^= 0xFFu;
    desk_ask_audit_claim_state_claim(test, DESK_ASK_BENCH_START_UTC);
    desk_ask_audit_claim_state_check(test, "bad_content", 2u, 7u);
}

static void t_desk_ask_audit_claim_reoffer_stale_bad_content(ctest_t *test) {
    desk_ask_audit_claim_state_setup(test);
    desk_ask_audit_claim_state_claim(test, DESK_ASK_BENCH_START_UTC);
    CHECK_EQ_U64(test, desk_ask_audit_claim_state_bench.reply_error, 0u);
    desk_ask_bench_content()->posts[0].state = EDITORIAL_POST_STALE_STATE;
    desk_ask_audit_claim_state_claim(test, DESK_ASK_BENCH_START_UTC + 10);
    desk_ask_audit_claim_state_check(test, "bad_content", 2u, 7u);
}

static void t_desk_ask_audit_claim_lease_seq_saturated_unavailable_full(ctest_t *test) {
    desk_ask_audit_claim_state_setup(test);
    desk_ask_bench_state()->next_lease_seq = (uint64_t)INT64_MAX;
    desk_ask_bench_jobs()->next_lease_seq = (uint64_t)INT64_MAX;
    desk_ask_audit_claim_state_claim(test, DESK_ASK_BENCH_START_UTC);
    desk_ask_audit_claim_state_check(test, "unavailable", 2u, 9u);
}

static void t_desk_ask_audit_claim_reoffer_expired_returns_none_and_expires(ctest_t *test) {
    assist_desk_audited audit;
    assist_lease_expired expired;
    desk_ask_audit_claim_state_setup(test);
    desk_ask_audit_claim_state_claim(test, DESK_ASK_BENCH_START_UTC);
    CHECK_EQ_U64(test, desk_ask_audit_claim_state_bench.reply_error, 0u);
    desk_ask_audit_claim_state_claim(test, DESK_ASK_BENCH_START_UTC + 900);
    CHECK_EQ_U64(test, desk_ask_audit_claim_state_bench.reply_error, 0u);
    CHECK_EQ_STR(test, desk_ask_audit_claim_state_bench.reply_text, "{\"status\":\"none\"}");
    CHECK_EQ_U64(test, desk_ask_bench_count(&desk_ask_audit_claim_state_bench, ASSIST_JOB_CLAIMED), 0u);
    CHECK_EQ_U64(test, desk_ask_bench_count(&desk_ask_audit_claim_state_bench, ASSIST_LEASE_EXPIRED), 1u);
    CHECK(test, desk_ask_bench_expired(&desk_ask_audit_claim_state_bench, &expired));
    CHECK(test, desk_ask_bench_audit(&desk_ask_audit_claim_state_bench, &audit));
    CHECK_EQ_U64(test, audit.outcome, 2u);
    CHECK_EQ_U64(test, audit.reason, 5u);
    CHECK(test, desk_ask_bench_records_valid(&desk_ask_audit_claim_state_bench));
}

CTEST_SUITE("desk_ask_audit_claim_state",
            {"claim_pub_missing_bad_content", t_desk_ask_audit_claim_pub_missing_bad_content},
            {"claim_revision_mismatch_bad_content", t_desk_ask_audit_claim_revision_mismatch_bad_content},
            {"claim_post_id_mismatch_bad_content", t_desk_ask_audit_claim_post_id_mismatch_bad_content},
            {"claim_post_hash_branch_current_bad_content",
             t_desk_ask_audit_claim_post_hash_branch_current_bad_content},
            {"claim_approval_hash_mismatch_bad_content",
             t_desk_ask_audit_claim_approval_hash_mismatch_bad_content},
            {"claim_reoffer_stale_bad_content", t_desk_ask_audit_claim_reoffer_stale_bad_content},
            {"claim_lease_seq_saturated_unavailable_full",
             t_desk_ask_audit_claim_lease_seq_saturated_unavailable_full},
            {"claim_reoffer_expired_returns_none_and_expires",
             t_desk_ask_audit_claim_reoffer_expired_returns_none_and_expires})
