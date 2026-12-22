#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/club_calls/tests/club_calls_bench.h"

static club_calls_bench flow_bench;

static const char flow_job_body[] =
    "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":"
    "\"{\\\"status\\\":\\\"job\\\",\\\"job_id\\\":\\\"0102030405060708090a0b0c0d0e0f10\\\","
    "\\\"pub_id\\\":\\\"1112131415161718191a1b1c1d1e1f20\\\","
    "\\\"playbook_hash\\\":\\\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\\\","
    "\\\"content_hash\\\":\\\"bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb\\\","
    "\\\"lease_seq\\\":15,\\\"lease_end_utc\\\":1700001000,\\\"site_id\\\":1,\\\"flags\\\":0,"
    "\\\"text\\\":\\\"fake inline body text\\\",\\\"images\\\":[]}\"}]}}";

static const char flow_ok_body[] =
    "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"{\\\"status\\\":\\\"ok\\\"}\"}]}}";

static const char flow_lost_body[] =
    "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"{\\\"status\\\":\\\"lease_lost\\\"}\"}]}}";

static bool club_calls_flow_start_go(club_calls_bench *bench, uint16_t operation, uint32_t call, uint64_t *go_seq) {
    outcall_go go_ev = {.starts = 1u, .call = call, .service = 1u, .operation = operation, .budget_ms = 5000u,
                        .attempt = 1u};
    outcall_request_headers req;
    const unsigned char *ptr = NULL;
    ev_head head;
    if (!club_calls_bench_step(bench, WORK_OUTCALL_GO, &go_ev, sizeof go_ev)) return false;
    if (!club_calls_bench_find_out(bench, WORK_OUTCALL_REQUEST_HEADERS, &head, &ptr) || ptr == NULL) return false;
    memcpy(&req, ptr, sizeof req);
    *go_seq = req.go_seq;
    return true;
}

static bool club_calls_flow_finish_done(club_calls_bench *bench, uint16_t operation, uint32_t call,
                                        const outcall_result *res) {
    outcall_done done = {.call = call, .service = 1u, .operation = operation, .retry_after_s = res->retry_after_s,
                         .http_status = res->http_status, .outcome = res->outcome, .attempts = 1u};
    memcpy(done.done_arg, res->done_arg, sizeof done.done_arg);
    return club_calls_bench_step(bench, WORK_OUTCALL_DONE, &done, sizeof done);
}

static bool club_calls_flow_complete_op(club_calls_bench *bench, uint16_t operation, uint32_t call,
                                        const char *body) {
    uint64_t go_seq = 0u;
    outcall_result res;
    const unsigned char *ptr = NULL;
    if (!club_calls_flow_start_go(bench, operation, call, &go_seq)) return false;
    if (body == NULL) {
        if (!club_calls_bench_answer_outcome(bench, go_seq, OUTCALL_OUTCOME_TIMEOUT, 0u)) return false;
    } else if (!club_calls_bench_answer(bench, go_seq, 200u, body)) {
        return false;
    }
    if (!club_calls_bench_find_out(bench, WORK_OUTCALL_RESULT, NULL, &ptr) || ptr == NULL) return false;
    memcpy(&res, ptr, sizeof res);
    return club_calls_flow_finish_done(bench, operation, call, &res);
}

static bool club_calls_flow_claim_job(club_calls_bench *bench, const char *body) {
    ev_head head;
    const unsigned char *ptr = NULL;
    uint64_t go_seq = 0u;
    outcall_result res;
    if (!club_calls_bench_tick(bench, 0u) || club_calls_bench_count_out(bench, WORK_OUTCALL_WANT) != 1u) return false;
    if (!club_calls_flow_start_go(bench, 1u, 1u, &go_seq)) return false;
    if (!club_calls_bench_answer_blob(bench, go_seq, 200u, body)) return false;
    if (!club_calls_bench_find_out(bench, WORK_OUTCALL_RESULT, &head, &ptr) || ptr == NULL) return false;
    memcpy(&res, ptr, sizeof res);
    return club_calls_flow_finish_done(bench, 1u, 1u, &res);
}

static bool club_calls_flow_setup_claimed(uint32_t renew_s) {
    return club_calls_bench_open(&flow_bench) &&
           club_calls_bench_config(&flow_bench, renew_s, 5u, 300u) &&
           club_calls_bench_unlock(&flow_bench) &&
           club_calls_flow_claim_job(&flow_bench, flow_job_body);
}

static bool club_calls_flow_next_want(uint32_t skip_s, outcall_want *want) {
    const unsigned char *ptr = NULL;
    if (!club_calls_bench_tick(&flow_bench, skip_s)) return false;
    if (!club_calls_bench_find_out(&flow_bench, WORK_OUTCALL_WANT, NULL, &ptr) || ptr == NULL) return false;
    memcpy(want, ptr, sizeof *want);
    return true;
}

static bool club_calls_flow_site_refuse(void) {
    work_site_start_refused refused = {.reason = WORK_START_RESTING};
    refused.site_key[0] = 1u;
    return club_calls_bench_step(&flow_bench, WORK_SITE_START_REFUSED, &refused, sizeof refused);
}

static bool club_calls_flow_open_locked(void) {
    return club_calls_bench_open(&flow_bench) && club_calls_console_locked(club_calls_bench_state(&flow_bench));
}

static bool club_calls_flow_config_and_tick(void) {
    return club_calls_bench_config(&flow_bench, 60u, 5u, 300u) && club_calls_bench_tick(&flow_bench, 0u);
}

static bool club_calls_flow_refuse_and_restart(void) {
    return club_calls_flow_setup_claimed(0u) && club_calls_flow_site_refuse() &&
           club_calls_bench_restart(&flow_bench, 2u);
}

static bool club_calls_flow_tick_and_want(outcall_want *want) {
    return club_calls_bench_tick(&flow_bench, 0u) && club_calls_flow_next_want(0u, want);
}

static void t_club_calls_flow_gates_on_lock_config_and_hours(ctest_t *test) {
    work_site_hours_set hours = {.start_min_utc = 60u, .end_min_utc = 120u, .enabled = 1u};
    CHECK(test, club_calls_flow_open_locked());
    CHECK(test, club_calls_bench_tick(&flow_bench, 0u));
    CHECK_EQ_U64(test, club_calls_bench_count_out(&flow_bench, WORK_OUTCALL_WANT), 0);
    CHECK(test, club_calls_flow_config_and_tick());
    CHECK_EQ_U64(test, club_calls_bench_count_out(&flow_bench, WORK_OUTCALL_WANT), 0);
    CHECK(test, club_calls_bench_unlock(&flow_bench));
    CHECK(test, club_calls_bench_step(&flow_bench, WORK_SITE_HOURS_SET, &hours, sizeof hours));
    CHECK(test, club_calls_bench_tick(&flow_bench, 0u));
    CHECK_EQ_U64(test, club_calls_bench_count_out(&flow_bench, WORK_OUTCALL_WANT), 0);
    hours.enabled = 0u;
    CHECK(test, club_calls_bench_step(&flow_bench, WORK_SITE_HOURS_SET, &hours, sizeof hours));
    CHECK(test, club_calls_bench_tick(&flow_bench, 0u));
    CHECK_EQ_U64(test, club_calls_bench_count_out(&flow_bench, WORK_OUTCALL_WANT), 1);
}

static void t_club_calls_flow_submit_without_readback_reports_unknown(ctest_t *test) {
    work_run_started started = {.run_id = 1u, .step_count = 1u, .site_id = 1u};
    work_gate_opened gate = {.run_id = 1u};
    work_run_ended ended = {.run_id = 1u, .result = WORK_RESULT_DONE, .stop_reason = WORK_STOP_NONE};
    const unsigned char *ptr = NULL;
    work_club_report_queued rep;
    CHECK(test, club_calls_flow_setup_claimed(60u));
    CHECK(test, !club_calls_bench_journal_has(&flow_bench, "fake inline body text"));
    CHECK_EQ_U64(test, club_calls_bench_count_out(&flow_bench, WORK_RUN_WANTED), 1);
    memcpy(started.job_id, club_calls_bench_state(&flow_bench)->active_job.job_id, 16u);
    memcpy(ended.job_id, club_calls_bench_state(&flow_bench)->active_job.job_id, 16u);
    CHECK(test, club_calls_bench_step(&flow_bench, WORK_RUN_STARTED, &started, sizeof started));
    CHECK(test, club_calls_bench_step(&flow_bench, WORK_GATE_OPENED, &gate, sizeof gate));
    CHECK(test, club_calls_bench_step(&flow_bench, WORK_RUN_ENDED, &ended, sizeof ended));
    CHECK(test, club_calls_bench_find_out(&flow_bench, WORK_CLUB_REPORT_QUEUED, NULL, &ptr) && ptr != NULL);
    if (ptr == NULL) return;
    memcpy(&rep, ptr, sizeof rep);
    CHECK_EQ_U64(test, rep.result, 3);
    CHECK_EQ_U64(test, rep.submitted, 1);
    CHECK_EQ_U64(test, rep.lease_seq, 15);
}

static bool club_calls_flow_report_pending_after_timeout(const outcall_want *want) {
    if (!club_calls_flow_complete_op(&flow_bench, 2u, want->call, NULL)) return false;
    return club_calls_has_pending_report(club_calls_bench_state(&flow_bench));
}

static bool club_calls_flow_ack_clears_report(const outcall_want *want) {
    if (!club_calls_flow_complete_op(&flow_bench, 2u, want->call, flow_ok_body)) return false;
    return !club_calls_has_pending_report(club_calls_bench_state(&flow_bench));
}

static void t_club_calls_flow_restart_resumes_report_and_backoff(ctest_t *test) {
    outcall_want want = {0};
    CHECK(test, club_calls_flow_refuse_and_restart());
    CHECK(test, club_calls_console_locked(club_calls_bench_state(&flow_bench)));
    CHECK(test, club_calls_has_pending_report(club_calls_bench_state(&flow_bench)));
    CHECK(test, club_calls_flow_tick_and_want(&want));
    CHECK_EQ_U64(test, want.operation, 2);
    CHECK(test, club_calls_flow_report_pending_after_timeout(&want));
    CHECK(test, club_calls_bench_tick(&flow_bench, 0u));
    CHECK_EQ_U64(test, club_calls_bench_count_out(&flow_bench, WORK_OUTCALL_WANT), 0);
    CHECK(test, club_calls_flow_next_want(9u, &want));
    CHECK(test, club_calls_flow_ack_clears_report(&want));
    CHECK_EQ_U64(test, club_calls_get_counters(club_calls_bench_state(&flow_bench))->reports_acked, 1);
}

static void t_club_calls_flow_refusal_drops_report_and_lost_lease_stops_run(ctest_t *test) {
    work_run_started started = {.run_id = 3u, .step_count = 1u, .site_id = 1u};
    outcall_want want = {0};
    CHECK(test, club_calls_flow_setup_claimed(5u));
    memcpy(started.job_id, club_calls_bench_state(&flow_bench)->active_job.job_id, 16u);
    CHECK(test, club_calls_bench_step(&flow_bench, WORK_RUN_STARTED, &started, sizeof started));
    CHECK(test, club_calls_bench_tick(&flow_bench, 0u) && club_calls_flow_next_want(4u, &want));
    CHECK_EQ_U64(test, want.operation, 3);
    CHECK(test, club_calls_flow_complete_op(&flow_bench, 3u, want.call, flow_lost_body));
    CHECK_EQ_U64(test, club_calls_bench_count_out(&flow_bench, WORK_RUN_STOP_WANTED), 1);
    CHECK_EQ_U64(test, club_calls_get_counters(club_calls_bench_state(&flow_bench))->leases_lost, 1);
}

static void t_club_calls_flow_report_refusal_drops_with_counter(ctest_t *test) {
    outcall_want want = {0};
    CHECK(test, club_calls_flow_setup_claimed(0u) && club_calls_flow_site_refuse());
    CHECK(test, club_calls_bench_tick(&flow_bench, 0u) && club_calls_flow_next_want(0u, &want));
    CHECK(test, club_calls_flow_complete_op(&flow_bench, 2u, want.call, flow_lost_body));
    CHECK(test, !club_calls_has_pending_report(club_calls_bench_state(&flow_bench)));
    CHECK_EQ_U64(test, club_calls_get_counters(club_calls_bench_state(&flow_bench))->reports_dropped, 1);
    CHECK_EQ_U64(test, club_calls_get_counters(club_calls_bench_state(&flow_bench))->leases_lost, 1);
}

static void t_club_calls_flow_unlock_and_monitor_up_emit_wake_and_gate_claim(ctest_t *test) {
    CHECK(test, club_calls_flow_open_locked());
    CHECK(test, club_calls_bench_config(&flow_bench, 60u, 5u, 300u));
    CHECK(test, club_calls_bench_unlock(&flow_bench));
    CHECK_EQ_U64(test, club_calls_bench_count_out(&flow_bench, WORK_CLOCK_WAKE), 1);
    CHECK(test, club_calls_bench_monitor_down(&flow_bench));
    CHECK(test, club_calls_bench_tick(&flow_bench, 0u));
    CHECK_EQ_U64(test, club_calls_bench_count_out(&flow_bench, WORK_OUTCALL_WANT), 0);
    CHECK(test, club_calls_bench_monitor_up(&flow_bench));
    CHECK_EQ_U64(test, club_calls_bench_count_out(&flow_bench, WORK_CLOCK_WAKE), 1);
    CHECK(test, club_calls_bench_tick(&flow_bench, 0u));
    CHECK_EQ_U64(test, club_calls_bench_count_out(&flow_bench, WORK_OUTCALL_WANT), 1);
}

static void t_club_calls_flow_control_missing_maps_to_control_reason(ctest_t *test) {
    work_run_ended ended = {.run_id = 1u, .result = WORK_RESULT_STOPPED,
                            .stop_reason = WORK_STOP_CONTROL_MISSING, .next_action = WORK_NEXT_PERSON};
    const unsigned char *ptr = NULL;
    work_club_report_queued rep;
    CHECK(test, club_calls_flow_setup_claimed(0u));
    memcpy(ended.job_id, club_calls_bench_state(&flow_bench)->active_job.job_id, 16u);
    memcpy(ended.pub_id, club_calls_bench_state(&flow_bench)->active_job.pub_id, 16u);
    CHECK(test, club_calls_bench_step(&flow_bench, WORK_RUN_ENDED, &ended, sizeof ended));
    CHECK(test, club_calls_bench_find_out(&flow_bench, WORK_CLUB_REPORT_QUEUED, NULL, &ptr) && ptr != NULL);
    if (ptr == NULL) return;
    memcpy(&rep, ptr, sizeof rep);
    CHECK_EQ_U64(test, rep.result, WORK_CLUB_RES_STOPPED);
    CHECK_EQ_U64(test, rep.stop_reason, WORK_CLUB_STOP_CONTROL);
    CHECK_EQ_U64(test, rep.stop_reason, 6);
}

static void t_every_wait_starts_after_the_idle_time(ctest_t *test) {
    outcall_want want = {0};
    evtest_idle_clock clock = {.tick_kind = WORK_CLOCK_TICK, .wake_kind = WORK_CLOCK_WAKE};
    CHECK(test, club_calls_flow_refuse_and_restart());
    CHECK(test, club_calls_flow_tick_and_want(&want));
    CHECK(test, club_calls_flow_report_pending_after_timeout(&want));
    clock.time_us = flow_bench.time_us;
    CHECK_EQ_U64(test, evtest_kit_idle(&flow_bench.kit, &clock), EVTEST_IDLE_OK);
}

CTEST_SUITE("club_calls_flow",
            {"club_calls_flow_gates_on_lock_config_and_hours", t_club_calls_flow_gates_on_lock_config_and_hours},
            {"club_calls_flow_submit_without_readback_reports_unknown",
             t_club_calls_flow_submit_without_readback_reports_unknown},
            {"club_calls_flow_restart_resumes_report_and_backoff",
             t_club_calls_flow_restart_resumes_report_and_backoff},
            {"club_calls_flow_refusal_drops_report_and_lost_lease_stops_run",
             t_club_calls_flow_refusal_drops_report_and_lost_lease_stops_run},
            {"club_calls_flow_report_refusal_drops_with_counter",
             t_club_calls_flow_report_refusal_drops_with_counter},
            {"club_calls_flow_unlock_and_monitor_up_emit_wake_and_gate_claim",
             t_club_calls_flow_unlock_and_monitor_up_emit_wake_and_gate_claim},
            {"club_calls_flow_control_missing_maps_to_control_reason",
             t_club_calls_flow_control_missing_maps_to_control_reason},
            {"every_wait_starts_after_the_idle_time", t_every_wait_starts_after_the_idle_time})
