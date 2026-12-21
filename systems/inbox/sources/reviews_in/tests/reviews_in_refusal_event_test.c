#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/reviews_in/tests/reviews_in_bench.h"

static evtest_rc reviews_in_refusal_event_fold(uint16_t kind, const void *payload, uint32_t len) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload,
                          .time_us = (int64_t)BENCH_BASE_TIME_S * 1000000, .stored = true};
    return evtest_kit_fold(reviews_in_bench_kit(), &event);
}

static evtest_rc reviews_in_refusal_event_step(uint16_t kind, const void *payload, uint32_t len) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload,
                          .time_us = (int64_t)BENCH_BASE_TIME_S * 1000000, .stored = false};
    return evtest_kit_step(reviews_in_bench_kit(), &event);
}

static bool reviews_in_refusal_event_fold_result(uint64_t go_seq, uint32_t commands) {
    outcall_result result;
    reviews_in_done_arg done;
    memset(&result, 0, sizeof result);
    memset(&done, 0, sizeof done);
    done.reviews = 7U;
    result.go_seq = go_seq;
    result.commands = commands;
    result.http_status = 200U;
    result.outcome = OUTCALL_OUTCOME_OK;
    memcpy(result.done_arg, &done, sizeof done);
    return reviews_in_refusal_event_fold(SOURCES_OUTCALL_RESULT, &result, sizeof result) == EVTEST_OK;
}

static bool reviews_in_refusal_event_fold_done(uint16_t service, uint8_t outcome) {
    outcall_done event;
    memset(&event, 0, sizeof event);
    event.call = 1U;
    event.service = service;
    event.operation = SOURCES_OP_LIST_REVIEWS;
    event.outcome = outcome;
    event.attempts = 1U;
    return reviews_in_refusal_event_fold(SOURCES_OUTCALL_DONE, &event, sizeof event) == EVTEST_OK;
}

static evtest_rc reviews_in_refusal_event_step_done(uint16_t service, uint8_t outcome) {
    outcall_done event;
    memset(&event, 0, sizeof event);
    event.call = 1U;
    event.service = service;
    event.operation = SOURCES_OP_LIST_REVIEWS;
    event.outcome = outcome;
    event.attempts = 1U;
    return reviews_in_refusal_event_step(SOURCES_OUTCALL_DONE, &event, sizeof event);
}

static void t_reviews_in_refusal_event_want_wrong_service_ignored(ctest_t *test) {
    outcall_want want;
    memset(&want, 0, sizeof want);
    want.call = 1U;
    want.service = SOURCES_SERVICE_TELEGRAM;
    want.operation = SOURCES_OP_LIST_REVIEWS;
    want.budget_ms = REVIEWS_IN_REQUEST_BUDGET_MS;
    want.attempts_max = 1U;
    CHECK(test, reviews_in_bench_open());
    CHECK_EQ_I64(test, reviews_in_refusal_event_fold(SOURCES_OUTCALL_WANT, &want, sizeof want), EVTEST_OK);
    CHECK(test, !reviews_in_in_flight(reviews_in_bench_poll()));
}

static void t_reviews_in_refusal_event_result_without_active_go(ctest_t *test) {
    reviews_in_counts counts;
    CHECK(test, reviews_in_bench_open());
    CHECK(test, reviews_in_refusal_event_fold_result(1U, 0U));
    counts = reviews_in_last_counts(reviews_in_bench_poll());
    CHECK_EQ_U64(test, counts.reviews, 0U);
}

static void t_reviews_in_refusal_event_result_stale_go_seq(ctest_t *test) {
    reviews_in_counts counts;
    uint64_t stale_seq = 0U;
    CHECK(test, reviews_in_bench_open());
    CHECK(test, reviews_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK(test, reviews_in_bench_go_from_want(0U));
    stale_seq = reviews_in_bench_poll()->go_seq + 1U;
    CHECK(test, reviews_in_refusal_event_fold_result(stale_seq, 0U));
    counts = reviews_in_last_counts(reviews_in_bench_poll());
    CHECK_EQ_U64(test, counts.reviews, 0U);
}

static void t_reviews_in_refusal_event_result_commands_nonzero(ctest_t *test) {
    reviews_in_counts counts;
    uint64_t active_seq = 0U;
    CHECK(test, reviews_in_bench_open());
    CHECK(test, reviews_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK(test, reviews_in_bench_go_from_want(0U));
    active_seq = reviews_in_bench_poll()->go_seq;
    CHECK(test, reviews_in_refusal_event_fold_result(active_seq, 1U));
    counts = reviews_in_last_counts(reviews_in_bench_poll());
    CHECK_EQ_U64(test, counts.reviews, 0U);
}

static void t_reviews_in_refusal_event_done_wrong_service_fold_ignored(ctest_t *test) {
    CHECK(test, reviews_in_bench_open());
    CHECK(test, reviews_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK(test, reviews_in_refusal_event_fold_done(SOURCES_SERVICE_TELEGRAM, OUTCALL_OUTCOME_UNKNOWN));
    CHECK(test, reviews_in_in_flight(reviews_in_bench_poll()));
}

static void t_reviews_in_refusal_event_tick_while_disabled(ctest_t *test) {
    sources_source_enabled_set enabled_event;
    memset(&enabled_event, 0, sizeof enabled_event);
    enabled_event.channel = SOURCES_CHANNEL_REVIEWS;
    enabled_event.enabled = 0U;
    CHECK(test, reviews_in_bench_open());
    CHECK_EQ_I64(test, reviews_in_refusal_event_fold(SOURCES_SOURCE_ENABLED_SET, &enabled_event,
                                                     sizeof enabled_event), EVTEST_OK);
    CHECK(test, reviews_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK_EQ_U64(test, reviews_in_bench_outputs(), 0);
}

static void t_reviews_in_refusal_event_tick_while_stopped(ctest_t *test) {
    sources_reviews_stopped stopped_event;
    memset(&stopped_event, 0, sizeof stopped_event);
    stopped_event.reason = SOURCES_STOP_UNAUTHORIZED;
    stopped_event.channel = SOURCES_CHANNEL_REVIEWS;
    CHECK(test, reviews_in_bench_open());
    CHECK_EQ_I64(test, reviews_in_refusal_event_fold(SOURCES_REVIEWS_STOPPED, &stopped_event,
                                                     sizeof stopped_event), EVTEST_OK);
    CHECK(test, reviews_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK_EQ_U64(test, reviews_in_bench_outputs(), 0);
}

static void t_reviews_in_refusal_event_done_wrong_service_handler_ignored(ctest_t *test) {
    CHECK(test, reviews_in_bench_open());
    CHECK_EQ_I64(test, reviews_in_refusal_event_step_done(SOURCES_SERVICE_TELEGRAM, OUTCALL_OUTCOME_OK),
                 EVTEST_OK);
    CHECK_EQ_U64(test, reviews_in_bench_outputs(), 0);
}

static void t_reviews_in_refusal_event_done_while_disabled(ctest_t *test) {
    sources_source_enabled_set enabled_event;
    memset(&enabled_event, 0, sizeof enabled_event);
    enabled_event.channel = SOURCES_CHANNEL_REVIEWS;
    enabled_event.enabled = 0U;
    CHECK(test, reviews_in_bench_open());
    CHECK_EQ_I64(test, reviews_in_refusal_event_fold(SOURCES_SOURCE_ENABLED_SET, &enabled_event,
                                                     sizeof enabled_event), EVTEST_OK);
    CHECK_EQ_I64(test, reviews_in_refusal_event_step_done(SOURCES_SERVICE_REVIEWS, OUTCALL_OUTCOME_OK),
                 EVTEST_OK);
    CHECK_EQ_U64(test, reviews_in_bench_outputs(), 0);
}

static void t_reviews_in_refusal_event_done_while_stopped(ctest_t *test) {
    sources_reviews_stopped stopped_event;
    memset(&stopped_event, 0, sizeof stopped_event);
    stopped_event.reason = SOURCES_STOP_UNAUTHORIZED;
    stopped_event.channel = SOURCES_CHANNEL_REVIEWS;
    CHECK(test, reviews_in_bench_open());
    CHECK_EQ_I64(test, reviews_in_refusal_event_fold(SOURCES_REVIEWS_STOPPED, &stopped_event,
                                                     sizeof stopped_event), EVTEST_OK);
    CHECK_EQ_I64(test, reviews_in_refusal_event_step_done(SOURCES_SERVICE_REVIEWS, OUTCALL_OUTCOME_OK),
                 EVTEST_OK);
    CHECK_EQ_U64(test, reviews_in_bench_outputs(), 0);
}

static void t_reviews_in_refusal_event_done_while_poll_active_ok(ctest_t *test) {
    CHECK(test, reviews_in_bench_open());
    CHECK(test, reviews_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK_EQ_I64(test, reviews_in_refusal_event_step_done(SOURCES_SERVICE_REVIEWS, OUTCALL_OUTCOME_OK),
                 EVTEST_OK);
    CHECK_EQ_U64(test, reviews_in_bench_outputs(), 0);
}

CTEST_SUITE("reviews_in_refusal_event",
            {"want_wrong_service_ignored", t_reviews_in_refusal_event_want_wrong_service_ignored},
            {"result_without_active_go_ignored", t_reviews_in_refusal_event_result_without_active_go},
            {"result_stale_go_seq_ignored", t_reviews_in_refusal_event_result_stale_go_seq},
            {"result_commands_nonzero_ignored", t_reviews_in_refusal_event_result_commands_nonzero},
            {"done_wrong_service_fold_ignored",
             t_reviews_in_refusal_event_done_wrong_service_fold_ignored},
            {"tick_while_disabled_ignored", t_reviews_in_refusal_event_tick_while_disabled},
            {"tick_while_stopped_ignored", t_reviews_in_refusal_event_tick_while_stopped},
            {"done_wrong_service_handler_ignored",
             t_reviews_in_refusal_event_done_wrong_service_handler_ignored},
            {"done_while_disabled_ignored", t_reviews_in_refusal_event_done_while_disabled},
            {"done_while_stopped_ignored", t_reviews_in_refusal_event_done_while_stopped},
            {"done_while_poll_active_ok_ignored", t_reviews_in_refusal_event_done_while_poll_active_ok})
