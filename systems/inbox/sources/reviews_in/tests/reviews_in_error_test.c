#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/reviews_in/tests/reviews_in_bench.h"

static bench_req_parts req_parts;

static core_str_t empty_lookup(const void *context, core_str_t name, bool taken) {
    (void)context;
    (void)name;
    (void)taken;
    return (core_str_t){NULL, 0};
}

static core_str_t fill_literal_only(core_str_t tpl, char *room, size_t cap) {
    core_buf_t buf;
    cred_source source = {.lookup = empty_lookup};
    cred_filled filled = {.out = &buf, .most = (uint32_t)cap};
    if (!core_buf_init(&buf, room, cap)) return (core_str_t){NULL, 0};
    if (cred_fill(tpl, &source, &filled) != CRED_OK) return (core_str_t){NULL, 0};
    return core_buf_str(&buf);
}

static void check_refresh_request(ctest_t *test) {
    static char path_room[CRED_PATH_MAX];
    ev_head head;
    const unsigned char *payload = NULL;
    outcall_want want;
    CHECK_EQ_U64(test, reviews_in_bench_count_kind(SOURCES_OUTCALL_WANT), 1);
    CHECK(test, reviews_in_bench_find_kind(SOURCES_OUTCALL_WANT, 0, &head, &payload));
    memcpy(&want, payload, sizeof want);
    CHECK_EQ_U64(test, want.operation, 3);
    CHECK(test, reviews_in_bench_go_from_want(0));
    CHECK(test, reviews_in_bench_find_kind(SOURCES_OUTCALL_REQUEST, 0, &head, &payload));
    CHECK(test, reviews_in_bench_unpack_request(payload, head.len, &req_parts));
    CHECK(test, core_str_eq(req_parts.method, core_str_from_cstr("POST")));
    CHECK(test, core_str_eq(req_parts.host, core_str_from_cstr("oauth2.googleapis.com")));
    CHECK(test, core_str_eq(fill_literal_only(req_parts.path, path_room, sizeof path_room),
                            core_str_from_cstr("/token")));
}

static void check_retry_after_refresh(ctest_t *test, const char *ok_body) {
    ev_head head;
    const unsigned char *payload = NULL;
    outcall_want want;
    uint8_t reason = 0;
    CHECK_EQ_U64(test, reviews_in_bench_count_kind(SOURCES_OUTCALL_WANT), 1);
    CHECK(test, reviews_in_bench_find_kind(SOURCES_OUTCALL_WANT, 0, &head, &payload));
    memcpy(&want, payload, sizeof want);
    CHECK_EQ_U64(test, want.operation, 2);
    CHECK(test, reviews_in_bench_go_from_want(0));
    CHECK(test, reviews_in_bench_answer_blob(200, ok_body, NULL));
    CHECK_EQ_U64(test, reviews_in_bench_count_kind(SOURCES_MESSAGE_READY), 1);
    CHECK(test, !reviews_in_stopped(reviews_in_bench_poll(), &reason));
}

static void t_401_refreshes_once_then_retries_and_succeeds(ctest_t *test) {
    static const char err_401[] = "{\"error\":{\"code\":401,\"message\":\"expired\",\"status\":\"UNAUTHENTICATED\"}}";
    static const char ok_body[] =
        "{\"reviews\":[{\"reviewId\":\"rev-after\",\"name\":\"accounts/1/locations/2/reviews/rev-after\","
        "\"starRating\":\"FIVE\",\"comment\":\"ok\",\"updateTime\":\"2026-02-01T08:00:00Z\"}]}";
    uint8_t reason = 0;
    CHECK(test, reviews_in_bench_open());
    CHECK(test, reviews_in_bench_set_mark(1769900000, 0));
    CHECK(test, reviews_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK(test, reviews_in_bench_answer_inline(401, err_401));
    CHECK(test, !reviews_in_stopped(reviews_in_bench_poll(), &reason));
    check_refresh_request(test);
    CHECK(test, reviews_in_bench_answer_refresh(200, 1, 0));
    check_retry_after_refresh(test, ok_body);
}

static void t_second_401_stops_with_credential_refused(ctest_t *test) {
    static const char err_401[] = "{\"error\":{\"code\":401,\"message\":\"bad\",\"status\":\"UNAUTHENTICATED\"}}";
    uint8_t reason = 0;
    CHECK(test, reviews_in_bench_open());
    CHECK(test, reviews_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK(test, reviews_in_bench_answer_inline(401, err_401));
    CHECK(test, reviews_in_bench_answer_refresh(200, 1, 0));
    CHECK(test, reviews_in_bench_go_from_want(0));
    CHECK(test, reviews_in_bench_answer_inline(401, err_401));
    CHECK(test, reviews_in_stopped(reviews_in_bench_poll(), &reason));
    CHECK_EQ_U64(test, reason, 2);
    CHECK_EQ_U64(test, reviews_in_bench_count_kind(SOURCES_REVIEWS_STOPPED), 1);
}

static void t_403_and_404_stop_with_specific_reasons(ctest_t *test) {
    uint8_t reason = 0;
    CHECK(test, reviews_in_bench_open());
    CHECK(test, reviews_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK(test, reviews_in_bench_answer_inline(403, "{\"error\":{\"code\":403,\"status\":\"PERMISSION_DENIED\"}}"));
    CHECK(test, reviews_in_stopped(reviews_in_bench_poll(), &reason));
    CHECK_EQ_U64(test, reason, 3);
    CHECK(test, reviews_in_bench_open());
    CHECK(test, reviews_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK(test, reviews_in_bench_answer_inline(404, "{\"error\":{\"code\":404,\"status\":\"NOT_FOUND\"}}"));
    CHECK(test, reviews_in_stopped(reviews_in_bench_poll(), &reason));
    CHECK_EQ_U64(test, reason, 4);
}

static void check_ended_outcome(ctest_t *test, uint8_t outcome, uint32_t retry_s) {
    ev_head head;
    const unsigned char *payload = NULL;
    sources_poll_ended ended;
    uint8_t reason = 0;
    CHECK(test, !reviews_in_stopped(reviews_in_bench_poll(), &reason));
    CHECK(test, reviews_in_bench_find_kind(SOURCES_POLL_ENDED, 0, &head, &payload));
    memcpy(&ended, payload, sizeof ended);
    CHECK_EQ_U64(test, ended.outcome, outcome);
    CHECK_EQ_U64(test, ended.retry_after_s, retry_s);
}

static void t_429_respects_retry_after_and_5xx_retries_next_period(ctest_t *test) {
    bench_answer_spec spec_429 = {.status = 429, .retry_after_s = 120,
                                  .driver_outcome = REVIEWS_IN_DRIVER_ANSWERED};
    CHECK(test, reviews_in_bench_open());
    CHECK(test, reviews_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK(test, reviews_in_bench_answer(&spec_429));
    check_ended_outcome(test, OUTCALL_OUTCOME_LIMITED, 120);
    CHECK(test, reviews_in_bench_open());
    CHECK(test, reviews_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK(test, reviews_in_bench_answer_inline(503, "{\"error\":{\"code\":503,\"status\":\"UNAVAILABLE\"}}"));
    check_ended_outcome(test, OUTCALL_OUTCOME_UNKNOWN, 0);
}

static void t_failed_refresh_stops_polling(ctest_t *test) {
    uint8_t reason = 0;
    CHECK(test, reviews_in_bench_open());
    CHECK(test, reviews_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK(test, reviews_in_bench_answer_inline(401, "{\"error\":{\"code\":401}}"));
    CHECK(test, reviews_in_bench_answer_refresh(400, 0, 0));
    CHECK(test, reviews_in_stopped(reviews_in_bench_poll(), &reason));
    CHECK_EQ_U64(test, reason, 2);
}

static void t_bad_shapes_emit_no_records_or_mark(ctest_t *test) {
    static const char *const bad_bodies[] = {
        "not json at all",
        "{\"reviews\":{}}",
        "{\"reviews\":[{\"reviewId\":\"a\",\"name\":\"n\",\"starRating\":\"TEN\","
        "\"updateTime\":\"2026-02-01T08:00:00Z\"}]}",
        "{\"reviews\":[{\"reviewId\":\"a\",\"starRating\":\"FIVE\","
        "\"updateTime\":\"2026-02-01T08:00:00Z\"}]}",
        "{\"reviews\":[{\"reviewId\":\"a\",\"name\":\"n\",\"starRating\":\"FIVE\","
        "\"updateTime\":\"not-a-date\"}]}",
        "{\"averageRating\":5.1}",
        "{} trailing",
    };
    ev_head head;
    const unsigned char *payload = NULL;
    sources_poll_ended ended;
    for (size_t index = 0; index < sizeof bad_bodies / sizeof bad_bodies[0]; index++) {
        CHECK(test, reviews_in_bench_open());
        CHECK(test, reviews_in_bench_set_mark(1769900000, 0));
        CHECK(test, reviews_in_bench_tick(BENCH_BASE_TIME_S));
        CHECK(test, reviews_in_bench_answer_inline(200, bad_bodies[index]));
        CHECK_EQ_U64(test, reviews_in_bench_count_kind(SOURCES_MESSAGE_READY), 0);
        CHECK_EQ_U64(test, reviews_in_bench_count_kind(SOURCES_REVIEWS_MARK), 0);
        CHECK(test, reviews_in_bench_find_kind(SOURCES_POLL_ENDED, 0, &head, &payload));
        memcpy(&ended, payload, sizeof ended);
        CHECK_EQ_U64(test, ended.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    }
}

CTEST_SUITE("reviews_in_error",
            {"401_refreshes_once_then_retries_and_succeeds", t_401_refreshes_once_then_retries_and_succeeds},
            {"second_401_stops_with_credential_refused", t_second_401_stops_with_credential_refused},
            {"403_and_404_stop_with_specific_reasons", t_403_and_404_stop_with_specific_reasons},
            {"429_respects_retry_after_and_5xx_retries_next_period",
             t_429_respects_retry_after_and_5xx_retries_next_period},
            {"failed_refresh_stops_polling", t_failed_refresh_stops_polling},
            {"bad_shapes_emit_no_records_or_mark", t_bad_shapes_emit_no_records_or_mark})
