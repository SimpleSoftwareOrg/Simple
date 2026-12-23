#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/reviews_in/tests/reviews_in_bench.h"

static bool reviews_in_refusal_driver_ended(sources_poll_ended *out_ended) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!reviews_in_bench_find_kind(SOURCES_POLL_ENDED, 0U, &head, &payload)) return false;
    memcpy(out_ended, payload, sizeof *out_ended);
    return true;
}

static void reviews_in_refusal_check_driver(ctest_t *test, uint8_t driver_outcome, uint8_t expect_outcome) {
    bench_answer_spec spec;
    sources_poll_ended ended;
    uint8_t reason = 0U;
    memset(&spec, 0, sizeof spec);
    spec.driver_outcome = driver_outcome;
    CHECK(test, reviews_in_bench_open());
    CHECK(test, reviews_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK(test, reviews_in_bench_answer(&spec));
    CHECK(test, reviews_in_refusal_driver_ended(&ended));
    CHECK_EQ_U64(test, ended.outcome, expect_outcome);
    CHECK(test, !reviews_in_stopped(reviews_in_bench_poll(), &reason));
}

static void t_driver_unreachable_maps_unreachable(ctest_t *test) {
    reviews_in_refusal_check_driver(test, REVIEWS_IN_DRIVER_UNREACHABLE, OUTCALL_OUTCOME_UNREACHABLE);
}

static void t_driver_tls_maps_unreachable(ctest_t *test) {
    reviews_in_refusal_check_driver(test, REVIEWS_IN_DRIVER_TLS, OUTCALL_OUTCOME_UNREACHABLE);
}

static void t_driver_timeout_maps_timeout(ctest_t *test) {
    reviews_in_refusal_check_driver(test, REVIEWS_IN_DRIVER_TIMEOUT, OUTCALL_OUTCOME_TIMEOUT);
}

static void t_driver_too_large_maps_too_large(ctest_t *test) {
    reviews_in_refusal_check_driver(test, REVIEWS_IN_DRIVER_TOO_LARGE, OUTCALL_OUTCOME_TOO_LARGE);
}

static void t_driver_bad_answer_maps_bad_answer(ctest_t *test) {
    reviews_in_refusal_check_driver(test, REVIEWS_IN_DRIVER_BAD_ANSWER, OUTCALL_OUTCOME_BAD_ANSWER);
}

static void t_driver_no_secret_maps_not_configured(ctest_t *test) {
    bench_answer_spec spec = {.driver_outcome = REVIEWS_IN_DRIVER_NO_SECRET};
    sources_poll_ended ended;
    uint8_t reason = 0U;
    CHECK(test, reviews_in_bench_open());
    CHECK(test, reviews_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK(test, reviews_in_bench_answer(&spec));
    CHECK(test, reviews_in_bench_go_from_want(0U));
    CHECK(test, reviews_in_bench_answer(&spec));
    CHECK(test, reviews_in_refusal_driver_ended(&ended));
    CHECK_EQ_U64(test, ended.outcome, OUTCALL_OUTCOME_NOT_CONFIGURED);
    CHECK(test, !reviews_in_stopped(reviews_in_bench_poll(), &reason));
}

static void t_driver_busy_maps_limited(ctest_t *test) {
    reviews_in_refusal_check_driver(test, REVIEWS_IN_DRIVER_BUSY, OUTCALL_OUTCOME_LIMITED);
}

static void t_driver_no_room_maps_too_large(ctest_t *test) {
    reviews_in_refusal_check_driver(test, REVIEWS_IN_DRIVER_NO_ROOM, OUTCALL_OUTCOME_TOO_LARGE);
}

static void t_driver_again_maps_unknown(ctest_t *test) {
    reviews_in_refusal_check_driver(test, REVIEWS_IN_DRIVER_AGAIN, OUTCALL_OUTCOME_UNKNOWN);
}

CTEST_SUITE("reviews_in_refusal_driver",
            {"driver_unreachable_maps_unreachable", t_driver_unreachable_maps_unreachable},
            {"driver_tls_maps_unreachable", t_driver_tls_maps_unreachable},
            {"driver_timeout_maps_timeout", t_driver_timeout_maps_timeout},
            {"driver_too_large_maps_too_large", t_driver_too_large_maps_too_large},
            {"driver_bad_answer_maps_bad_answer", t_driver_bad_answer_maps_bad_answer},
            {"driver_no_secret_maps_not_configured", t_driver_no_secret_maps_not_configured},
            {"driver_busy_maps_limited", t_driver_busy_maps_limited},
            {"driver_no_room_maps_too_large", t_driver_no_room_maps_too_large},
            {"driver_again_maps_unknown", t_driver_again_maps_unknown})
