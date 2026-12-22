#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/telegram_in/tests/telegram_in_bench.h"

static void telegram_in_refusal_answer_check_outcome(ctest_t *test, const bench_answer_spec *spec,
                                                     uint8_t want_outcome) {
    ev_head head;
    const unsigned char *payload = NULL;
    sources_poll_ended ended;
    CHECK(test, telegram_in_bench_open());
    CHECK(test, telegram_in_bench_add_chat(1));
    CHECK(test, telegram_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK(test, telegram_in_bench_answer(spec));
    CHECK(test, telegram_in_bench_find_kind(SOURCES_POLL_ENDED, 0, &head, &payload));
    memcpy(&ended, payload, sizeof ended);
    CHECK_EQ_U64(test, ended.outcome, want_outcome);
    CHECK_EQ_U64(test, telegram_in_bench_count_kind(SOURCES_MESSAGE_READY), 0);
    CHECK_EQ_U64(test, telegram_in_bench_count_kind(SOURCES_OFFSET_ADVANCED), 0);
    CHECK_EQ_I64(test, telegram_in_offset(telegram_in_bench_poll()), 0);
}

static void telegram_in_refusal_answer_check_driver(ctest_t *test, uint8_t driver_outcome, uint8_t want_outcome) {
    bench_answer_spec spec = {.status = 0, .driver_outcome = driver_outcome};
    telegram_in_refusal_answer_check_outcome(test, &spec, want_outcome);
}

static void t_telegram_in_answer_missing_blob_refused_bad_answer(ctest_t *test) {
    bench_answer_spec spec = {.status = 200, .driver_outcome = TELEGRAM_IN_DRIVER_ANSWERED, .in_blob = 1};
    telegram_in_refusal_answer_check_outcome(test, &spec, OUTCALL_OUTCOME_BAD_ANSWER);
}

static void t_telegram_in_answer_empty_body_refused_bad_answer(ctest_t *test) {
    bench_answer_spec spec = {.body = (const unsigned char *)"", .body_len = 0, .status = 200,
                              .driver_outcome = TELEGRAM_IN_DRIVER_ANSWERED};
    telegram_in_refusal_answer_check_outcome(test, &spec, OUTCALL_OUTCOME_BAD_ANSWER);
}

static void t_telegram_in_answer_claimed_body_bytes_above_tail_unreachable(ctest_t *test) {
    CHECK(test, telegram_in_bench_open());
    CHECK(test, telegram_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK(test, !telegram_in_bench_answer_claimed_bytes(200, "{\"ok\":true,\"result\":[]}", 24));
    CHECK_EQ_U64(test, telegram_in_bench_count_kind(SOURCES_POLL_ENDED), 0);
    CHECK_EQ_U64(test, telegram_in_bench_count_kind(SOURCES_OFFSET_ADVANCED), 0);
    CHECK_EQ_I64(test, telegram_in_offset(telegram_in_bench_poll()), 0);
}

static void t_telegram_in_answer_without_go_refused_no_output(ctest_t *test) {
    CHECK(test, telegram_in_bench_open());
    CHECK(test, telegram_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK(test, telegram_in_bench_answer_without_go(200, "{\"ok\":true,\"result\":[]}"));
    CHECK_EQ_U64(test, telegram_in_bench_count_kind(SOURCES_POLL_ENDED), 0);
    CHECK_EQ_U64(test, telegram_in_bench_count_kind(SOURCES_OUTCALL_RESULT), 0);
    CHECK(test, telegram_in_in_flight(telegram_in_bench_poll()));
}

static void t_telegram_in_answer_stale_go_seq_refused_no_output(ctest_t *test) {
    CHECK(test, telegram_in_bench_open());
    CHECK(test, telegram_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK(test, telegram_in_bench_answer_stale_go_seq(200, "{\"ok\":true,\"result\":[]}"));
    CHECK_EQ_U64(test, telegram_in_bench_count_kind(SOURCES_POLL_ENDED), 0);
    CHECK_EQ_U64(test, telegram_in_bench_count_kind(SOURCES_OUTCALL_RESULT), 0);
    CHECK(test, telegram_in_in_flight(telegram_in_bench_poll()));
}

static void t_telegram_in_answer_without_in_flight_refused_no_output(ctest_t *test) {
    CHECK(test, telegram_in_bench_open());
    CHECK(test, telegram_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK(test, telegram_in_bench_done(OUTCALL_OUTCOME_OK, 0));
    CHECK(test, telegram_in_bench_answer_inline(200, "{\"ok\":true,\"result\":[]}"));
    CHECK_EQ_U64(test, telegram_in_bench_count_kind(SOURCES_POLL_ENDED), 0);
    CHECK_EQ_U64(test, telegram_in_bench_count_kind(SOURCES_OUTCALL_RESULT), 0);
}

static void t_telegram_in_http_status_not_200_refused_bad_answer(ctest_t *test) {
    bench_answer_spec spec = {.body = (const unsigned char *)"{\"ok\":true,\"result\":[]}", .body_len = 23,
                              .status = 500, .driver_outcome = TELEGRAM_IN_DRIVER_ANSWERED};
    telegram_in_refusal_answer_check_outcome(test, &spec, OUTCALL_OUTCOME_BAD_ANSWER);
}

static void t_telegram_in_error_code_401_stops_unauthorized_without_http_status(ctest_t *test) {
    ev_head head;
    const unsigned char *payload = NULL;
    sources_poll_ended ended;
    uint8_t reason = 0;
    CHECK(test, telegram_in_bench_open());
    CHECK(test, telegram_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK(test, telegram_in_bench_answer_inline(200, "{\"ok\":false,\"error_code\":401}"));
    CHECK(test, telegram_in_bench_find_kind(SOURCES_POLL_ENDED, 0, &head, &payload));
    memcpy(&ended, payload, sizeof ended);
    CHECK_EQ_U64(test, ended.outcome, OUTCALL_OUTCOME_UNAUTHORIZED);
    CHECK(test, telegram_in_stopped(telegram_in_bench_poll(), &reason));
    CHECK_EQ_U64(test, reason, 2);
}

static void t_telegram_in_error_code_409_stops_conflict_without_http_status(ctest_t *test) {
    ev_head head;
    const unsigned char *payload = NULL;
    sources_poll_ended ended;
    uint8_t reason = 0;
    CHECK(test, telegram_in_bench_open());
    CHECK(test, telegram_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK(test, telegram_in_bench_answer_inline(200, "{\"ok\":false,\"error_code\":409}"));
    CHECK(test, telegram_in_bench_find_kind(SOURCES_POLL_ENDED, 0, &head, &payload));
    memcpy(&ended, payload, sizeof ended);
    CHECK_EQ_U64(test, ended.outcome, OUTCALL_OUTCOME_REFUSED);
    CHECK(test, telegram_in_stopped(telegram_in_bench_poll(), &reason));
    CHECK_EQ_U64(test, reason, 1);
}

static void t_telegram_in_error_code_429_marks_limited_without_http_status(ctest_t *test) {
    ev_head head;
    const unsigned char *payload = NULL;
    sources_poll_ended ended;
    CHECK(test, telegram_in_bench_open());
    CHECK(test, telegram_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK(test, telegram_in_bench_answer_inline(200,
          "{\"ok\":false,\"error_code\":429,\"parameters\":{\"retry_after\":5}}"));
    CHECK(test, telegram_in_bench_find_kind(SOURCES_POLL_ENDED, 0, &head, &payload));
    memcpy(&ended, payload, sizeof ended);
    CHECK_EQ_U64(test, ended.outcome, OUTCALL_OUTCOME_LIMITED);
    CHECK_EQ_U64(test, ended.retry_after_s, 5);
    CHECK_EQ_U64(test, telegram_in_bench_count_kind(SOURCES_STOPPED), 0);
}

static void t_telegram_in_driver_unreachable_maps_unreachable(ctest_t *test) {
    telegram_in_refusal_answer_check_driver(test, TELEGRAM_IN_DRIVER_UNREACHABLE, OUTCALL_OUTCOME_UNREACHABLE);
}

static void t_telegram_in_driver_tls_maps_unreachable(ctest_t *test) {
    telegram_in_refusal_answer_check_driver(test, TELEGRAM_IN_DRIVER_TLS, OUTCALL_OUTCOME_UNREACHABLE);
}

static void t_telegram_in_driver_too_large_maps_too_large(ctest_t *test) {
    telegram_in_refusal_answer_check_driver(test, TELEGRAM_IN_DRIVER_TOO_LARGE, OUTCALL_OUTCOME_TOO_LARGE);
}

static void t_telegram_in_driver_bad_answer_maps_bad_answer(ctest_t *test) {
    telegram_in_refusal_answer_check_driver(test, TELEGRAM_IN_DRIVER_BAD_ANSWER, OUTCALL_OUTCOME_BAD_ANSWER);
}

static void t_telegram_in_driver_no_secret_maps_not_configured(ctest_t *test) {
    telegram_in_refusal_answer_check_driver(test, TELEGRAM_IN_DRIVER_NO_SECRET, OUTCALL_OUTCOME_NOT_CONFIGURED);
}

static void t_telegram_in_driver_busy_maps_limited(ctest_t *test) {
    telegram_in_refusal_answer_check_driver(test, TELEGRAM_IN_DRIVER_BUSY, OUTCALL_OUTCOME_LIMITED);
}

static void t_telegram_in_driver_no_room_maps_too_large(ctest_t *test) {
    telegram_in_refusal_answer_check_driver(test, TELEGRAM_IN_DRIVER_NO_ROOM, OUTCALL_OUTCOME_TOO_LARGE);
}

static void t_telegram_in_driver_again_maps_unknown(ctest_t *test) {
    telegram_in_refusal_answer_check_driver(test, TELEGRAM_IN_DRIVER_AGAIN, OUTCALL_OUTCOME_UNKNOWN);
}

CTEST_SUITE("telegram_in_refusal_answer",
            {"answer_missing_blob_refused_bad_answer", t_telegram_in_answer_missing_blob_refused_bad_answer},
            {"answer_empty_body_refused_bad_answer", t_telegram_in_answer_empty_body_refused_bad_answer},
            {"answer_claimed_body_bytes_above_tail_unreachable",
             t_telegram_in_answer_claimed_body_bytes_above_tail_unreachable},
            {"answer_without_go_refused_no_output", t_telegram_in_answer_without_go_refused_no_output},
            {"answer_stale_go_seq_refused_no_output", t_telegram_in_answer_stale_go_seq_refused_no_output},
            {"answer_without_in_flight_refused_no_output",
             t_telegram_in_answer_without_in_flight_refused_no_output},
            {"http_status_not_200_refused_bad_answer", t_telegram_in_http_status_not_200_refused_bad_answer},
            {"error_code_401_stops_unauthorized_without_http_status",
             t_telegram_in_error_code_401_stops_unauthorized_without_http_status},
            {"error_code_409_stops_conflict_without_http_status",
             t_telegram_in_error_code_409_stops_conflict_without_http_status},
            {"error_code_429_marks_limited_without_http_status",
             t_telegram_in_error_code_429_marks_limited_without_http_status},
            {"driver_unreachable_maps_unreachable", t_telegram_in_driver_unreachable_maps_unreachable},
            {"driver_tls_maps_unreachable", t_telegram_in_driver_tls_maps_unreachable},
            {"driver_too_large_maps_too_large", t_telegram_in_driver_too_large_maps_too_large},
            {"driver_bad_answer_maps_bad_answer", t_telegram_in_driver_bad_answer_maps_bad_answer},
            {"driver_no_secret_maps_not_configured", t_telegram_in_driver_no_secret_maps_not_configured},
            {"driver_busy_maps_limited", t_telegram_in_driver_busy_maps_limited},
            {"driver_no_room_maps_too_large", t_telegram_in_driver_no_room_maps_too_large},
            {"driver_again_maps_unknown", t_telegram_in_driver_again_maps_unknown})
