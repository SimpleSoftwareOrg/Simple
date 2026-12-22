#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/club_calls/tests/club_calls_audit_kit.h"

typedef struct club_calls_audit_hours_case {
    uint16_t start_minute;
    uint16_t end_minute;
    uint8_t enabled;
} club_calls_audit_hours_case;

typedef struct club_calls_audit_job_case {
    uint64_t lease_seq;
    int64_t lease_end_utc;
    uint32_t text_bytes;
    uint16_t site_id;
    uint8_t image_count;
    uint8_t zero_job_id;
    uint8_t zero_pub_id;
} club_calls_audit_job_case;

typedef struct club_calls_audit_content_case {
    uint64_t lease_seq;
    uint8_t has_text_blob;
    uint8_t committed;
    uint8_t image_count;
} club_calls_audit_content_case;

static club_calls_bench club_calls_audit_stored_bench;
static unsigned char club_calls_audit_stored_tail[520];

static evtest_rc club_calls_audit_send_job_claimed(club_calls_bench *bench,
                                                  const work_club_job_claimed *event, bool stored) {
    unsigned char *buffer = bench->work_buf;
    uint32_t tail_bytes = (uint32_t)event->image_count * WORK_CLUB_IMAGE_REF_BYTES;
    if (sizeof *event + tail_bytes > sizeof bench->work_buf) return EVTEST_ARG;
    memcpy(buffer, event, sizeof *event);
    memset(buffer + sizeof *event, 0, tail_bytes);
    for (uint32_t index = 0u; index < event->image_count; index++) {
        uint32_t image_len = 1u;
        unsigned char *record = buffer + sizeof *event + index * WORK_CLUB_IMAGE_REF_BYTES;
        memset(record, 0x11, WORK_CLUB_HASH_BYTES);
        memcpy(record + WORK_CLUB_HASH_BYTES, &image_len, sizeof image_len);
    }
    if (stored) return club_calls_audit_step_stored(bench, WORK_CLUB_JOB_CLAIMED, buffer,
                                                    (uint32_t)sizeof *event + tail_bytes);
    return club_calls_audit_step_checked(bench, WORK_CLUB_JOB_CLAIMED, buffer,
                                         (uint32_t)sizeof *event + tail_bytes);
}

static evtest_rc club_calls_audit_send_job_content(club_calls_bench *bench,
                                                   const work_club_job_content *event, bool stored) {
    unsigned char *buffer = bench->work_buf;
    uint32_t tail_bytes = (uint32_t)event->image_count * WORK_CLUB_IMAGE_REF_BYTES;
    if (sizeof *event + tail_bytes > sizeof bench->work_buf) return EVTEST_ARG;
    memcpy(buffer, event, sizeof *event);
    memset(buffer + sizeof *event, 0, tail_bytes);
    for (uint32_t index = 0u; index < event->image_count; index++) {
        uint32_t image_len = 1u;
        unsigned char *record = buffer + sizeof *event + index * WORK_CLUB_IMAGE_REF_BYTES;
        memset(record, 0x22, WORK_CLUB_HASH_BYTES);
        memcpy(record + WORK_CLUB_HASH_BYTES, &image_len, sizeof image_len);
    }
    if (stored) return club_calls_audit_step_stored(bench, WORK_CLUB_JOB_CONTENT, buffer,
                                                    (uint32_t)sizeof *event + tail_bytes);
    return club_calls_audit_step_checked(bench, WORK_CLUB_JOB_CONTENT, buffer,
                                         (uint32_t)sizeof *event + tail_bytes);
}

static work_club_job_claimed club_calls_audit_stored_job_base(void) {
    work_club_job_claimed event = {.lease_seq = 55u, .lease_end_utc = 1700001000, .text_bytes = 120u,
                                   .site_id = 3u, .flags = 1u, .image_count = 0u};
    club_calls_bench_fill(event.job_id, WORK_CLUB_ID_BYTES, 1u);
    club_calls_bench_fill(event.pub_id, WORK_CLUB_ID_BYTES, 2u);
    club_calls_bench_fill(event.playbook_hash, WORK_CLUB_HASH_BYTES, 3u);
    club_calls_bench_fill(event.content_hash, WORK_CLUB_HASH_BYTES, 4u);
    club_calls_bench_fill(event.text_hash, WORK_CLUB_HASH_BYTES, 5u);
    return event;
}

static work_club_job_content club_calls_audit_stored_content_base(void) {
    work_club_job_content event = {.lease_seq = 55u, .text_bytes = 120u, .site_id = 3u,
                                   .flags = 1u, .has_text_blob = 0u, .image_count = 0u, .committed = 0u};
    club_calls_bench_fill(event.job_id, WORK_CONTENT_ID_BYTES, 1u);
    club_calls_bench_fill(event.pub_id, WORK_CONTENT_ID_BYTES, 2u);
    club_calls_bench_fill(event.playbook_hash, WORK_CONTENT_HASH_BYTES, 3u);
    club_calls_bench_fill(event.content_hash, WORK_CONTENT_HASH_BYTES, 4u);
    club_calls_bench_fill(event.text_blob_hash, WORK_CONTENT_HASH_BYTES, 5u);
    return event;
}

static void t_club_calls_audit_stored_hours_set_refuses_out_of_range(ctest_t *test) {
    static const club_calls_audit_hours_case cases[] = {
        {60u, 120u, 2u}, {1440u, 120u, 1u}, {60u, 1440u, 1u}
    };
    for (size_t index = 0u; index < sizeof cases / sizeof cases[0]; index++) {
        work_site_hours_set event = {.start_min_utc = cases[index].start_minute,
                                     .end_min_utc = cases[index].end_minute, .enabled = cases[index].enabled};
        CHECK(test, club_calls_bench_open(&club_calls_audit_stored_bench));
        club_calls_audit_save_state(&club_calls_audit_stored_bench);
        CHECK_EQ_I64(test, club_calls_audit_step_stored(&club_calls_audit_stored_bench, WORK_SITE_HOURS_SET,
                                                        &event, sizeof event), EVTEST_OK);
        CHECK(test, club_calls_audit_state_unchanged(&club_calls_audit_stored_bench));
        CHECK_EQ_U64(test, evtest_output_count(&club_calls_audit_stored_bench.kit.bench), 0u);
    }
    work_site_hours_set valid = {.start_min_utc = 1439u, .end_min_utc = 0u, .enabled = 1u};
    CHECK(test, club_calls_bench_open(&club_calls_audit_stored_bench));
    CHECK_EQ_I64(test, club_calls_audit_step_checked(&club_calls_audit_stored_bench, WORK_SITE_HOURS_SET,
                                                     &valid, sizeof valid), EVTEST_OK);
    CHECK_EQ_U64(test, club_calls_bench_state(&club_calls_audit_stored_bench)->work_start_min, 1439u);
    CHECK_EQ_U64(test, club_calls_bench_state(&club_calls_audit_stored_bench)->work_end_min, 0u);
    CHECK_EQ_U64(test, club_calls_bench_state(&club_calls_audit_stored_bench)->hours_enabled, 1u);
}

static void t_club_calls_audit_stored_job_claimed_refuses_bad_fields(ctest_t *test) {
    static const club_calls_audit_job_case cases[] = {
        {0u, 1700001000, 120u, 3u, 0u, 0u, 0u},
        {9223372036854775808ULL, 1700001000, 120u, 3u, 0u, 0u, 0u},
        {55u, 1700001000, 120u, 0u, 0u, 0u, 0u},
        {55u, 0, 120u, 3u, 0u, 0u, 0u},
        {55u, -5, 120u, 3u, 0u, 0u, 0u},
        {55u, 1700001000, 8193u, 3u, 0u, 0u, 0u},
        {55u, 1700001000, 120u, 3u, 0u, 1u, 0u},
        {55u, 1700001000, 120u, 3u, 0u, 0u, 1u}
    };
    for (size_t index = 0u; index < sizeof cases / sizeof cases[0]; index++) {
        work_club_job_claimed event = club_calls_audit_stored_job_base();
        event.lease_seq = cases[index].lease_seq;
        event.lease_end_utc = cases[index].lease_end_utc;
        event.text_bytes = cases[index].text_bytes;
        event.site_id = cases[index].site_id;
        event.image_count = cases[index].image_count;
        if (cases[index].zero_job_id != 0u) memset(event.job_id, 0, sizeof event.job_id);
        if (cases[index].zero_pub_id != 0u) memset(event.pub_id, 0, sizeof event.pub_id);
        CHECK(test, club_calls_bench_open(&club_calls_audit_stored_bench));
        club_calls_audit_save_state(&club_calls_audit_stored_bench);
        CHECK_EQ_I64(test, club_calls_audit_send_job_claimed(&club_calls_audit_stored_bench, &event, true), EVTEST_OK);
        CHECK(test, club_calls_audit_state_unchanged(&club_calls_audit_stored_bench));
        CHECK_EQ_U64(test, club_calls_audit_stored_bench.state.staged_valid, 0u);
        CHECK_EQ_U64(test, evtest_output_count(&club_calls_audit_stored_bench.kit.bench), 0u);
    }
}

static void t_club_calls_audit_stored_job_claimed_accepts_limits(ctest_t *test) {
    work_club_job_claimed event = club_calls_audit_stored_job_base();
    event.lease_seq = (uint64_t)INT64_MAX;
    event.lease_end_utc = 1;
    event.text_bytes = 8192u;
    event.site_id = 65535u;
    event.flags = 3u;
    event.image_count = 4u;
    CHECK(test, club_calls_bench_open(&club_calls_audit_stored_bench));
    CHECK_EQ_I64(test, club_calls_audit_send_job_claimed(&club_calls_audit_stored_bench, &event, false), EVTEST_OK);
    CHECK_EQ_U64(test, club_calls_bench_state(&club_calls_audit_stored_bench)->staged_valid, 1u);
    CHECK_EQ_U64(test, club_calls_bench_state(&club_calls_audit_stored_bench)->staged_job.lease_seq,
                 (uint64_t)INT64_MAX);
    CHECK_EQ_U64(test, club_calls_bench_state(&club_calls_audit_stored_bench)->staged_job.site_id, 65535u);
    CHECK_EQ_U64(test, club_calls_bench_state(&club_calls_audit_stored_bench)->staged_job.image_count, 4u);
    CHECK_EQ_U64(test, club_calls_bench_state(&club_calls_audit_stored_bench)->staged_job.images[3].blob_hash[0],
                 0x11u);
}

static void t_club_calls_audit_stored_job_content_refuses_bad_fields(ctest_t *test) {
    static const club_calls_audit_content_case cases[] = {
        {0u, 0u, 0u, 0u}, {9223372036854775808ULL, 0u, 0u, 0u}, {55u, 2u, 0u, 0u},
        {55u, 0u, 2u, 0u}
    };
    for (size_t index = 0u; index < sizeof cases / sizeof cases[0]; index++) {
        work_club_job_content event = club_calls_audit_stored_content_base();
        event.lease_seq = cases[index].lease_seq;
        event.has_text_blob = cases[index].has_text_blob;
        event.committed = cases[index].committed;
        event.image_count = cases[index].image_count;
        CHECK(test, club_calls_bench_open(&club_calls_audit_stored_bench));
        club_calls_audit_save_state(&club_calls_audit_stored_bench);
        CHECK_EQ_I64(test, club_calls_audit_send_job_content(&club_calls_audit_stored_bench, &event, true), EVTEST_OK);
        CHECK(test, club_calls_audit_state_unchanged(&club_calls_audit_stored_bench));
        CHECK_EQ_U64(test, evtest_output_count(&club_calls_audit_stored_bench.kit.bench), 0u);
    }
}

static void t_club_calls_audit_stored_job_content_ignores_unstaged_update(ctest_t *test) {
    work_club_job_content event = club_calls_audit_stored_content_base();
    event.committed = 0u;
    CHECK(test, club_calls_bench_open(&club_calls_audit_stored_bench));
    club_calls_audit_save_state(&club_calls_audit_stored_bench);
    CHECK_EQ_I64(test, club_calls_audit_send_job_content(&club_calls_audit_stored_bench, &event, false), EVTEST_OK);
    CHECK(test, club_calls_audit_state_unchanged(&club_calls_audit_stored_bench));
    CHECK_EQ_U64(test, evtest_output_count(&club_calls_audit_stored_bench.kit.bench), 0u);
}

static void t_club_calls_audit_stored_job_image_count_5_refused_at_boundary(ctest_t *test) {
    work_club_job_claimed claimed = club_calls_audit_stored_job_base();
    work_club_job_content content = club_calls_audit_stored_content_base();
    claimed.image_count = 5u;
    content.image_count = 5u;
    CHECK(test, club_calls_bench_open(&club_calls_audit_stored_bench));
    club_calls_audit_save_state(&club_calls_audit_stored_bench);
    CHECK_EQ_I64(test, club_calls_audit_send_job_claimed(&club_calls_audit_stored_bench, &claimed, true), EVTEST_INVALID);
    CHECK(test, club_calls_audit_state_unchanged(&club_calls_audit_stored_bench));
    CHECK(test, club_calls_bench_open(&club_calls_audit_stored_bench));
    club_calls_audit_save_state(&club_calls_audit_stored_bench);
    CHECK_EQ_I64(test, club_calls_audit_send_job_content(&club_calls_audit_stored_bench, &content, true), EVTEST_INVALID);
    CHECK(test, club_calls_audit_state_unchanged(&club_calls_audit_stored_bench));
}

static void t_club_calls_audit_stored_run_wanted_and_stop_wanted_ignore_unmatched(ctest_t *test) {
    work_run_wanted wanted = {.site_id = 1u, .flags = 0u};
    work_run_stop_wanted stop = {.lease_seq = 15u, .run_id = 3u, .reason = WORK_STOP_REQ_LEASE_LOST};
    club_calls_bench_fill(wanted.job_id, WORK_CLUB_ID_BYTES, 7u);
    club_calls_bench_fill(wanted.pub_id, WORK_CLUB_ID_BYTES, 8u);
    club_calls_bench_fill(stop.job_id, WORK_CLUB_ID_BYTES, 7u);
    club_calls_bench_fill(stop.pub_id, WORK_CLUB_ID_BYTES, 8u);
    CHECK(test, club_calls_bench_open(&club_calls_audit_stored_bench));
    club_calls_audit_save_state(&club_calls_audit_stored_bench);
    CHECK_EQ_I64(test, club_calls_audit_step_checked(&club_calls_audit_stored_bench, WORK_RUN_WANTED,
                                                     &wanted, sizeof wanted), EVTEST_OK);
    CHECK(test, club_calls_audit_state_unchanged(&club_calls_audit_stored_bench));
    CHECK_EQ_U64(test, evtest_output_count(&club_calls_audit_stored_bench.kit.bench), 0u);
    CHECK_EQ_I64(test, club_calls_audit_step_checked(&club_calls_audit_stored_bench, WORK_RUN_STOP_WANTED,
                                                     &stop, sizeof stop), EVTEST_OK);
    CHECK(test, club_calls_audit_state_unchanged(&club_calls_audit_stored_bench));
    CHECK_EQ_U64(test, evtest_output_count(&club_calls_audit_stored_bench.kit.bench), 0u);
}

static void t_club_calls_audit_stored_want_and_result_ignore_invalid(ctest_t *test) {
    work_run_wanted wanted = {.site_id = 1u, .flags = 0u};
    outcall_result result = {.go_seq = 99u, .outcome = OUTCALL_OUTCOME_OK};
    static const uint16_t services[] = {2u, 1u, 1u};
    static const uint16_t operations[] = {1u, 0u, 4u};
    club_calls_bench_fill(wanted.job_id, WORK_CLUB_ID_BYTES, 7u);
    club_calls_bench_fill(wanted.pub_id, WORK_CLUB_ID_BYTES, 8u);
    for (size_t index = 0u; index < 3u; index++) {
        outcall_want want = {.call = 1u, .service = services[index], .operation = operations[index]};
        CHECK(test, club_calls_bench_open(&club_calls_audit_stored_bench));
        club_calls_audit_save_state(&club_calls_audit_stored_bench);
        CHECK_EQ_I64(test, club_calls_audit_step_stored(&club_calls_audit_stored_bench, WORK_OUTCALL_WANT,
                                                        &want, sizeof want), EVTEST_OK);
        CHECK(test, club_calls_audit_state_unchanged(&club_calls_audit_stored_bench));
        CHECK_EQ_U64(test, evtest_output_count(&club_calls_audit_stored_bench.kit.bench), 0u);
    }
    CHECK(test, club_calls_bench_open(&club_calls_audit_stored_bench));
    club_calls_audit_save_state(&club_calls_audit_stored_bench);
    CHECK_EQ_I64(test, club_calls_audit_step_stored(&club_calls_audit_stored_bench, WORK_OUTCALL_RESULT,
                                                    &result, sizeof result), EVTEST_OK);
    CHECK(test, club_calls_audit_state_unchanged(&club_calls_audit_stored_bench));
    CHECK_EQ_U64(test, evtest_output_count(&club_calls_audit_stored_bench.kit.bench), 0u);
}

static void t_club_calls_audit_stored_run_ended_content_failed_ignore(ctest_t *test) {
    work_run_ended ended = {.run_id = 1u, .result = WORK_RESULT_DONE};
    work_content_failed failed = {.lease_seq = 99u, .fail_code = WORK_FAIL_BLOB_MISSING};
    const club_calls_state *state;
    CHECK(test, club_calls_audit_setup_claimed(&club_calls_audit_stored_bench, 0u));
    state = club_calls_bench_state(&club_calls_audit_stored_bench);
    club_calls_bench_fill(ended.job_id, WORK_CLUB_ID_BYTES, 9u);
    club_calls_bench_fill(ended.pub_id, WORK_CLUB_ID_BYTES, 9u);
    memcpy(failed.job_id, state->active_job.job_id, WORK_CLUB_ID_BYTES);
    memcpy(failed.pub_id, state->active_job.pub_id, WORK_CLUB_ID_BYTES);
    club_calls_audit_save_state(&club_calls_audit_stored_bench);
    CHECK(test, club_calls_bench_step(&club_calls_audit_stored_bench, WORK_RUN_ENDED, &ended, sizeof ended));
    CHECK(test, club_calls_audit_state_unchanged(&club_calls_audit_stored_bench));
    CHECK_EQ_U64(test, evtest_output_count(&club_calls_audit_stored_bench.kit.bench), 0u);
    club_calls_audit_save_state(&club_calls_audit_stored_bench);
    CHECK(test, club_calls_bench_step(&club_calls_audit_stored_bench, WORK_CONTENT_FAILED, &failed, sizeof failed));
    CHECK(test, club_calls_audit_state_unchanged(&club_calls_audit_stored_bench));
    CHECK_EQ_U64(test, evtest_output_count(&club_calls_audit_stored_bench.kit.bench), 0u);
}

static void t_club_calls_audit_stored_report_queued_tail_mismatch_at_boundary(ctest_t *test) {
    work_club_report_queued event = {.lease_seq = 55u, .result = WORK_CLUB_RES_LIVE, .evidence_count = 1u,
                                     .evidence_bytes = 32u, .url_bytes = 0u};
    CHECK(test, club_calls_bench_open(&club_calls_audit_stored_bench));
    club_calls_audit_save_state(&club_calls_audit_stored_bench);
    CHECK_EQ_I64(test, club_calls_audit_step_checked(&club_calls_audit_stored_bench, WORK_CLUB_REPORT_QUEUED,
                                                     &event, sizeof event), EVTEST_INVALID);
    CHECK(test, club_calls_audit_state_unchanged(&club_calls_audit_stored_bench));
    CHECK_EQ_U64(test, evtest_output_count(&club_calls_audit_stored_bench.kit.bench), 0u);
}

static void club_calls_audit_stored_fill_readback_url(unsigned char *buffer, uint16_t length) {
    static const char prefix[] = "https://a.test/";
    size_t prefix_len = sizeof prefix - 1u;
    memcpy(buffer, prefix, prefix_len);
    if (length > prefix_len) memset(buffer + prefix_len, 'a', length - prefix_len);
}

static void t_club_calls_audit_stored_readback_invalid_url_not_copied(ctest_t *test) {
    work_readback_ended event = {.run_id = 1u, .tries_done = 1u, .url_bytes = 13u, .result = WORK_RB_RES_LIVE};
    unsigned char *buffer = club_calls_audit_stored_bench.work_buf;
    CHECK(test, club_calls_bench_open(&club_calls_audit_stored_bench));
    memcpy(buffer, &event, sizeof event);
    memcpy(buffer + sizeof event, "not a url!!!!", 13u);
    CHECK_EQ_I64(test, club_calls_audit_step_checked(&club_calls_audit_stored_bench, WORK_READBACK_ENDED,
                                                     buffer, (uint32_t)sizeof event + 13u), EVTEST_OK);
    CHECK_EQ_U64(test, club_calls_bench_state(&club_calls_audit_stored_bench)->readback_live, 1u);
    CHECK_EQ_U64(test, club_calls_bench_state(&club_calls_audit_stored_bench)->url_len, 0u);
    CHECK_EQ_U64(test, club_calls_bench_state(&club_calls_audit_stored_bench)->readback_url[0], 0u);
}

static void t_club_calls_audit_stored_content_failed_job_mismatch_ignored(ctest_t *test) {
    work_content_failed failed = {.lease_seq = 15u, .fail_code = WORK_FAIL_BLOB_MISSING};
    const club_calls_state *state;
    CHECK(test, club_calls_audit_setup_claimed(&club_calls_audit_stored_bench, 0u));
    state = club_calls_bench_state(&club_calls_audit_stored_bench);
    club_calls_bench_fill(failed.job_id, WORK_CONTENT_ID_BYTES, 9u);
    memcpy(failed.pub_id, state->active_job.pub_id, WORK_CONTENT_ID_BYTES);
    club_calls_audit_save_state(&club_calls_audit_stored_bench);
    CHECK(test, club_calls_bench_step(&club_calls_audit_stored_bench, WORK_CONTENT_FAILED, &failed, sizeof failed));
    CHECK(test, club_calls_audit_state_unchanged(&club_calls_audit_stored_bench));
    CHECK_EQ_U64(test, evtest_output_count(&club_calls_audit_stored_bench.kit.bench), 0u);
}

static void t_club_calls_audit_stored_readback_url_512_accepts_513_refuses(ctest_t *test) {
    work_readback_ended event = {.run_id = 1u, .tries_done = 1u, .url_bytes = 512u, .result = WORK_RB_RES_LIVE};
    unsigned char *buffer = club_calls_audit_stored_bench.work_buf;
    club_calls_audit_stored_fill_readback_url(club_calls_audit_stored_tail, 513u);
    CHECK(test, club_calls_bench_open(&club_calls_audit_stored_bench));
    memcpy(buffer, &event, sizeof event);
    memcpy(buffer + sizeof event, club_calls_audit_stored_tail, 512u);
    CHECK_EQ_I64(test, club_calls_audit_step_checked(&club_calls_audit_stored_bench, WORK_READBACK_ENDED,
                                                     buffer, (uint32_t)sizeof event + 512u), EVTEST_OK);
    CHECK_EQ_U64(test, club_calls_bench_state(&club_calls_audit_stored_bench)->readback_live, 1u);
    CHECK_EQ_U64(test, club_calls_bench_state(&club_calls_audit_stored_bench)->submitted, 1u);
    CHECK_EQ_U64(test, club_calls_bench_state(&club_calls_audit_stored_bench)->url_len, 512u);
    CHECK_EQ_U64(test, club_calls_bench_state(&club_calls_audit_stored_bench)->readback_url[511], 'a');
    event.url_bytes = 513u;
    memcpy(buffer, &event, sizeof event);
    memcpy(buffer + sizeof event, club_calls_audit_stored_tail, 513u);
    CHECK(test, club_calls_bench_open(&club_calls_audit_stored_bench));
    club_calls_audit_save_state(&club_calls_audit_stored_bench);
    CHECK_EQ_I64(test, club_calls_audit_step_checked(&club_calls_audit_stored_bench, WORK_READBACK_ENDED,
                                                     buffer, (uint32_t)sizeof event + 513u), EVTEST_INVALID);
    CHECK(test, club_calls_audit_state_unchanged(&club_calls_audit_stored_bench));
}

CTEST_SUITE("club_calls_audit_stored",
            {"club_calls_audit_stored_hours_set_refuses_out_of_range",
             t_club_calls_audit_stored_hours_set_refuses_out_of_range},
            {"club_calls_audit_stored_job_claimed_refuses_bad_fields",
             t_club_calls_audit_stored_job_claimed_refuses_bad_fields},
            {"club_calls_audit_stored_job_claimed_accepts_limits",
             t_club_calls_audit_stored_job_claimed_accepts_limits},
            {"club_calls_audit_stored_job_content_refuses_bad_fields",
             t_club_calls_audit_stored_job_content_refuses_bad_fields},
            {"club_calls_audit_stored_job_content_ignores_unstaged_update",
             t_club_calls_audit_stored_job_content_ignores_unstaged_update},
            {"club_calls_audit_stored_want_and_result_ignore_invalid",
             t_club_calls_audit_stored_want_and_result_ignore_invalid},
            {"club_calls_audit_stored_run_ended_content_failed_ignore",
             t_club_calls_audit_stored_run_ended_content_failed_ignore},
            {"club_calls_audit_stored_job_image_count_5_boundary",
             t_club_calls_audit_stored_job_image_count_5_refused_at_boundary},
            {"club_calls_audit_stored_wanted_unmatched_ignored",
             t_club_calls_audit_stored_run_wanted_and_stop_wanted_ignore_unmatched},
            {"club_calls_audit_stored_report_queued_tail_mismatch_at_boundary",
             t_club_calls_audit_stored_report_queued_tail_mismatch_at_boundary},
            {"club_calls_audit_stored_readback_url_512_accepts_513_refuses",
             t_club_calls_audit_stored_readback_url_512_accepts_513_refuses},
            {"club_calls_audit_stored_readback_invalid_url_not_copied",
             t_club_calls_audit_stored_readback_invalid_url_not_copied},
            {"club_calls_audit_stored_content_failed_job_mismatch_ignored",
             t_club_calls_audit_stored_content_failed_job_mismatch_ignored})
