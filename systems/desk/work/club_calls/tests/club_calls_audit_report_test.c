#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/club_calls/tests/club_calls_audit_kit.h"

typedef struct club_calls_audit_report_case {
    uint64_t lease_seq;
    uint16_t evidence_bytes;
    uint16_t url_bytes;
    uint8_t result;
    uint8_t stop_reason;
    uint8_t submitted;
    uint8_t bad_job;
    uint8_t reason_detail;
    uint8_t evidence_count;
} club_calls_audit_report_case;

typedef struct club_calls_audit_fail_case {
    uint64_t lease_seq;
    uint8_t fail_code;
    uint8_t blob_slot;
} club_calls_audit_fail_case;

static club_calls_bench club_calls_audit_report_bench;

static work_club_report_queued club_calls_audit_report_base(void) {
    work_club_report_queued event = {.lease_seq = 55u, .run_id = 9u, .result = WORK_CLUB_RES_LIVE,
                                     .stop_reason = WORK_CLUB_STOP_NONE, .submitted = 1u, .bad_job = 0u,
                                     .reason_detail = 0u, .evidence_count = 0u, .evidence_bytes = 0u, .url_bytes = 0u};
    club_calls_bench_fill(event.job_id, WORK_CLUB_ID_BYTES, 1u);
    club_calls_bench_fill(event.pub_id, WORK_CLUB_ID_BYTES, 2u);
    return event;
}

static evtest_rc club_calls_audit_send_report(club_calls_bench *bench, const work_club_report_queued *event,
                                              bool stored) {
    unsigned char *buffer = bench->work_buf;
    uint32_t tail_bytes = (uint32_t)event->evidence_bytes + event->url_bytes;
    if (sizeof *event + tail_bytes > sizeof bench->work_buf) return EVTEST_ARG;
    memcpy(buffer, event, sizeof *event);
    club_calls_bench_fill(buffer + sizeof *event, tail_bytes, 0x40u);
    if (stored) return club_calls_audit_step_stored(bench, WORK_CLUB_REPORT_QUEUED, buffer,
                                                    (uint32_t)sizeof *event + tail_bytes);
    return club_calls_audit_step_checked(bench, WORK_CLUB_REPORT_QUEUED, buffer,
                                         (uint32_t)sizeof *event + tail_bytes);
}

static void club_calls_audit_report_expect_refused(ctest_t *test, const work_club_report_queued *event) {
    CHECK(test, club_calls_bench_open(&club_calls_audit_report_bench));
    club_calls_audit_save_state(&club_calls_audit_report_bench);
    CHECK_EQ_I64(test, club_calls_audit_send_report(&club_calls_audit_report_bench, event, true), EVTEST_OK);
    CHECK(test, club_calls_audit_state_unchanged(&club_calls_audit_report_bench));
    CHECK_EQ_U64(test, evtest_output_count(&club_calls_audit_report_bench.kit.bench), 0u);
    CHECK_EQ_U64(test, club_calls_bench_state(&club_calls_audit_report_bench)->has_report, 0u);
}

static void t_club_calls_audit_report_evidence_8_accepts_9_refuses(ctest_t *test) {
    work_club_report_queued event = club_calls_audit_report_base();
    event.evidence_count = 8u;
    event.evidence_bytes = 256u;
    CHECK(test, club_calls_bench_open(&club_calls_audit_report_bench));
    CHECK_EQ_I64(test, club_calls_audit_send_report(&club_calls_audit_report_bench, &event, false), EVTEST_OK);
    CHECK_EQ_U64(test, club_calls_bench_state(&club_calls_audit_report_bench)->has_report, 1u);
    CHECK_EQ_U64(test, club_calls_bench_state(&club_calls_audit_report_bench)->report.head.evidence_count, 8u);
    CHECK_EQ_U64(test, club_calls_bench_state(&club_calls_audit_report_bench)->report.head.evidence_bytes, 256u);
    CHECK_EQ_U64(test, club_calls_bench_state(&club_calls_audit_report_bench)->report.evidence[0][0], 0x40u);
    CHECK_EQ_U64(test, evtest_output_count(&club_calls_audit_report_bench.kit.bench), 0u);
    event.evidence_count = 9u;
    event.evidence_bytes = 288u;
    club_calls_audit_report_expect_refused(test, &event);
    CHECK(test, club_calls_bench_open(&club_calls_audit_report_bench));
    club_calls_audit_save_state(&club_calls_audit_report_bench);
    CHECK_EQ_I64(test, club_calls_audit_send_report(&club_calls_audit_report_bench, &event, false), EVTEST_INVALID);
    CHECK(test, club_calls_audit_state_unchanged(&club_calls_audit_report_bench));
}

static void t_club_calls_audit_report_url_512_accepts_513_refuses(ctest_t *test) {
    work_club_report_queued event = club_calls_audit_report_base();
    event.url_bytes = 512u;
    CHECK(test, club_calls_bench_open(&club_calls_audit_report_bench));
    CHECK_EQ_I64(test, club_calls_audit_send_report(&club_calls_audit_report_bench, &event, false), EVTEST_OK);
    CHECK_EQ_U64(test, club_calls_bench_state(&club_calls_audit_report_bench)->has_report, 1u);
    CHECK_EQ_U64(test, club_calls_bench_state(&club_calls_audit_report_bench)->report.head.url_bytes, 512u);
    CHECK_EQ_U64(test, club_calls_bench_state(&club_calls_audit_report_bench)->report.url[511], (char)0x3Fu);
    event.url_bytes = 513u;
    club_calls_audit_report_expect_refused(test, &event);
    CHECK(test, club_calls_bench_open(&club_calls_audit_report_bench));
    club_calls_audit_save_state(&club_calls_audit_report_bench);
    CHECK_EQ_I64(test, club_calls_audit_send_report(&club_calls_audit_report_bench, &event, false), EVTEST_INVALID);
    CHECK(test, club_calls_audit_state_unchanged(&club_calls_audit_report_bench));
}

static void t_club_calls_audit_report_refuses_bad_ranges_and_mismatch(ctest_t *test) {
    static const club_calls_audit_report_case cases[] = {
        {0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u},
        {9223372036854775808ULL, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u},
        {55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
        {55u, 0u, 0u, 5u, 0u, 0u, 0u, 0u, 0u},
        {55u, 0u, 0u, 1u, 12u, 0u, 0u, 0u, 0u},
        {55u, 0u, 0u, 1u, 0u, 2u, 0u, 0u, 0u},
        {55u, 0u, 0u, 1u, 0u, 0u, 2u, 0u, 0u},
        {55u, 0u, 0u, 1u, 0u, 0u, 0u, 7u, 0u},
        {55u, 31u, 0u, 1u, 0u, 0u, 0u, 0u, 1u},
        {55u, 33u, 0u, 1u, 0u, 0u, 0u, 0u, 1u}
    };
    for (size_t index = 0u; index < sizeof cases / sizeof cases[0]; index++) {
        work_club_report_queued event = club_calls_audit_report_base();
        event.lease_seq = cases[index].lease_seq;
        event.evidence_bytes = cases[index].evidence_bytes;
        event.url_bytes = cases[index].url_bytes;
        event.result = cases[index].result;
        event.stop_reason = cases[index].stop_reason;
        event.submitted = cases[index].submitted;
        event.bad_job = cases[index].bad_job;
        event.reason_detail = cases[index].reason_detail;
        event.evidence_count = cases[index].evidence_count;
        club_calls_audit_report_expect_refused(test, &event);
    }
}

static evtest_rc club_calls_audit_send_fail_detail(club_calls_bench *bench, const work_club_fail_detail *event,
                                                   bool stored) {
    if (stored) return club_calls_audit_step_stored(bench, WORK_CLUB_FAIL_DETAIL, event, sizeof *event);
    return club_calls_audit_step_checked(bench, WORK_CLUB_FAIL_DETAIL, event, sizeof *event);
}

static void t_club_calls_audit_fail_detail_bounds_and_refusals(ctest_t *test) {
    static const club_calls_audit_fail_case cases[] = {
        {0u, 1u, 0u}, {9223372036854775808ULL, 1u, 0u}, {1u, 0u, 0u}, {1u, 10u, 0u}, {1u, 1u, 5u}
    };
    work_club_fail_detail event = {.lease_seq = 1u, .untypeable_count = 3u, .fail_code = 9u, .blob_slot = 4u};
    club_calls_bench_fill(event.job_id, WORK_CONTENT_ID_BYTES, 4u);
    CHECK(test, club_calls_bench_open(&club_calls_audit_report_bench));
    CHECK_EQ_I64(test, club_calls_audit_send_fail_detail(&club_calls_audit_report_bench, &event, false), EVTEST_OK);
    CHECK_EQ_U64(test, club_calls_bench_state(&club_calls_audit_report_bench)->has_fail_detail, 1u);
    CHECK_EQ_U64(test, club_calls_bench_state(&club_calls_audit_report_bench)->fail_detail.fail_code, 9u);
    CHECK_EQ_U64(test, club_calls_bench_state(&club_calls_audit_report_bench)->fail_detail.blob_slot, 4u);
    for (size_t index = 0u; index < sizeof cases / sizeof cases[0]; index++) {
        event.lease_seq = cases[index].lease_seq;
        event.fail_code = cases[index].fail_code;
        event.blob_slot = cases[index].blob_slot;
        CHECK(test, club_calls_bench_open(&club_calls_audit_report_bench));
        club_calls_audit_save_state(&club_calls_audit_report_bench);
        CHECK_EQ_I64(test, club_calls_audit_send_fail_detail(&club_calls_audit_report_bench, &event, true), EVTEST_OK);
        CHECK(test, club_calls_audit_state_unchanged(&club_calls_audit_report_bench));
        CHECK_EQ_U64(test, evtest_output_count(&club_calls_audit_report_bench.kit.bench), 0u);
    }
}

static void t_club_calls_audit_report_done_counts_refusal_outcomes(ctest_t *test) {
    static const uint8_t outcomes[] = {WORK_CLUB_REP_LEASE_LOST, WORK_CLUB_REP_JOB_UNKNOWN, WORK_CLUB_REP_NOT_ALLOWED};
    for (size_t index = 0u; index < sizeof outcomes / sizeof outcomes[0]; index++) {
        work_club_report_queued queued = club_calls_audit_report_base();
        work_club_report_done done = {.lease_seq = 55u, .outcome = outcomes[index], .result = WORK_CLUB_RES_LIVE};
        club_calls_bench_fill(done.job_id, WORK_CLUB_ID_BYTES, 1u);
        club_calls_bench_fill(done.pub_id, WORK_CLUB_ID_BYTES, 2u);
        CHECK(test, club_calls_bench_open(&club_calls_audit_report_bench));
        CHECK_EQ_I64(test, club_calls_audit_send_report(&club_calls_audit_report_bench, &queued, false), EVTEST_OK);
        CHECK_EQ_I64(test, club_calls_audit_step_checked(&club_calls_audit_report_bench, WORK_CLUB_REPORT_DONE,
                                                         &done, sizeof done), EVTEST_OK);
        const club_calls_counters *counters = club_calls_get_counters(
            club_calls_bench_state(&club_calls_audit_report_bench));
        CHECK_EQ_U64(test, counters->reports_dropped, 1u);
        CHECK_EQ_U64(test, counters->refused_count, 1u);
        CHECK_EQ_U64(test, counters->leases_lost, outcomes[index] == WORK_CLUB_REP_LEASE_LOST ? 1u : 0u);
        CHECK_EQ_U64(test, club_calls_bench_state(&club_calls_audit_report_bench)->has_report, 0u);
    }
}

CTEST_SUITE("club_calls_audit_report",
            {"club_calls_audit_report_evidence_8_accepts_9_refuses",
             t_club_calls_audit_report_evidence_8_accepts_9_refuses},
            {"club_calls_audit_report_url_512_accepts_513_refuses",
             t_club_calls_audit_report_url_512_accepts_513_refuses},
            {"club_calls_audit_report_refuses_bad_ranges_and_mismatch",
             t_club_calls_audit_report_refuses_bad_ranges_and_mismatch},
            {"club_calls_audit_fail_detail_bounds_and_refusals",
             t_club_calls_audit_fail_detail_bounds_and_refusals},
            {"club_calls_audit_report_done_counts_refusal_outcomes",
             t_club_calls_audit_report_done_counts_refusal_outcomes})
