#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/telegram_in/tests/telegram_in_bench.h"

static void t_conflict_409_stops_polling_once(ctest_t *test) {
    static const char body[] =
        "{\"ok\":false,\"error_code\":409,\"description\":\"Conflict: webhook active\"}";
    ev_head head;
    const unsigned char *payload = NULL;
    sources_stopped stopped;
    uint8_t reason = 0;
    CHECK(test, telegram_in_bench_open() && telegram_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK(test, telegram_in_bench_answer_inline(409, body));
    CHECK_EQ_U64(test, telegram_in_bench_count_kind(SOURCES_STOPPED), 1);
    CHECK(test, telegram_in_bench_find_kind(SOURCES_STOPPED, 0, &head, &payload));
    memcpy(&stopped, payload, sizeof stopped);
    CHECK_EQ_U64(test, stopped.reason, 1);
    CHECK_EQ_U64(test, stopped.http_status, 409);
    CHECK(test, telegram_in_stopped(telegram_in_bench_poll(), &reason));
    CHECK_EQ_U64(test, reason, 1);
    CHECK(test, telegram_in_bench_done(OUTCALL_OUTCOME_REFUSED, 0));
    CHECK(test, telegram_in_bench_tick(BENCH_BASE_TIME_S + 3600));
    CHECK_EQ_U64(test, telegram_in_bench_outputs(), 0);
    CHECK(test, telegram_in_bench_answer_inline(409, body));
    CHECK_EQ_U64(test, telegram_in_bench_count_kind(SOURCES_STOPPED), 0);
}

static void t_unauthorized_401_stops_polling_once(ctest_t *test) {
    static const char body[] =
        "{\"ok\":false,\"error_code\":401,\"description\":\"Unauthorized\"}";
    uint8_t reason = 0;
    CHECK(test, telegram_in_bench_open() && telegram_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK(test, telegram_in_bench_answer_inline(401, body));
    CHECK_EQ_U64(test, telegram_in_bench_count_kind(SOURCES_STOPPED), 1);
    CHECK(test, telegram_in_stopped(telegram_in_bench_poll(), &reason));
    CHECK_EQ_U64(test, reason, 2);
    CHECK(test, telegram_in_bench_done(OUTCALL_OUTCOME_UNAUTHORIZED, 0));
    CHECK(test, telegram_in_bench_tick(BENCH_BASE_TIME_S + 3600));
    CHECK_EQ_U64(test, telegram_in_bench_outputs(), 0);
}

static void t_rate_limited_429_waits_retry_after(ctest_t *test) {
    static const char body[] =
        "{\"ok\":false,\"error_code\":429,\"description\":\"Too Many Requests\","
        "\"parameters\":{\"retry_after\":180}}";
    ev_head head;
    const unsigned char *payload = NULL;
    sources_poll_ended ended;
    outcall_result result;
    uint8_t reason = 0;
    CHECK(test, telegram_in_bench_open() && telegram_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK(test, telegram_in_bench_answer_inline(429, body));
    CHECK(test, !telegram_in_stopped(telegram_in_bench_poll(), &reason));
    CHECK(test, telegram_in_bench_find_kind(SOURCES_POLL_ENDED, 0, &head, &payload));
    memcpy(&ended, payload, sizeof ended);
    CHECK_EQ_U64(test, ended.outcome, OUTCALL_OUTCOME_LIMITED);
    CHECK_EQ_U64(test, ended.retry_after_s, 180);
    CHECK(test, telegram_in_bench_find_kind(SOURCES_OUTCALL_RESULT, 0, &head, &payload));
    memcpy(&result, payload, sizeof result);
    CHECK_EQ_U64(test, result.retry_after_s, 180);
    CHECK(test, telegram_in_bench_done(OUTCALL_OUTCOME_LIMITED, 180));
    CHECK(test, telegram_in_bench_tick(BENCH_BASE_TIME_S + 179));
    CHECK_EQ_U64(test, telegram_in_bench_count_kind(SOURCES_OUTCALL_WANT), 0);
    CHECK(test, telegram_in_bench_tick(BENCH_BASE_TIME_S + 180));
    CHECK_EQ_U64(test, telegram_in_bench_count_kind(SOURCES_OUTCALL_WANT), 1);
}

static void t_malformed_shapes_rejected_without_offset_advance(ctest_t *test) {
    static const char *const bad_bodies[] = {
        "not json at all",
        "[]",
        "{\"result\":[]}",
        "{\"ok\":true}",
        "{\"ok\":true,\"result\":{}}",
        "{\"ok\":true,\"result\":[{\"update_id\":1,\"message\":{\"chat\":{\"id\":1,\"type\":\"unknown\"}}}]}",
        "{\"ok\":true,\"result\":[]} trailing",
        "{\"ok\":false,\"error_code\":500}",
    };
    ev_head head;
    const unsigned char *payload = NULL;
    sources_poll_ended ended;
    for (size_t index = 0; index < sizeof bad_bodies / sizeof bad_bodies[0]; index++) {
        CHECK(test, telegram_in_bench_open() && telegram_in_bench_add_chat(1) && telegram_in_bench_tick(BENCH_BASE_TIME_S));
        CHECK(test, telegram_in_bench_answer_inline(200, bad_bodies[index]));
        CHECK_EQ_U64(test, telegram_in_bench_count_kind(SOURCES_MESSAGE_READY), 0);
        CHECK_EQ_U64(test, telegram_in_bench_count_kind(SOURCES_OFFSET_ADVANCED), 0);
        CHECK(test, telegram_in_bench_find_kind(SOURCES_POLL_ENDED, 0, &head, &payload));
        memcpy(&ended, payload, sizeof ended);
        CHECK_EQ_U64(test, ended.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
        CHECK_EQ_I64(test, telegram_in_offset(telegram_in_bench_poll()), 0);
    }
}

static void t_driver_failure_does_not_advance_offset(ctest_t *test) {
    bench_answer_spec spec = {.status = 0, .driver_outcome = TELEGRAM_IN_DRIVER_TIMEOUT};
    ev_head head;
    const unsigned char *payload = NULL;
    sources_poll_ended ended;
    CHECK(test, telegram_in_bench_open() && telegram_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK(test, telegram_in_bench_answer(&spec));
    CHECK_EQ_U64(test, telegram_in_bench_count_kind(SOURCES_OFFSET_ADVANCED), 0);
    CHECK(test, telegram_in_bench_find_kind(SOURCES_POLL_ENDED, 0, &head, &payload));
    memcpy(&ended, payload, sizeof ended);
    CHECK_EQ_U64(test, ended.outcome, OUTCALL_OUTCOME_TIMEOUT);
}

static void t_settings_bounds_and_forum_thread_id(ctest_t *test) {
    static const char body[] =
        "{\"ok\":true,\"result\":["
        "{\"update_id\":1,\"message\":{\"message_id\":1,\"date\":1700000001,"
        "\"chat\":{\"id\":-10077,\"type\":\"supergroup\"},\"from\":{\"id\":1},"
        "\"message_thread_id\":900,\"text\":\"topic one\"}},"
        "{\"update_id\":2,\"message\":{\"message_id\":2,\"date\":1700000002,"
        "\"chat\":{\"id\":-10077,\"type\":\"supergroup\"},\"from\":{\"id\":2},"
        "\"message_thread_id\":900,\"text\":\"topic two\"}}]}";
    sources_settings_set settings;
    ev_head head;
    const unsigned char *payload = NULL;
    sources_message_ready first;
    sources_message_ready second;
    CHECK(test, telegram_in_bench_open() && telegram_in_bench_add_chat(-10077));
    CHECK(test, telegram_in_bench_set_settings(9, 0, 20));
    CHECK(test, telegram_in_bench_set_settings(120, 30, 10));
    CHECK(test, telegram_in_poll_settings(telegram_in_bench_poll(), &settings));
    CHECK_EQ_U64(test, settings.period_s, 120);
    CHECK_EQ_U64(test, settings.timeout_s, 30);
    CHECK_EQ_U64(test, settings.limit, 10);
    CHECK(test, telegram_in_bench_tick(BENCH_BASE_TIME_S) && telegram_in_bench_answer_inline(200, body));
    CHECK(test, telegram_in_bench_find_kind(SOURCES_MESSAGE_READY, 0, &head, &payload));
    memcpy(&first, payload, sizeof first);
    CHECK(test, telegram_in_bench_find_kind(SOURCES_MESSAGE_READY, 1, &head, &payload));
    memcpy(&second, payload, sizeof second);
    CHECK_EQ_MEM(test, first.thread_key_hash, 32, second.thread_key_hash, 32);
}

CTEST_SUITE("telegram_in_error",
            {"conflict_409_stops_polling_once", t_conflict_409_stops_polling_once},
            {"unauthorized_401_stops_polling_once", t_unauthorized_401_stops_polling_once},
            {"rate_limited_429_waits_retry_after", t_rate_limited_429_waits_retry_after},
            {"malformed_shapes_rejected_without_offset_advance", t_malformed_shapes_rejected_without_offset_advance},
            {"driver_failure_does_not_advance_offset", t_driver_failure_does_not_advance_offset},
            {"settings_bounds_and_forum_thread_id", t_settings_bounds_and_forum_thread_id})
