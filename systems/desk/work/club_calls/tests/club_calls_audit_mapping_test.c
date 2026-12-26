#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/club_calls/tests/club_calls_audit_kit.h"

static club_calls_bench club_calls_audit_stored_bench;

static void club_calls_audit_send_site_refused(ctest_t *test, uint8_t reason) {
    work_site_start_refused refused = {.reason = reason};
    work_club_report_queued report;
    refused.site_key[0] = 1u;
    CHECK(test, club_calls_audit_setup_claimed(&club_calls_audit_stored_bench, 0u));
    CHECK(test, club_calls_bench_step(&club_calls_audit_stored_bench, WORK_SITE_START_REFUSED,
                                      &refused, sizeof refused));
    CHECK(test, club_calls_audit_copy_output(&club_calls_audit_stored_bench, WORK_CLUB_REPORT_QUEUED,
                                             &report, sizeof report));
    CHECK_EQ_U64(test, report.result, WORK_CLUB_RES_STOPPED);
    CHECK_EQ_U64(test, report.stop_reason, WORK_CLUB_STOP_PRECOND);
    CHECK_EQ_U64(test, report.reason_detail, reason <= WORK_CLUB_REASON_OTHER_ACTIVE ? reason : WORK_CLUB_REASON_NONE);
}

static void t_club_calls_audit_run_ended_maps_all_desk_stop_reasons_pinned(ctest_t *test) {
    static const uint8_t expected[] = {3u, 4u, 7u, 8u, 11u, 2u, 10u, 9u, 11u, 11u, 10u, 6u, 7u, 7u, 7u};
    for (uint8_t stop_reason = WORK_STOP_NONE; stop_reason <= WORK_STOP_MAX; stop_reason++) {
        work_run_ended ended = {.run_id = 1u, .result = WORK_RESULT_STOPPED, .stop_reason = stop_reason};
        work_club_report_queued report;
        const club_calls_state *state;
        CHECK(test, club_calls_audit_setup_claimed(&club_calls_audit_stored_bench, 0u));
        state = club_calls_bench_state(&club_calls_audit_stored_bench);
        memcpy(ended.job_id, state->active_job.job_id, WORK_CLUB_ID_BYTES);
        memcpy(ended.pub_id, state->active_job.pub_id, WORK_CLUB_ID_BYTES);
        CHECK(test, club_calls_bench_step(&club_calls_audit_stored_bench, WORK_RUN_ENDED, &ended, sizeof ended));
        CHECK(test, club_calls_audit_copy_output(&club_calls_audit_stored_bench, WORK_CLUB_REPORT_QUEUED,
                                                 &report, sizeof report));
        CHECK_EQ_U64(test, report.result, WORK_CLUB_RES_STOPPED);
        CHECK_EQ_U64(test, report.stop_reason, expected[stop_reason]);
    }
}

static void t_club_calls_audit_run_ended_stop_12_refused_at_boundary_and_stored_precond(ctest_t *test) {
    work_run_ended ended = {.run_id = 1u, .result = WORK_RESULT_STOPPED, .stop_reason = WORK_STOP_MAX + 1u};
    work_club_report_queued report;
    const club_calls_state *state;
    CHECK(test, club_calls_audit_setup_claimed(&club_calls_audit_stored_bench, 0u));
    state = club_calls_bench_state(&club_calls_audit_stored_bench);
    memcpy(ended.job_id, state->active_job.job_id, WORK_CLUB_ID_BYTES);
    memcpy(ended.pub_id, state->active_job.pub_id, WORK_CLUB_ID_BYTES);
    club_calls_audit_save_state(&club_calls_audit_stored_bench);
    CHECK_EQ_I64(test, club_calls_audit_step_checked(&club_calls_audit_stored_bench, WORK_RUN_ENDED,
                                                     &ended, sizeof ended), EVTEST_INVALID);
    CHECK(test, club_calls_audit_state_unchanged(&club_calls_audit_stored_bench));
    CHECK_EQ_U64(test, club_calls_bench_count_out(&club_calls_audit_stored_bench, WORK_CLUB_REPORT_QUEUED), 0u);
    CHECK_EQ_I64(test, club_calls_audit_step_stored(&club_calls_audit_stored_bench, WORK_RUN_ENDED,
                                                    &ended, sizeof ended), EVTEST_OK);
    CHECK(test, club_calls_audit_copy_output(&club_calls_audit_stored_bench, WORK_CLUB_REPORT_QUEUED,
                                             &report, sizeof report));
    CHECK_EQ_U64(test, report.stop_reason, WORK_CLUB_STOP_PRECOND);
}

static void t_club_calls_audit_site_refused_reason_maps_1_to_5_and_drops_6(ctest_t *test) {
    for (uint8_t reason = WORK_START_WAITS_PERSON; reason <= WORK_START_REFUSE_MAX; reason++) {
        club_calls_audit_send_site_refused(test, reason);
    }
}

static void t_club_calls_audit_rejected_reason_maps_table(ctest_t *test) {
    for (uint16_t reason = WORK_REJECT_BUSY; reason <= WORK_REJECT_MAX; reason++) {
        work_rejected rejected = {.run_id = 0u, .reason = reason};
        work_club_report_queued report;
        uint8_t expected = reason >= WORK_REJECT_NO_PLAYBOOK && reason <= WORK_REJECT_BAD_PLAYBOOK
                               ? WORK_CLUB_STOP_PLAYBOOK
                               : (reason == WORK_REJECT_CONSOLE_LOCKED ? WORK_CLUB_STOP_LOCKED
                                                                       : WORK_CLUB_STOP_PRECOND);
        CHECK(test, club_calls_audit_setup_claimed(&club_calls_audit_stored_bench, 0u));
        CHECK(test, club_calls_bench_step(&club_calls_audit_stored_bench, WORK_REJECTED, &rejected, sizeof rejected));
        CHECK(test, club_calls_audit_copy_output(&club_calls_audit_stored_bench, WORK_CLUB_REPORT_QUEUED,
                                                 &report, sizeof report));
        CHECK_EQ_U64(test, report.result, WORK_CLUB_RES_STOPPED);
        CHECK_EQ_U64(test, report.stop_reason, expected);
    }
}

static bool club_calls_audit_mapping_has(const unsigned char *hay, uint32_t hay_len,
                                         const char *needle) {
    size_t needle_len = strlen(needle);
    if (needle_len == 0u || hay_len < needle_len) return false;
    for (uint32_t offset = 0u; offset + needle_len <= hay_len; offset++) {
        if (memcmp(hay + offset, needle, needle_len) == 0) return true;
    }
    return false;
}

static void t_club_calls_audit_mapping_stop_10_and_11_reason_text(ctest_t *test) {
    static const uint8_t stops[] = {WORK_STOP_VERIFIER_REFUSED, WORK_STOP_CONTROL_MISSING};
    static const char *const reasons[] = {"model_bad_reply", "control"};
    static _Alignas(8) unsigned char scratch[CLUB_REQ_ARENA_BYTES];
    static _Alignas(8) unsigned char tail[CLUB_REQ_TAIL_MAX];
    for (size_t index = 0u; index < 2u; index++) {
        work_run_ended ended = {.run_id = 1u, .result = WORK_RESULT_STOPPED, .stop_reason = stops[index]};
        outcall_go event = {.service = CLUB_SERVICE, .operation = CLUB_OP_REPORT, .call = 9u, .budget_ms = 5000u};
        ev_head head = {.seq = 1u};
        club_calls_req_in input;
        club_calls_req_out built = {.tail = tail, .tail_cap = sizeof tail};
        const club_calls_state *state;
        CHECK(test, club_calls_audit_setup_claimed(&club_calls_audit_stored_bench, 0u));
        state = club_calls_bench_state(&club_calls_audit_stored_bench);
        memcpy(ended.job_id, state->active_job.job_id, WORK_CLUB_ID_BYTES);
        memcpy(ended.pub_id, state->active_job.pub_id, WORK_CLUB_ID_BYTES);
        CHECK(test, club_calls_bench_step(&club_calls_audit_stored_bench, WORK_RUN_ENDED, &ended, sizeof ended));
        input = (club_calls_req_in){.state = club_calls_bench_state(&club_calls_audit_stored_bench),
                                    .head = &head, .event = &event};
        CHECK_EQ_U64(test, club_calls_build_request(&input, scratch, sizeof scratch, &built), 0u);
        CHECK(test, club_calls_audit_mapping_has(built.tail, built.tail_bytes, reasons[index]));
    }
}

CTEST_SUITE("club_calls_audit_mapping",
            {"club_calls_audit_run_ended_maps_all_desk_stop_reasons_pinned",
             t_club_calls_audit_run_ended_maps_all_desk_stop_reasons_pinned},
            {"club_calls_audit_stop_12_refused_and_stored_precond",
             t_club_calls_audit_run_ended_stop_12_refused_at_boundary_and_stored_precond},
            {"club_calls_audit_site_refused_reason_maps_1_to_5_and_drops_6",
             t_club_calls_audit_site_refused_reason_maps_1_to_5_and_drops_6},
            {"club_calls_audit_rejected_reason_maps_table",
             t_club_calls_audit_rejected_reason_maps_table},
            {"club_calls_audit_mapping_stop_10_11_reason_text",
             t_club_calls_audit_mapping_stop_10_and_11_reason_text})
