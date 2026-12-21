#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/reviews_in/tests/reviews_in_bench.h"

static evtest_rc reviews_in_refusal_input_fold(uint16_t kind, const void *payload, uint32_t len) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload,
                          .time_us = (int64_t)BENCH_BASE_TIME_S * 1000000, .stored = true};
    return evtest_kit_fold(reviews_in_bench_kit(), &event);
}

static bool reviews_in_refusal_input_go_page_two(void) {
    outcall_go event;
    reviews_in_arg arg;
    memset(&event, 0, sizeof event);
    memset(&arg, 0, sizeof arg);
    event.call = 1U;
    event.service = SOURCES_SERVICE_REVIEWS;
    event.operation = SOURCES_OP_LIST_REVIEWS;
    event.budget_ms = REVIEWS_IN_REQUEST_BUDGET_MS;
    event.attempt = 1U;
    arg.page_index = 2U;
    memcpy(event.arg, &arg, sizeof arg);
    return reviews_in_bench_go(&event);
}

static core_str_t reviews_in_refusal_input_identity(const void *context, core_str_t name) {
    (void)context;
    if (core_str_eq(name, core_str_from_cstr("GMB_ACCOUNT_ID"))) return core_str_from_cstr("100001");
    if (core_str_eq(name, core_str_from_cstr("GMB_LOCATION_ID"))) return core_str_from_cstr("200002");
    return (core_str_t){NULL, 0};
}

static core_str_t reviews_in_refusal_input_lookup(const void *context, core_str_t name, bool taken) {
    (void)context;
    (void)name;
    (void)taken;
    return (core_str_t){NULL, 0};
}

static bool reviews_in_refusal_input_fill(core_str_t tpl, char *room, size_t cap, core_str_t *out_str) {
    static core_buf_t buf;
    static cred_filled filled;
    cred_source source = {.lookup = reviews_in_refusal_input_lookup,
                          .identity = reviews_in_refusal_input_identity};
    memset(&filled, 0, sizeof filled);
    filled.out = &buf;
    filled.most = (uint32_t)cap;
    if (!core_buf_init(&buf, room, cap)) return false;
    if (cred_fill(tpl, &source, &filled) != CRED_OK) return false;
    *out_str = core_buf_str(&buf);
    return true;
}

static bool reviews_in_refusal_input_page_kept(void) {
    static char path_room[CRED_PATH_MAX];
    static bench_req_parts parts;
    ev_head head;
    const unsigned char *payload = NULL;
    core_str_t filled_path;
    if (!reviews_in_bench_find_kind(SOURCES_OUTCALL_REQUEST, 0U, &head, &payload)) return false;
    if (!reviews_in_bench_unpack_request(payload, head.len, &parts)) return false;
    if (!reviews_in_refusal_input_fill(parts.path, path_room, sizeof path_room, &filled_path)) return false;
    return core_str_eq(filled_path, core_str_from_cstr(
        "/v4/accounts/100001/locations/200002/reviews?pageSize=50&orderBy=updateTime%20desc&pageToken=old"));
}

static bool reviews_in_refusal_input_seed_page(void) {
    unsigned char room[sizeof(sources_reviews_page) + 3U];
    sources_reviews_page page;
    memset(&page, 0, sizeof page);
    page.channel = SOURCES_CHANNEL_REVIEWS;
    page.page_index = 2U;
    page.token_bytes = 3U;
    memset(room, 0, sizeof room);
    memcpy(room, &page, sizeof page);
    memcpy(room + sizeof page, "old", 3U);
    return reviews_in_refusal_input_fold(SOURCES_REVIEWS_PAGE, room, sizeof room) == EVTEST_OK;
}

static void reviews_in_refusal_input_check_page_rejected(ctest_t *test, const void *payload,
                                                         uint32_t len, evtest_rc expect) {
    CHECK(test, reviews_in_bench_open());
    CHECK(test, reviews_in_refusal_input_seed_page());
    CHECK_EQ_I64(test, reviews_in_refusal_input_fold(SOURCES_REVIEWS_PAGE, payload, len), expect);
    CHECK(test, reviews_in_refusal_input_go_page_two());
    CHECK(test, reviews_in_refusal_input_page_kept());
}

static void reviews_in_refusal_input_check_settings_rejected(ctest_t *test,
                                                            const sources_reviews_settings *invalid) {
    sources_reviews_settings cfg;
    CHECK(test, reviews_in_bench_open());
    CHECK(test, reviews_in_bench_set_settings(120U, 30U));
    CHECK_EQ_I64(test, reviews_in_refusal_input_fold(SOURCES_REVIEWS_SETTINGS, invalid, sizeof *invalid), EVTEST_OK);
    CHECK(test, reviews_in_poll_settings(reviews_in_bench_poll(), &cfg));
    CHECK_EQ_U64(test, cfg.period_s, 120U);
    CHECK_EQ_U64(test, cfg.cold_start_days, 30U);
}

static void reviews_in_refusal_input_check_target_rejected(ctest_t *test, const sources_reviews_target *target,
                                                         evtest_rc expect) {
    static const char body[] =
        "{\"reviews\":[{\"reviewId\":\"rev-target\","
        "\"name\":\"accounts/100001/locations/200002/reviews/rev-target\","
        "\"starRating\":\"FIVE\",\"comment\":\"target check\","
        "\"updateTime\":\"2026-02-01T08:00:00Z\"}]}";
    CHECK(test, reviews_in_bench_open());
    CHECK(test, reviews_in_bench_set_target("100001", "200002"));
    CHECK_EQ_I64(test, reviews_in_refusal_input_fold(SOURCES_REVIEWS_TARGET, target, sizeof *target), expect);
    CHECK(test, reviews_in_bench_set_mark(1769900000, 0U));
    CHECK(test, reviews_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK(test, reviews_in_bench_answer_blob(200U, body, NULL));
    CHECK_EQ_U64(test, reviews_in_bench_count_kind(SOURCES_RECIPIENT_BLOB_LONG), 1U);
}

static void reviews_in_refusal_input_check_mark_rejected(ctest_t *test, const sources_reviews_mark *mark) {
    int64_t mark_utc = 0;
    uint32_t mark_nanos = 0U;
    CHECK(test, reviews_in_bench_open());
    CHECK(test, reviews_in_bench_set_mark(1769900000, 5U));
    CHECK_EQ_I64(test, reviews_in_refusal_input_fold(SOURCES_REVIEWS_MARK, mark, sizeof *mark), EVTEST_OK);
    CHECK(test, reviews_in_mark(reviews_in_bench_poll(), &mark_utc, &mark_nanos));
    CHECK_EQ_I64(test, mark_utc, 1769900000);
    CHECK_EQ_U64(test, mark_nanos, 5U);
}

static bool reviews_in_refusal_input_seed_summary(void) {
    sources_reviews_summary summary;
    memset(&summary, 0, sizeof summary);
    summary.call = 1U;
    summary.total_count = 42U;
    summary.average_milli = 4250U;
    summary.has_rating = 1U;
    summary.has_total = 1U;
    summary.channel = SOURCES_CHANNEL_REVIEWS;
    return reviews_in_refusal_input_fold(SOURCES_REVIEWS_SUMMARY, &summary, sizeof summary) == EVTEST_OK;
}

static void reviews_in_refusal_input_check_summary_rejected(ctest_t *test,
                                                            const sources_reviews_summary *invalid) {
    reviews_in_rating_summary summary;
    CHECK(test, reviews_in_bench_open());
    CHECK(test, reviews_in_refusal_input_seed_summary());
    CHECK_EQ_I64(test, reviews_in_refusal_input_fold(SOURCES_REVIEWS_SUMMARY, invalid, sizeof *invalid), EVTEST_OK);
    summary = reviews_in_summary(reviews_in_bench_poll());
    CHECK_EQ_U64(test, summary.average_milli, 4250U);
    CHECK_EQ_U64(test, summary.total_count, 42U);
    CHECK_EQ_U64(test, summary.has_rating, 1U);
}

static void reviews_in_refusal_input_check_not_stopped(ctest_t *test,
                                                       const sources_reviews_stopped *stopped_event) {
    uint8_t reason = 0U;
    CHECK(test, reviews_in_bench_open());
    CHECK_EQ_I64(test, reviews_in_refusal_input_fold(SOURCES_REVIEWS_STOPPED, stopped_event,
                                                    sizeof *stopped_event), EVTEST_OK);
    CHECK(test, !reviews_in_stopped(reviews_in_bench_poll(), &reason));
    CHECK_EQ_U64(test, reason, 0U);
}

static void reviews_in_refusal_input_check_enabled_rejected(ctest_t *test,
                                                           const sources_source_enabled_set *enabled_event,
                                                           evtest_rc expect) {
    CHECK(test, reviews_in_bench_open());
    CHECK_EQ_I64(test, reviews_in_refusal_input_fold(SOURCES_SOURCE_ENABLED_SET, enabled_event,
                                                    sizeof *enabled_event), expect);
    CHECK(test, reviews_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK_EQ_U64(test, reviews_in_bench_count_kind(SOURCES_OUTCALL_WANT), 1U);
}

static void t_reviews_in_refusal_input_settings_wrong_channel(ctest_t *test) {
    sources_reviews_settings invalid;
    memset(&invalid, 0, sizeof invalid);
    invalid.period_s = 60U;
    invalid.cold_start_days = 1U;
    invalid.channel = SOURCES_CHANNEL_TELEGRAM;
    reviews_in_refusal_input_check_settings_rejected(test, &invalid);
}

static void t_reviews_in_refusal_input_settings_period_below_min(ctest_t *test) {
    sources_reviews_settings invalid;
    memset(&invalid, 0, sizeof invalid);
    invalid.period_s = 59U;
    invalid.cold_start_days = 30U;
    invalid.channel = SOURCES_CHANNEL_REVIEWS;
    reviews_in_refusal_input_check_settings_rejected(test, &invalid);
}

static void t_reviews_in_refusal_input_settings_period_above_max(ctest_t *test) {
    sources_reviews_settings invalid;
    memset(&invalid, 0, sizeof invalid);
    invalid.period_s = 86401U;
    invalid.cold_start_days = 30U;
    invalid.channel = SOURCES_CHANNEL_REVIEWS;
    reviews_in_refusal_input_check_settings_rejected(test, &invalid);
}

static void t_reviews_in_refusal_input_settings_cold_above_max(ctest_t *test) {
    sources_reviews_settings invalid;
    memset(&invalid, 0, sizeof invalid);
    invalid.period_s = 120U;
    invalid.cold_start_days = 91U;
    invalid.channel = SOURCES_CHANNEL_REVIEWS;
    reviews_in_refusal_input_check_settings_rejected(test, &invalid);
}

static void t_reviews_in_refusal_input_target_account_zero(ctest_t *test) {
    sources_reviews_target target;
    memset(&target, 0, sizeof target);
    memcpy(target.location, "200002", 6U);
    target.account_bytes = 0U;
    target.location_bytes = 6U;
    reviews_in_refusal_input_check_target_rejected(test, &target, EVTEST_OK);
}

static void t_reviews_in_refusal_input_target_account_above_max(ctest_t *test) {
    sources_reviews_target target;
    memset(&target, 0, sizeof target);
    memcpy(target.location, "200002", 6U);
    target.account_bytes = 33U;
    target.location_bytes = 6U;
    reviews_in_refusal_input_check_target_rejected(test, &target, EVTEST_OK);
}

static void t_reviews_in_refusal_input_target_location_zero(ctest_t *test) {
    sources_reviews_target target;
    memset(&target, 0, sizeof target);
    memcpy(target.account, "100001", 6U);
    target.account_bytes = 6U;
    target.location_bytes = 0U;
    reviews_in_refusal_input_check_target_rejected(test, &target, EVTEST_OK);
}

static void t_reviews_in_refusal_input_target_location_above_max(ctest_t *test) {
    sources_reviews_target target;
    memset(&target, 0, sizeof target);
    memcpy(target.account, "100001", 6U);
    target.account_bytes = 6U;
    target.location_bytes = 33U;
    reviews_in_refusal_input_check_target_rejected(test, &target, EVTEST_OK);
}

static void t_reviews_in_refusal_input_target_reserved_nonzero(ctest_t *test) {
    sources_reviews_target target;
    memset(&target, 0, sizeof target);
    memcpy(target.account, "100001", 6U);
    memcpy(target.location, "200002", 6U);
    target.account_bytes = 6U;
    target.location_bytes = 6U;
    target.reserved[0] = 1U;
    reviews_in_refusal_input_check_target_rejected(test, &target, EVTEST_INVALID);
}

static void t_reviews_in_refusal_input_page_wrong_channel(ctest_t *test) {
    unsigned char room[sizeof(sources_reviews_page) + 3U];
    sources_reviews_page page;
    memset(&page, 0, sizeof page);
    page.channel = SOURCES_CHANNEL_TELEGRAM;
    page.page_index = 2U;
    page.token_bytes = 3U;
    memset(room, 0, sizeof room);
    memcpy(room, &page, sizeof page);
    memcpy(room + sizeof page, "new", 3U);
    reviews_in_refusal_input_check_page_rejected(test, room, sizeof room, EVTEST_OK);
}

static void t_reviews_in_refusal_input_page_index_zero(ctest_t *test) {
    unsigned char room[sizeof(sources_reviews_page) + 3U];
    sources_reviews_page page;
    memset(&page, 0, sizeof page);
    page.channel = SOURCES_CHANNEL_REVIEWS;
    page.page_index = 0U;
    page.token_bytes = 3U;
    memset(room, 0, sizeof room);
    memcpy(room, &page, sizeof page);
    memcpy(room + sizeof page, "new", 3U);
    reviews_in_refusal_input_check_page_rejected(test, room, sizeof room, EVTEST_OK);
}

static void t_reviews_in_refusal_input_page_index_above_max(ctest_t *test) {
    unsigned char room[sizeof(sources_reviews_page) + 3U];
    sources_reviews_page page;
    memset(&page, 0, sizeof page);
    page.channel = SOURCES_CHANNEL_REVIEWS;
    page.page_index = 4U;
    page.token_bytes = 3U;
    memset(room, 0, sizeof room);
    memcpy(room, &page, sizeof page);
    memcpy(room + sizeof page, "new", 3U);
    reviews_in_refusal_input_check_page_rejected(test, room, sizeof room, EVTEST_OK);
}

static void t_reviews_in_refusal_input_page_token_above_max(ctest_t *test) {
    static unsigned char room[sizeof(sources_reviews_page) + 1025U];
    sources_reviews_page page;
    memset(&page, 0, sizeof page);
    page.channel = SOURCES_CHANNEL_REVIEWS;
    page.page_index = 2U;
    page.token_bytes = 1025U;
    memset(room, 'x', sizeof room);
    memcpy(room, &page, sizeof page);
    reviews_in_refusal_input_check_page_rejected(test, room, sizeof room, EVTEST_INVALID);
}

static void t_reviews_in_refusal_input_page_token_above_tail(ctest_t *test) {
    sources_reviews_page page;
    memset(&page, 0, sizeof page);
    page.channel = SOURCES_CHANNEL_REVIEWS;
    page.page_index = 2U;
    page.token_bytes = 1U;
    reviews_in_refusal_input_check_page_rejected(test, &page, sizeof page, EVTEST_INVALID);
}

static void t_reviews_in_refusal_input_mark_wrong_channel(ctest_t *test) {
    sources_reviews_mark mark;
    memset(&mark, 0, sizeof mark);
    mark.mark_utc = 1769950000;
    mark.channel = SOURCES_CHANNEL_TELEGRAM;
    reviews_in_refusal_input_check_mark_rejected(test, &mark);
}

static void t_reviews_in_refusal_input_mark_utc_negative(ctest_t *test) {
    sources_reviews_mark mark;
    memset(&mark, 0, sizeof mark);
    mark.mark_utc = -1;
    mark.channel = SOURCES_CHANNEL_REVIEWS;
    reviews_in_refusal_input_check_mark_rejected(test, &mark);
}

static void t_reviews_in_refusal_input_mark_nanos_above_max(ctest_t *test) {
    sources_reviews_mark mark;
    memset(&mark, 0, sizeof mark);
    mark.mark_utc = 1769950000;
    mark.mark_nanos = 1000000000U;
    mark.channel = SOURCES_CHANNEL_REVIEWS;
    reviews_in_refusal_input_check_mark_rejected(test, &mark);
}

static void t_reviews_in_refusal_input_summary_wrong_channel(ctest_t *test) {
    sources_reviews_summary invalid;
    memset(&invalid, 0, sizeof invalid);
    invalid.call = 2U;
    invalid.total_count = 7U;
    invalid.average_milli = 100U;
    invalid.has_rating = 1U;
    invalid.has_total = 1U;
    invalid.channel = SOURCES_CHANNEL_TELEGRAM;
    reviews_in_refusal_input_check_summary_rejected(test, &invalid);
}

static void t_reviews_in_refusal_input_summary_average_above_max(ctest_t *test) {
    sources_reviews_summary invalid;
    memset(&invalid, 0, sizeof invalid);
    invalid.call = 2U;
    invalid.total_count = 7U;
    invalid.average_milli = 5001U;
    invalid.has_rating = 1U;
    invalid.channel = SOURCES_CHANNEL_REVIEWS;
    reviews_in_refusal_input_check_summary_rejected(test, &invalid);
}

static void t_reviews_in_refusal_input_stopped_wrong_channel(ctest_t *test) {
    sources_reviews_stopped stopped_event;
    memset(&stopped_event, 0, sizeof stopped_event);
    stopped_event.reason = SOURCES_STOP_UNAUTHORIZED;
    stopped_event.channel = SOURCES_CHANNEL_TELEGRAM;
    reviews_in_refusal_input_check_not_stopped(test, &stopped_event);
}

static void t_reviews_in_refusal_input_stopped_reason_below_min(ctest_t *test) {
    sources_reviews_stopped stopped_event;
    memset(&stopped_event, 0, sizeof stopped_event);
    stopped_event.reason = 0U;
    stopped_event.channel = SOURCES_CHANNEL_REVIEWS;
    reviews_in_refusal_input_check_not_stopped(test, &stopped_event);
}

static void t_reviews_in_refusal_input_stopped_reason_above_max(ctest_t *test) {
    sources_reviews_stopped stopped_event;
    memset(&stopped_event, 0, sizeof stopped_event);
    stopped_event.reason = 5U;
    stopped_event.channel = SOURCES_CHANNEL_REVIEWS;
    reviews_in_refusal_input_check_not_stopped(test, &stopped_event);
}

static void t_reviews_in_refusal_input_enabled_wrong_channel(ctest_t *test) {
    sources_source_enabled_set enabled_event;
    memset(&enabled_event, 0, sizeof enabled_event);
    enabled_event.channel = SOURCES_CHANNEL_TELEGRAM;
    enabled_event.enabled = 0U;
    reviews_in_refusal_input_check_enabled_rejected(test, &enabled_event, EVTEST_OK);
}

static void t_reviews_in_refusal_input_enabled_above_max(ctest_t *test) {
    sources_source_enabled_set enabled_event;
    memset(&enabled_event, 0, sizeof enabled_event);
    enabled_event.channel = SOURCES_CHANNEL_REVIEWS;
    enabled_event.enabled = 2U;
    reviews_in_refusal_input_check_enabled_rejected(test, &enabled_event, EVTEST_OK);
}

static void t_reviews_in_refusal_input_enabled_reserved_nonzero(ctest_t *test) {
    sources_source_enabled_set enabled_event;
    memset(&enabled_event, 0, sizeof enabled_event);
    enabled_event.channel = SOURCES_CHANNEL_REVIEWS;
    enabled_event.enabled = 0U;
    enabled_event.reserved[0] = 1U;
    reviews_in_refusal_input_check_enabled_rejected(test, &enabled_event, EVTEST_INVALID);
}

CTEST_SUITE("reviews_in_refusal_input",
            {"settings_wrong_channel_ignored", t_reviews_in_refusal_input_settings_wrong_channel},
            {"settings_period_below_min_ignored", t_reviews_in_refusal_input_settings_period_below_min},
            {"settings_period_above_max_ignored", t_reviews_in_refusal_input_settings_period_above_max},
            {"settings_cold_above_max_ignored", t_reviews_in_refusal_input_settings_cold_above_max},
            {"target_account_zero_ignored", t_reviews_in_refusal_input_target_account_zero},
            {"target_account_above_max_ignored", t_reviews_in_refusal_input_target_account_above_max},
            {"target_location_zero_ignored", t_reviews_in_refusal_input_target_location_zero},
            {"target_location_above_max_ignored", t_reviews_in_refusal_input_target_location_above_max},
            {"target_reserved_nonzero_refused_by_layout",
             t_reviews_in_refusal_input_target_reserved_nonzero},
            {"page_wrong_channel_ignored", t_reviews_in_refusal_input_page_wrong_channel},
            {"page_index_zero_ignored", t_reviews_in_refusal_input_page_index_zero},
            {"page_index_above_max_ignored", t_reviews_in_refusal_input_page_index_above_max},
            {"page_token_above_max_refused_by_layout", t_reviews_in_refusal_input_page_token_above_max},
            {"page_token_above_tail_refused_by_layout", t_reviews_in_refusal_input_page_token_above_tail},
            {"mark_wrong_channel_ignored", t_reviews_in_refusal_input_mark_wrong_channel},
            {"mark_utc_negative_ignored", t_reviews_in_refusal_input_mark_utc_negative},
            {"mark_nanos_above_max_ignored", t_reviews_in_refusal_input_mark_nanos_above_max},
            {"summary_wrong_channel_ignored", t_reviews_in_refusal_input_summary_wrong_channel},
            {"summary_average_above_max_ignored", t_reviews_in_refusal_input_summary_average_above_max},
            {"stopped_wrong_channel_ignored", t_reviews_in_refusal_input_stopped_wrong_channel},
            {"stopped_reason_below_min_ignored", t_reviews_in_refusal_input_stopped_reason_below_min},
            {"stopped_reason_above_max_ignored", t_reviews_in_refusal_input_stopped_reason_above_max},
            {"enabled_wrong_channel_ignored", t_reviews_in_refusal_input_enabled_wrong_channel},
            {"enabled_above_max_ignored", t_reviews_in_refusal_input_enabled_above_max},
            {"enabled_reserved_nonzero_refused_by_layout",
             t_reviews_in_refusal_input_enabled_reserved_nonzero})
