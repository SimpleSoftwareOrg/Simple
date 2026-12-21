#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/reviews_in/tests/reviews_in_bench.h"

static evtest_rc reviews_in_refusal_answer_step_rc(uint16_t kind, const void *payload, uint32_t len) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload,
                          .time_us = (int64_t)BENCH_BASE_TIME_S * 1000000, .stored = false};
    return evtest_kit_step(reviews_in_bench_kit(), &event);
}

static bool reviews_in_refusal_poll_ended(sources_poll_ended *out_ended) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!reviews_in_bench_find_kind(SOURCES_POLL_ENDED, 0U, &head, &payload)) return false;
    memcpy(out_ended, payload, sizeof *out_ended);
    return true;
}

static void reviews_in_refusal_check_refresh_failure(ctest_t *test, uint16_t status, uint32_t captured) {
    sources_poll_ended ended;
    uint8_t reason = 0U;
    CHECK(test, reviews_in_bench_open());
    CHECK(test, reviews_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK(test, reviews_in_bench_answer_inline(401U, "{\"error\":{\"code\":401}}"));
    CHECK(test, reviews_in_bench_answer_refresh(status, captured, 0U));
    CHECK(test, reviews_in_stopped(reviews_in_bench_poll(), &reason));
    CHECK_EQ_U64(test, reason, 2U);
    CHECK(test, reviews_in_refusal_poll_ended(&ended));
    CHECK_EQ_U64(test, ended.outcome, OUTCALL_OUTCOME_UNAUTHORIZED);
    CHECK_EQ_U64(test, ended.http_status, status);
}

static void t_answer_without_active_go_refused(ctest_t *test) {
    CHECK(test, reviews_in_bench_open());
    CHECK(test, reviews_in_bench_answer_inline(200U, "{}"));
    CHECK_EQ_U64(test, reviews_in_bench_count_kind(SOURCES_POLL_ENDED), 0);
    CHECK_EQ_U64(test, reviews_in_bench_outputs(), 0);
}

static void t_answer_before_go_refused(ctest_t *test) {
    static unsigned char room[sizeof(outcall_answered) + 2U];
    outcall_answered head;
    memset(&head, 0, sizeof head);
    head.go_seq = 1U;
    head.body_bytes = 2U;
    head.status = 200U;
    head.outcome = REVIEWS_IN_DRIVER_ANSWERED;
    memset(room, 0, sizeof room);
    memcpy(room, &head, sizeof head);
    memcpy(room + sizeof head, "{}", 2U);
    CHECK(test, reviews_in_bench_open());
    CHECK(test, reviews_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK_EQ_I64(test, reviews_in_refusal_answer_step_rc(SOURCES_OUTCALL_ANSWERED, room, sizeof room), EVTEST_OK);
    CHECK_EQ_U64(test, reviews_in_bench_outputs(), 0);
}

static void t_answer_stale_go_seq_refused(ctest_t *test) {
    static const unsigned char empty_object[] = "{}";
    bench_answer_spec spec;
    memset(&spec, 0, sizeof spec);
    spec.body = empty_object;
    spec.body_len = 2U;
    spec.status = 200U;
    spec.driver_outcome = REVIEWS_IN_DRIVER_ANSWERED;
    CHECK(test, reviews_in_bench_open());
    CHECK(test, reviews_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK(test, reviews_in_bench_go_from_want(0U));
    spec.go_seq = reviews_in_bench_poll()->go_seq + 1U;
    CHECK(test, reviews_in_bench_answer(&spec));
    CHECK_EQ_U64(test, reviews_in_bench_outputs(), 0);
}

static void t_answer_missing_blob_is_bad_answer(ctest_t *test) {
    bench_answer_spec spec;
    sources_poll_ended ended;
    int64_t mark_utc = 0;
    uint32_t mark_nanos = 0U;
    memset(&spec, 0, sizeof spec);
    spec.status = 200U;
    spec.driver_outcome = REVIEWS_IN_DRIVER_ANSWERED;
    spec.in_blob = 1U;
    memset(spec.blob_hash, 0xAB, sizeof spec.blob_hash);
    CHECK(test, reviews_in_bench_open());
    CHECK(test, reviews_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK(test, reviews_in_bench_answer(&spec));
    CHECK(test, reviews_in_refusal_poll_ended(&ended));
    CHECK_EQ_U64(test, ended.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, reviews_in_bench_count_kind(SOURCES_MESSAGE_READY), 0);
    CHECK(test, !reviews_in_mark(reviews_in_bench_poll(), &mark_utc, &mark_nanos));
}

static void t_answer_empty_body_is_bad_answer(ctest_t *test) {
    sources_poll_ended ended;
    CHECK(test, reviews_in_bench_open());
    CHECK(test, reviews_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK(test, reviews_in_bench_answer_inline(200U, ""));
    CHECK(test, reviews_in_refusal_poll_ended(&ended));
    CHECK_EQ_U64(test, ended.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, reviews_in_bench_count_kind(SOURCES_MESSAGE_READY), 0);
}

static void t_answer_body_longer_than_tail_refused_by_layout(ctest_t *test) {
    outcall_answered head;
    memset(&head, 0, sizeof head);
    head.body_bytes = 1U;
    head.status = 200U;
    head.outcome = REVIEWS_IN_DRIVER_ANSWERED;
    CHECK(test, reviews_in_bench_open());
    CHECK_EQ_I64(test, reviews_in_refusal_answer_step_rc(SOURCES_OUTCALL_ANSWERED, &head, sizeof head),
                 EVTEST_INVALID);
    CHECK_EQ_U64(test, reviews_in_bench_outputs(), 0);
}

static void t_refresh_401_stops_credential_refused(ctest_t *test) {
    reviews_in_refusal_check_refresh_failure(test, 401U, 0U);
}

static void t_refresh_403_stops_credential_refused(ctest_t *test) {
    reviews_in_refusal_check_refresh_failure(test, 403U, 0U);
}

static void t_refresh_404_stops_credential_refused(ctest_t *test) {
    reviews_in_refusal_check_refresh_failure(test, 404U, 0U);
}

static void t_refresh_200_without_captured_stops_credential_refused(ctest_t *test) {
    reviews_in_refusal_check_refresh_failure(test, 200U, 0U);
}

static void t_refresh_429_retries_without_stopping(ctest_t *test) {
    sources_poll_ended ended;
    uint8_t reason = 0U;
    CHECK(test, reviews_in_bench_open());
    CHECK(test, reviews_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK(test, reviews_in_bench_answer_inline(401U, "{\"error\":{\"code\":401}}"));
    CHECK(test, reviews_in_bench_answer_refresh(429U, 0U, 120U));
    CHECK(test, !reviews_in_stopped(reviews_in_bench_poll(), &reason));
    CHECK(test, reviews_in_refusal_poll_ended(&ended));
    CHECK_EQ_U64(test, ended.outcome, OUTCALL_OUTCOME_LIMITED);
    CHECK_EQ_U64(test, ended.retry_after_s, 120U);
    CHECK_EQ_U64(test, reviews_in_bench_count_kind(SOURCES_REVIEWS_STOPPED), 0);
}

static void t_refresh_5xx_returns_unknown_without_stopping(ctest_t *test) {
    sources_poll_ended ended;
    uint8_t reason = 0U;
    CHECK(test, reviews_in_bench_open());
    CHECK(test, reviews_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK(test, reviews_in_bench_answer_inline(401U, "{\"error\":{\"code\":401}}"));
    CHECK(test, reviews_in_bench_answer_refresh(503U, 0U, 0U));
    CHECK(test, !reviews_in_stopped(reviews_in_bench_poll(), &reason));
    CHECK(test, reviews_in_refusal_poll_ended(&ended));
    CHECK_EQ_U64(test, ended.outcome, OUTCALL_OUTCOME_UNKNOWN);
    CHECK_EQ_U64(test, reviews_in_bench_count_kind(SOURCES_REVIEWS_STOPPED), 0);
}

static void t_refresh_driver_timeout_returns_timeout(ctest_t *test) {
    bench_answer_spec spec;
    sources_poll_ended ended;
    uint8_t reason = 0U;
    memset(&spec, 0, sizeof spec);
    spec.driver_outcome = REVIEWS_IN_DRIVER_TIMEOUT;
    CHECK(test, reviews_in_bench_open());
    CHECK(test, reviews_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK(test, reviews_in_bench_answer_inline(401U, "{\"error\":{\"code\":401}}"));
    CHECK(test, reviews_in_bench_answer(&spec));
    CHECK(test, !reviews_in_stopped(reviews_in_bench_poll(), &reason));
    CHECK(test, reviews_in_refusal_poll_ended(&ended));
    CHECK_EQ_U64(test, ended.outcome, OUTCALL_OUTCOME_TIMEOUT);
}

static void t_list_400_returns_bad_answer(ctest_t *test) {
    sources_poll_ended ended;
    uint8_t reason = 0U;
    CHECK(test, reviews_in_bench_open());
    CHECK(test, reviews_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK(test, reviews_in_bench_answer_inline(400U, "{}"));
    CHECK(test, !reviews_in_stopped(reviews_in_bench_poll(), &reason));
    CHECK(test, reviews_in_refusal_poll_ended(&ended));
    CHECK_EQ_U64(test, ended.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
}

static void t_list_error_object_code_403_stops_permission(ctest_t *test) {
    sources_poll_ended ended;
    uint8_t reason = 0U;
    CHECK(test, reviews_in_bench_open());
    CHECK(test, reviews_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK(test, reviews_in_bench_answer_inline(200U, "{\"error\":{\"code\":403}}"));
    CHECK(test, reviews_in_stopped(reviews_in_bench_poll(), &reason));
    CHECK_EQ_U64(test, reason, 3U);
    CHECK(test, reviews_in_refusal_poll_ended(&ended));
    CHECK_EQ_U64(test, ended.outcome, OUTCALL_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, ended.http_status, 403U);
}

CTEST_SUITE("reviews_in_refusal_answer",
            {"answer_without_active_go_refused", t_answer_without_active_go_refused},
            {"answer_before_go_refused", t_answer_before_go_refused},
            {"answer_stale_go_seq_refused", t_answer_stale_go_seq_refused},
            {"answer_missing_blob_is_bad_answer", t_answer_missing_blob_is_bad_answer},
            {"answer_empty_body_is_bad_answer", t_answer_empty_body_is_bad_answer},
            {"answer_body_longer_than_tail_refused_by_layout", t_answer_body_longer_than_tail_refused_by_layout},
            {"refresh_401_stops_credential_refused", t_refresh_401_stops_credential_refused},
            {"refresh_403_stops_credential_refused", t_refresh_403_stops_credential_refused},
            {"refresh_404_stops_credential_refused", t_refresh_404_stops_credential_refused},
            {"refresh_200_without_captured_stops_credential_refused",
             t_refresh_200_without_captured_stops_credential_refused},
            {"refresh_429_retries_without_stopping", t_refresh_429_retries_without_stopping},
            {"refresh_5xx_returns_unknown_without_stopping", t_refresh_5xx_returns_unknown_without_stopping},
            {"refresh_driver_timeout_returns_timeout", t_refresh_driver_timeout_returns_timeout},
            {"list_400_returns_bad_answer", t_list_400_returns_bad_answer},
            {"list_error_object_code_403_stops_permission", t_list_error_object_code_403_stops_permission})
