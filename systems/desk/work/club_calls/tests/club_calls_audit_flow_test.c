#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/club_calls/tests/club_calls_audit_kit.h"

typedef struct club_calls_audit_claim_case {
    uint8_t outcome;
    uint8_t verdict;
    uint8_t expected_claim;
    uint32_t transient;
    uint32_t refused;
} club_calls_audit_claim_case;

typedef struct club_calls_audit_report_case {
    uint8_t outcome;
    uint8_t verdict;
    uint32_t retry_after;
    uint8_t has_done;
    uint8_t done_outcome;
    uint8_t cleared;
    uint32_t retry_wait;
} club_calls_audit_report_case;

typedef struct club_calls_audit_renew_case {
    uint8_t outcome;
    uint8_t verdict;
    uint8_t done_outcome;
    uint8_t stop_outcome;
    uint8_t stop_reason;
    uint8_t lease_lost;
    uint32_t renews_ok;
    uint32_t leases_lost;
    uint32_t renew_wait;
} club_calls_audit_renew_case;

static club_calls_bench club_calls_audit_flow_bench;

static bool club_calls_audit_flow_tick_want(ctest_t *test, uint32_t missed, outcall_want *want) {
    CHECK(test, club_calls_bench_tick(&club_calls_audit_flow_bench, missed));
    CHECK(test, club_calls_audit_copy_output(&club_calls_audit_flow_bench, WORK_OUTCALL_WANT, want, sizeof *want));
    return true;
}

static void club_calls_audit_flow_result_for(outcall_result *res, uint8_t outcome, uint8_t verdict,
                                             uint32_t retry_after) {
    club_calls_done_arg arg = {.verdict = verdict};
    *res = (outcall_result){.outcome = outcome, .http_status = 200u, .retry_after_s = retry_after};
    memcpy(res->done_arg, &arg, sizeof arg);
}

static void club_calls_audit_flow_report_ready(ctest_t *test, uint32_t *call) {
    work_site_start_refused refused = {.reason = WORK_START_RESTING};
    outcall_want want;
    refused.site_key[0] = 1u;
    CHECK(test, club_calls_audit_setup_claimed(&club_calls_audit_flow_bench, 0u));
    CHECK(test, club_calls_bench_step(&club_calls_audit_flow_bench, WORK_SITE_START_REFUSED,
                                      &refused, sizeof refused));
    CHECK(test, club_calls_bench_tick(&club_calls_audit_flow_bench, 0u));
    CHECK(test, club_calls_audit_flow_tick_want(test, 0u, &want));
    CHECK_EQ_U64(test, want.operation, CLUB_OP_REPORT);
    *call = want.call;
}

static void club_calls_audit_flow_renew_ready(ctest_t *test, uint32_t *call) {
    work_run_started started = {.run_id = 3u, .step_count = 1u, .site_id = 1u};
    const club_calls_state *state;
    outcall_want want;
    CHECK(test, club_calls_audit_setup_claimed(&club_calls_audit_flow_bench, 60u));
    state = club_calls_bench_state(&club_calls_audit_flow_bench);
    CHECK(test, state != NULL);
    if (state == NULL) return;
    memcpy(started.job_id, state->active_job.job_id, WORK_CLUB_ID_BYTES);
    CHECK(test, club_calls_bench_step(&club_calls_audit_flow_bench, WORK_RUN_STARTED, &started, sizeof started));
    CHECK(test, club_calls_bench_tick(&club_calls_audit_flow_bench, 0u));
    CHECK(test, club_calls_audit_flow_tick_want(test, 59u, &want));
    CHECK_EQ_U64(test, want.operation, CLUB_OP_RENEW);
    *call = want.call;
}

static void club_calls_audit_flow_open_claim_want(ctest_t *test, outcall_want *want) {
    CHECK(test, club_calls_bench_open(&club_calls_audit_flow_bench));
    CHECK(test, club_calls_bench_config(&club_calls_audit_flow_bench, 60u, 5u, 300u));
    CHECK(test, club_calls_bench_unlock(&club_calls_audit_flow_bench));
    CHECK(test, club_calls_bench_tick(&club_calls_audit_flow_bench, 0u));
    CHECK(test, club_calls_audit_copy_output(&club_calls_audit_flow_bench, WORK_OUTCALL_WANT, want, sizeof *want));
}

static void club_calls_audit_flow_start_claim_timeout(ctest_t *test, uint64_t *go_seq) {
    outcall_want want;
    club_calls_audit_flow_open_claim_want(test, &want);
    CHECK(test, club_calls_audit_start_go(&club_calls_audit_flow_bench, CLUB_OP_CLAIM, want.call, go_seq));
    CHECK(test, club_calls_bench_answer_outcome(&club_calls_audit_flow_bench, *go_seq, OUTCALL_OUTCOME_TIMEOUT, 0u));
    CHECK_EQ_U64(test, club_calls_bench_count_out(&club_calls_audit_flow_bench, WORK_OUTCALL_RESULT), 1u);
}

static void t_club_calls_audit_answered_reply_for_answered_call_ignored(ctest_t *test) {
    uint64_t go_seq = 0u;
    club_calls_audit_flow_start_claim_timeout(test, &go_seq);
    club_calls_audit_save_state(&club_calls_audit_flow_bench);
    CHECK(test, club_calls_bench_answer_outcome(&club_calls_audit_flow_bench, go_seq, OUTCALL_OUTCOME_TIMEOUT, 0u));
    CHECK(test, club_calls_audit_state_unchanged(&club_calls_audit_flow_bench));
    CHECK_EQ_U64(test, evtest_output_count(&club_calls_audit_flow_bench.kit.bench), 0u);
}

static void t_club_calls_audit_answered_reply_for_unknown_call_ignored(ctest_t *test) {
    uint64_t go_seq = 0u;
    club_calls_audit_flow_start_claim_timeout(test, &go_seq);
    club_calls_audit_save_state(&club_calls_audit_flow_bench);
    CHECK(test, club_calls_bench_answer_outcome(&club_calls_audit_flow_bench, 999u, OUTCALL_OUTCOME_OK, 200u));
    CHECK(test, club_calls_audit_state_unchanged(&club_calls_audit_flow_bench));
    CHECK_EQ_U64(test, evtest_output_count(&club_calls_audit_flow_bench.kit.bench), 0u);
}

static void t_club_calls_audit_done_for_call_not_active_or_wrong_service_is_ignored(ctest_t *test) {
    outcall_result res;
    outcall_done done;
    CHECK(test, club_calls_audit_setup_claimed(&club_calls_audit_flow_bench, 60u));
    club_calls_audit_flow_result_for(&res, OUTCALL_OUTCOME_TIMEOUT, 0u, 0u);
    club_calls_audit_save_state(&club_calls_audit_flow_bench);
    CHECK(test, club_calls_audit_finish_done(&club_calls_audit_flow_bench, CLUB_OP_CLAIM, 999u, &res));
    CHECK(test, club_calls_audit_state_unchanged(&club_calls_audit_flow_bench));
    CHECK_EQ_U64(test, evtest_output_count(&club_calls_audit_flow_bench.kit.bench), 0u);
    done = (outcall_done){.call = club_calls_bench_state(&club_calls_audit_flow_bench)->active_call,
                          .service = 2u, .operation = CLUB_OP_CLAIM, .outcome = OUTCALL_OUTCOME_TIMEOUT};
    CHECK(test, club_calls_bench_step(&club_calls_audit_flow_bench, WORK_OUTCALL_DONE, &done, sizeof done));
    CHECK(test, club_calls_audit_state_unchanged(&club_calls_audit_flow_bench));
    CHECK_EQ_U64(test, evtest_output_count(&club_calls_audit_flow_bench.kit.bench), 0u);
}

static void t_club_calls_audit_go_refuses_bad_service_and_reports_bad_operation(ctest_t *test) {
    outcall_go go_ev = {.starts = 1u, .call = 1u, .service = 2u, .operation = CLUB_OP_CLAIM,
                        .budget_ms = 5000u, .attempt = 1u};
    outcall_result res;
    CHECK(test, club_calls_bench_open(&club_calls_audit_flow_bench));
    CHECK(test, club_calls_bench_config(&club_calls_audit_flow_bench, 60u, 5u, 300u));
    club_calls_audit_save_state(&club_calls_audit_flow_bench);
    CHECK(test, club_calls_bench_step(&club_calls_audit_flow_bench, WORK_OUTCALL_GO, &go_ev, sizeof go_ev));
    CHECK(test, club_calls_audit_state_unchanged(&club_calls_audit_flow_bench));
    CHECK_EQ_U64(test, evtest_output_count(&club_calls_audit_flow_bench.kit.bench), 0u);
    go_ev.service = 1u;
    go_ev.operation = 0u;
    CHECK(test, club_calls_bench_step(&club_calls_audit_flow_bench, WORK_OUTCALL_GO, &go_ev, sizeof go_ev));
    CHECK(test, club_calls_audit_state_unchanged(&club_calls_audit_flow_bench));
    CHECK_EQ_U64(test, club_calls_bench_count_out(&club_calls_audit_flow_bench, WORK_OUTCALL_RESULT), 1u);
    CHECK(test, club_calls_audit_copy_output(&club_calls_audit_flow_bench, WORK_OUTCALL_RESULT, &res, sizeof res));
    CHECK_EQ_U64(test, res.outcome, OUTCALL_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, res.exchanged, 0u);
    go_ev.operation = 4u;
    CHECK(test, club_calls_bench_step(&club_calls_audit_flow_bench, WORK_OUTCALL_GO, &go_ev, sizeof go_ev));
    CHECK(test, club_calls_audit_copy_output(&club_calls_audit_flow_bench, WORK_OUTCALL_RESULT, &res, sizeof res));
    CHECK_EQ_U64(test, res.outcome, OUTCALL_OUTCOME_REFUSED);
}

static void club_calls_audit_flow_check_bad_job_report(ctest_t *test, const club_calls_done_arg *arg) {
    work_club_claim_done claim_done;
    work_club_report_queued report;
    CHECK(test, club_calls_audit_copy_output(&club_calls_audit_flow_bench, WORK_CLUB_CLAIM_DONE,
                                             &claim_done, sizeof claim_done));
    CHECK_EQ_U64(test, claim_done.outcome, WORK_CLUB_CLAIM_BAD_JOB);
    CHECK(test, club_calls_audit_copy_output(&club_calls_audit_flow_bench, WORK_CLUB_REPORT_QUEUED,
                                             &report, sizeof report));
    CHECK_EQ_U64(test, report.result, WORK_CLUB_RES_FAILED);
    CHECK_EQ_U64(test, report.bad_job, 1u);
    CHECK_EQ_U64(test, report.lease_seq, arg->lease_seq);
    CHECK_EQ_MEM(test, report.job_id, WORK_CLUB_ID_BYTES, arg->job_id, WORK_CLUB_ID_BYTES);
    CHECK_EQ_U64(test, report.pub_id[0], 0u);
}

static void t_club_calls_audit_claim_done_no_job_outcome(ctest_t *test) {
    outcall_result res;
    outcall_want want;
    work_club_claim_done claim_done;
    club_calls_audit_flow_open_claim_want(test, &want);
    club_calls_audit_flow_result_for(&res, OUTCALL_OUTCOME_OK, CLUB_VERDICT_NO_JOB, 0u);
    CHECK(test, club_calls_audit_finish_done(&club_calls_audit_flow_bench, CLUB_OP_CLAIM, want.call, &res));
    CHECK(test, club_calls_audit_copy_output(&club_calls_audit_flow_bench, WORK_CLUB_CLAIM_DONE,
                                             &claim_done, sizeof claim_done));
    CHECK_EQ_U64(test, claim_done.outcome, WORK_CLUB_CLAIM_EMPTY);
    CHECK_EQ_U64(test, club_calls_bench_state(&club_calls_audit_flow_bench)->phase, CLUB_PHASE_IDLE);
    CHECK_EQ_U64(test, club_calls_bench_state(&club_calls_audit_flow_bench)->claim_wait_s, 10u);
    CHECK(test, club_calls_bench_tick(&club_calls_audit_flow_bench, 0u));
    CHECK(test, club_calls_bench_tick(&club_calls_audit_flow_bench, 9u));
    CHECK(test, club_calls_audit_copy_output(&club_calls_audit_flow_bench, WORK_OUTCALL_WANT, &want, sizeof want));
}

static void t_club_calls_audit_claim_done_bad_job_with_ids_queues_report(ctest_t *test) {
    outcall_result res;
    outcall_want want;
    club_calls_done_arg arg = {.verdict = CLUB_VERDICT_BAD_JOB, .lease_seq = 77u, .has_bad_ids = 1u};
    club_calls_audit_flow_open_claim_want(test, &want);
    club_calls_bench_fill(arg.job_id, WORK_CLUB_ID_BYTES, 3u);
    res = (outcall_result){.outcome = OUTCALL_OUTCOME_OK, .http_status = 200u};
    memcpy(res.done_arg, &arg, sizeof arg);
    CHECK(test, club_calls_audit_finish_done(&club_calls_audit_flow_bench, CLUB_OP_CLAIM, want.call, &res));
    club_calls_audit_flow_check_bad_job_report(test, &arg);
}

static void t_club_calls_audit_claim_done_outcome_table(ctest_t *test) {
    static const club_calls_audit_claim_case cases[] = {
        {OUTCALL_OUTCOME_OK, CLUB_VERDICT_JOB, WORK_CLUB_CLAIM_FAILED, 1u, 0u},
        {OUTCALL_OUTCOME_TIMEOUT, 0u, WORK_CLUB_CLAIM_FAILED, 1u, 0u},
        {OUTCALL_OUTCOME_REFUSED, 0u, WORK_CLUB_CLAIM_REFUSED, 0u, 1u},
        {OUTCALL_OUTCOME_UNAUTHORIZED, 0u, WORK_CLUB_CLAIM_REFUSED, 0u, 1u}
    };
    for (size_t index = 0u; index < sizeof cases / sizeof cases[0]; index++) {
        outcall_result res;
        outcall_want want;
        work_club_claim_done claim_done;
        const club_calls_counters *counters;
        CHECK(test, club_calls_bench_open(&club_calls_audit_flow_bench));
        CHECK(test, club_calls_bench_config(&club_calls_audit_flow_bench, 60u, 5u, 300u));
        CHECK(test, club_calls_bench_unlock(&club_calls_audit_flow_bench));
        CHECK(test, club_calls_bench_tick(&club_calls_audit_flow_bench, 0u));
        CHECK(test, club_calls_audit_copy_output(&club_calls_audit_flow_bench, WORK_OUTCALL_WANT,
                                                 &want, sizeof want));
        club_calls_audit_flow_result_for(&res, cases[index].outcome, cases[index].verdict, 0u);
        CHECK(test, club_calls_audit_finish_done(&club_calls_audit_flow_bench, CLUB_OP_CLAIM, want.call, &res));
        CHECK(test, club_calls_audit_copy_output(&club_calls_audit_flow_bench, WORK_CLUB_CLAIM_DONE,
                                                 &claim_done, sizeof claim_done));
        CHECK_EQ_U64(test, claim_done.outcome, cases[index].expected_claim);
        counters = club_calls_get_counters(club_calls_bench_state(&club_calls_audit_flow_bench));
        CHECK_EQ_U64(test, counters->transient_fails, cases[index].transient);
        CHECK_EQ_U64(test, counters->refused_count, cases[index].refused);
    }
}

static void t_club_calls_audit_report_done_outcome_table(ctest_t *test) {
    static const club_calls_audit_report_case cases[] = {
        {OUTCALL_OUTCOME_OK, CLUB_VERDICT_ACKED, 0u, 1u, WORK_CLUB_REP_ACKED, 1u, 0u},
        {OUTCALL_OUTCOME_REFUSED, CLUB_VERDICT_LEASE_LOST, 0u, 1u, WORK_CLUB_REP_LEASE_LOST, 1u, 0u},
        {OUTCALL_OUTCOME_REFUSED, CLUB_VERDICT_JOB_UNKNOWN, 0u, 1u, WORK_CLUB_REP_JOB_UNKNOWN, 1u, 0u},
        {OUTCALL_OUTCOME_REFUSED, CLUB_VERDICT_NOT_ALLOWED, 0u, 1u, WORK_CLUB_REP_NOT_ALLOWED, 1u, 0u},
        {OUTCALL_OUTCOME_UNAUTHORIZED, 0u, 0u, 1u, WORK_CLUB_REP_NOT_ALLOWED, 1u, 0u},
        {OUTCALL_OUTCOME_TIMEOUT, 0u, 0u, 0u, 0u, 0u, 10u},
        {OUTCALL_OUTCOME_TIMEOUT, 0u, 120u, 0u, 0u, 0u, 120u}
    };
    for (size_t index = 0u; index < sizeof cases / sizeof cases[0]; index++) {
        outcall_result res;
        work_club_report_done done;
        uint32_t call = 0u;
        club_calls_audit_flow_report_ready(test, &call);
        club_calls_audit_flow_result_for(&res, cases[index].outcome, cases[index].verdict, cases[index].retry_after);
        CHECK(test, club_calls_audit_finish_done(&club_calls_audit_flow_bench, CLUB_OP_REPORT, call, &res));
        CHECK_EQ_U64(test, club_calls_bench_count_out(&club_calls_audit_flow_bench, WORK_CLUB_REPORT_DONE),
                     cases[index].has_done);
        if (cases[index].has_done != 0u) {
            CHECK(test, club_calls_audit_copy_output(&club_calls_audit_flow_bench, WORK_CLUB_REPORT_DONE,
                                                     &done, sizeof done));
            CHECK_EQ_U64(test, done.outcome, cases[index].done_outcome);
        }
        CHECK_EQ_U64(test, club_calls_bench_state(&club_calls_audit_flow_bench)->has_report,
                     cases[index].cleared != 0u ? 0u : 1u);
        CHECK_EQ_U64(test, club_calls_bench_state(&club_calls_audit_flow_bench)->retry_wait_s,
                     cases[index].retry_wait);
    }
}

static void club_calls_audit_flow_check_renew_case(ctest_t *test, const club_calls_audit_renew_case *expected) {
    work_club_claim_done claim_done;
    work_run_stop_wanted stop;
    const club_calls_counters *counters;
    if (expected->done_outcome != 0u) {
        CHECK(test, club_calls_audit_copy_output(&club_calls_audit_flow_bench, WORK_CLUB_CLAIM_DONE,
                                                 &claim_done, sizeof claim_done));
        CHECK_EQ_U64(test, claim_done.outcome, expected->done_outcome);
        CHECK_EQ_U64(test, claim_done.lease_seq, 15u);
    } else {
        CHECK_EQ_U64(test, club_calls_bench_count_out(&club_calls_audit_flow_bench, WORK_CLUB_CLAIM_DONE), 0u);
    }
    if (expected->stop_outcome != 0u) {
        CHECK(test, club_calls_audit_copy_output(&club_calls_audit_flow_bench, WORK_RUN_STOP_WANTED,
                                                 &stop, sizeof stop));
        CHECK_EQ_U64(test, stop.reason, expected->stop_reason);
        CHECK_EQ_U64(test, stop.run_id, 3u);
    } else {
        CHECK_EQ_U64(test, club_calls_bench_count_out(&club_calls_audit_flow_bench, WORK_RUN_STOP_WANTED), 0u);
    }
    counters = club_calls_get_counters(club_calls_bench_state(&club_calls_audit_flow_bench));
    CHECK_EQ_U64(test, counters->renews_ok, expected->renews_ok);
    CHECK_EQ_U64(test, counters->leases_lost, expected->leases_lost);
    CHECK_EQ_U64(test, club_calls_bench_state(&club_calls_audit_flow_bench)->lease_lost, expected->lease_lost);
    CHECK_EQ_U64(test, club_calls_bench_state(&club_calls_audit_flow_bench)->renew_wait_s, expected->renew_wait);
}

static void t_club_calls_audit_renew_done_outcome_table(ctest_t *test) {
    static const club_calls_audit_renew_case cases[] = {
        {OUTCALL_OUTCOME_OK, CLUB_VERDICT_RENEWED, WORK_CLUB_CLAIM_RENEWED, 0u, 0u, 0u, 1u, 0u, 60u},
        {OUTCALL_OUTCOME_REFUSED, CLUB_VERDICT_LEASE_LOST, WORK_CLUB_CLAIM_LEASE_LOST,
         WORK_STOP_REQ_LEASE_LOST, 1u, 1u, 0u, 1u, 5u},
        {OUTCALL_OUTCOME_REFUSED, CLUB_VERDICT_JOB_UNKNOWN, WORK_CLUB_CLAIM_LEASE_LOST,
         WORK_STOP_REQ_JOB_UNKNOWN, 2u, 1u, 0u, 1u, 5u},
        {OUTCALL_OUTCOME_REFUSED, CLUB_VERDICT_NOT_ALLOWED, WORK_CLUB_CLAIM_LEASE_LOST,
         WORK_STOP_REQ_NOT_ALLOWED, 3u, 1u, 0u, 1u, 5u},
        {OUTCALL_OUTCOME_UNAUTHORIZED, 0u, WORK_CLUB_CLAIM_LEASE_LOST,
         WORK_STOP_REQ_LEASE_LOST, 1u, 1u, 0u, 1u, 5u},
        {OUTCALL_OUTCOME_REFUSED, CLUB_VERDICT_NOT_SENDABLE, WORK_CLUB_CLAIM_STOPPED,
         WORK_STOP_REQ_NOT_SENDABLE, 4u, 0u, 0u, 0u, 60u},
        {OUTCALL_OUTCOME_TIMEOUT, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 5u}
    };
    for (size_t index = 0u; index < sizeof cases / sizeof cases[0]; index++) {
        outcall_result res;
        uint32_t call = 0u;
        club_calls_audit_flow_renew_ready(test, &call);
        club_calls_audit_flow_result_for(&res, cases[index].outcome, cases[index].verdict, 0u);
        CHECK(test, club_calls_audit_finish_done(&club_calls_audit_flow_bench, CLUB_OP_RENEW, call, &res));
        club_calls_audit_flow_check_renew_case(test, &cases[index]);
    }
}

static const char club_calls_audit_flow_withdrawn_body[] =
    "{\"jsonrpc\":\"2.0\",\"result\":{\"isError\":true,\"content\":[{\"type\":\"text\","
    "\"text\":\"bad_content: the post was withdrawn\"}]}}";

static void club_calls_audit_flow_renew_withdrawn(ctest_t *test) {
    outcall_result res;
    uint64_t go_seq = 0u;
    uint32_t call = 0u;
    club_calls_audit_flow_renew_ready(test, &call);
    CHECK(test, club_calls_audit_start_go(&club_calls_audit_flow_bench, CLUB_OP_RENEW, call, &go_seq));
    CHECK(test, club_calls_bench_answer(&club_calls_audit_flow_bench, go_seq, 200u,
                                        club_calls_audit_flow_withdrawn_body));
    CHECK(test, club_calls_audit_copy_output(&club_calls_audit_flow_bench, WORK_OUTCALL_RESULT, &res, sizeof res));
    CHECK_EQ_U64(test, res.outcome, OUTCALL_OUTCOME_REFUSED);
    CHECK(test, club_calls_audit_finish_done(&club_calls_audit_flow_bench, CLUB_OP_RENEW, call, &res));
}

static void t_club_calls_audit_withdrawn_renew_says_why_and_reports(ctest_t *test) {
    work_club_claim_done claim_done;
    work_club_report_queued report;
    work_run_ended ended = {.run_id = 3u, .result = WORK_RESULT_STOPPED, .stop_reason = WORK_STOP_NONE};
    club_calls_audit_flow_renew_withdrawn(test);
    CHECK(test, club_calls_audit_copy_output(&club_calls_audit_flow_bench, WORK_CLUB_CLAIM_DONE,
                                             &claim_done, sizeof claim_done));
    CHECK_EQ_U64(test, claim_done.outcome, 7u);
    CHECK_EQ_U64(test, claim_done.detail, WORK_CLUB_WHY_WITHDRAWN);
    memcpy(ended.job_id, club_calls_bench_state(&club_calls_audit_flow_bench)->active_job.job_id, 16u);
    CHECK(test, club_calls_bench_step(&club_calls_audit_flow_bench, WORK_RUN_ENDED, &ended, sizeof ended));
    CHECK(test, club_calls_audit_copy_output(&club_calls_audit_flow_bench, WORK_CLUB_REPORT_QUEUED,
                                             &report, sizeof report));
    CHECK_EQ_U64(test, report.result, WORK_CLUB_RES_STOPPED);
    CHECK_EQ_U64(test, report.stop_reason, WORK_CLUB_STOP_PRECOND);
    CHECK_EQ_U64(test, report.submitted, 0u);
    CHECK_EQ_U64(test, report.lease_seq, 15u);
}

static void t_club_calls_audit_failed_report_carries_no_stop_reason(ctest_t *test) {
    work_content_failed failed = {.lease_seq = 15u};
    work_club_report_queued report;
    outcall_want want;
    uint64_t go_seq = 0u;
    CHECK(test, club_calls_audit_setup_claimed(&club_calls_audit_flow_bench, 0u));
    memcpy(failed.job_id, club_calls_bench_state(&club_calls_audit_flow_bench)->active_job.job_id, 16u);
    failed.fail_code = WORK_FAIL_BLOB_MISSING;
    CHECK(test, club_calls_bench_step(&club_calls_audit_flow_bench, WORK_CONTENT_FAILED, &failed, sizeof failed));
    CHECK(test, club_calls_audit_copy_output(&club_calls_audit_flow_bench, WORK_CLUB_REPORT_QUEUED,
                                             &report, sizeof report));
    CHECK_EQ_U64(test, report.result, WORK_CLUB_RES_FAILED);
    CHECK(test, club_calls_bench_tick(&club_calls_audit_flow_bench, 0u));
    CHECK(test, club_calls_audit_flow_tick_want(test, 0u, &want));
    CHECK(test, club_calls_audit_start_go(&club_calls_audit_flow_bench, CLUB_OP_REPORT, want.call, &go_seq));
    CHECK(test, club_calls_bench_outputs_have(&club_calls_audit_flow_bench, "\"result\":\"failed\""));
    CHECK(test, club_calls_bench_outputs_have(&club_calls_audit_flow_bench, "\"stop_reason\":0,"));
}

CTEST_SUITE("club_calls_audit_flow",
            {"club_calls_audit_failed_report_carries_no_stop_reason",
             t_club_calls_audit_failed_report_carries_no_stop_reason},
            {"club_calls_audit_withdrawn_renew_says_why_and_reports",
             t_club_calls_audit_withdrawn_renew_says_why_and_reports},
            {"club_calls_audit_answered_reply_for_answered_call_ignored",
             t_club_calls_audit_answered_reply_for_answered_call_ignored},
            {"club_calls_audit_answered_reply_for_unknown_call_ignored",
             t_club_calls_audit_answered_reply_for_unknown_call_ignored},
            {"club_calls_audit_done_not_active_or_wrong_service_ignored",
             t_club_calls_audit_done_for_call_not_active_or_wrong_service_is_ignored},
            {"club_calls_audit_go_refuses_bad_service_and_operation",
             t_club_calls_audit_go_refuses_bad_service_and_reports_bad_operation},
            {"club_calls_audit_claim_done_no_job_outcome",
             t_club_calls_audit_claim_done_no_job_outcome},
            {"club_calls_audit_claim_done_bad_job_with_ids_queues_report",
             t_club_calls_audit_claim_done_bad_job_with_ids_queues_report},
            {"club_calls_audit_claim_done_outcome_table",
             t_club_calls_audit_claim_done_outcome_table},
            {"club_calls_audit_report_done_outcome_table",
             t_club_calls_audit_report_done_outcome_table},
            {"club_calls_audit_renew_done_outcome_table",
             t_club_calls_audit_renew_done_outcome_table})
