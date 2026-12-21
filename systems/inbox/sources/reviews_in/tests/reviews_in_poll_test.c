#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/cred/cred.h"
#include "systems/inbox/sources/reviews_in/tests/reviews_in_bench.h"

static bench_req_parts req_parts;

static core_str_t fake_identity(const void *context, core_str_t name) {
    (void)context;
    if (core_str_eq(name, core_str_from_cstr("GMB_ACCOUNT_ID"))) return core_str_from_cstr("100001");
    if (core_str_eq(name, core_str_from_cstr("GMB_LOCATION_ID"))) return core_str_from_cstr("200002");
    return (core_str_t){NULL, 0};
}

static core_str_t fake_lookup(const void *context, core_str_t name, bool taken) {
    (void)context;
    if (taken && core_str_eq(name, core_str_from_cstr("access_token"))) {
        return core_str_from_cstr("fake-access-token-001");
    }
    return (core_str_t){NULL, 0};
}

static bool fill_template(core_str_t tpl, char *room, size_t cap, core_str_t *out_str) {
    core_buf_t buf;
    cred_source source = {.lookup = fake_lookup, .identity = fake_identity};
    cred_filled filled = {.out = &buf, .most = (uint32_t)cap};
    if (!core_buf_init(&buf, room, cap)) return false;
    if (cred_fill(tpl, &source, &filled) != CRED_OK) return false;
    *out_str = core_buf_str(&buf);
    return true;
}

static void t_default_limits_and_ids_pinned(ctest_t *test) {
    sources_reviews_settings cfg;
    CHECK(test, reviews_in_bench_open());
    CHECK(test, reviews_in_poll_settings(reviews_in_bench_poll(), &cfg));
    CHECK_EQ_U64(test, cfg.period_s, 3600);
    CHECK_EQ_U64(test, cfg.cold_start_days, 7);
    CHECK_EQ_U64(test, cfg.channel, 2);
    CHECK_EQ_U64(test, SOURCES_REVIEWS_PAGE_SIZE, 50);
    CHECK_EQ_U64(test, SOURCES_REVIEWS_PAGES_MAX, 3);
    CHECK_EQ_U64(test, SOURCES_REVIEWS_PERIOD_MIN_S, 60);
    CHECK_EQ_U64(test, SOURCES_REVIEWS_PERIOD_MAX_S, 86400);
    CHECK_EQ_U64(test, SOURCES_REVIEWS_COLD_MIN_DAYS, 0);
    CHECK_EQ_U64(test, SOURCES_REVIEWS_COLD_MAX_DAYS, 90);
    CHECK_EQ_U64(test, sizeof(reviews_in_poll), 1200);
    CHECK_EQ_U64(test, SOURCES_SERVICE_REVIEWS, 2);
    CHECK_EQ_U64(test, SOURCES_OP_LIST_REVIEWS, 2);
    CHECK_EQ_U64(test, SOURCES_OP_REFRESH_TOKEN, 3);
}

static void check_list_request(ctest_t *test) {
    static char path_room[CRED_PATH_MAX];
    static char auth_room[CRED_AUTHORIZATION_MAX];
    ev_head head;
    const unsigned char *payload = NULL;
    core_str_t filled_path;
    core_str_t filled_auth;
    CHECK(test, reviews_in_bench_go_from_want(0));
    CHECK(test, reviews_in_bench_find_kind(SOURCES_OUTCALL_REQUEST, 0, &head, &payload));
    CHECK(test, reviews_in_bench_unpack_request(payload, head.len, &req_parts));
    CHECK(test, core_str_eq(req_parts.method, core_str_from_cstr("GET")));
    CHECK(test, core_str_eq(req_parts.host, core_str_from_cstr("mybusiness.googleapis.com")));
    CHECK_EQ_U64(test, req_parts.fixed.to_blob, 1);
    CHECK(test, fill_template(req_parts.path, path_room, sizeof path_room, &filled_path));
    CHECK(test, core_str_eq(filled_path, core_str_from_cstr(
                                             "/v4/accounts/100001/locations/200002/reviews"
                                             "?pageSize=50&orderBy=updateTime%20desc")));
    CHECK(test, fill_template(req_parts.auth, auth_room, sizeof auth_room, &filled_auth));
    CHECK(test, core_str_eq(filled_auth, core_str_from_cstr("Bearer fake-access-token-001")));
}

static void t_list_request_shape_and_period_wake(ctest_t *test) {
    ev_head head;
    const unsigned char *payload = NULL;
    clock_wake wake;
    CHECK(test, reviews_in_bench_open());
    CHECK(test, reviews_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK(test, reviews_in_in_flight(reviews_in_bench_poll()));
    CHECK_EQ_U64(test, reviews_in_bench_count_kind(SOURCES_POLL_STARTED), 1);
    CHECK(test, reviews_in_bench_find_kind(SOURCES_CLOCK_WAKE, 0, &head, &payload));
    memcpy(&wake, payload, sizeof wake);
    CHECK_EQ_U64(test, wake.after_s, 3600);
    check_list_request(test);
}

static void t_one_call_in_flight_ignores_extra_tick(ctest_t *test) {
    CHECK(test, reviews_in_bench_open());
    CHECK(test, reviews_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK_EQ_U64(test, reviews_in_bench_count_kind(SOURCES_OUTCALL_WANT), 1);
    CHECK(test, reviews_in_bench_tick(BENCH_BASE_TIME_S + 7200));
    CHECK_EQ_U64(test, reviews_in_bench_count_kind(SOURCES_OUTCALL_WANT), 0);
}

static void t_cold_start_filters_old_reviews_and_sets_mark(ctest_t *test) {
    static const char body[] =
        "{\"reviews\":["
        "{\"reviewId\":\"r-new\",\"name\":\"accounts/1/locations/2/reviews/r-new\","
        "\"starRating\":\"FIVE\",\"comment\":\"fresh visit\","
        "\"createTime\":\"2026-01-30T10:00:00Z\",\"updateTime\":\"2026-01-31T10:00:00Z\"},"
        "{\"reviewId\":\"r-old\",\"name\":\"accounts/1/locations/2/reviews/r-old\","
        "\"starRating\":\"TWO\",\"comment\":\"years ago\","
        "\"createTime\":\"2024-01-01T10:00:00Z\",\"updateTime\":\"2024-01-01T10:00:00Z\"}"
        "]}";
    int64_t mark_utc = 0;
    uint32_t mark_nanos = 0;
    reviews_in_counts counts;
    CHECK(test, reviews_in_bench_open());
    CHECK(test, reviews_in_bench_set_settings(3600, 7));
    CHECK(test, reviews_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK(test, reviews_in_bench_answer_blob(200, body, NULL));
    CHECK_EQ_U64(test, reviews_in_bench_count_kind(SOURCES_MESSAGE_READY), 1);
    CHECK_EQ_U64(test, reviews_in_bench_count_kind(SOURCES_REVIEW_SEEN), 1);
    CHECK_EQ_U64(test, reviews_in_bench_count_kind(SOURCES_REVIEWS_MARK), 1);
    CHECK(test, reviews_in_mark(reviews_in_bench_poll(), &mark_utc, &mark_nanos));
    CHECK_EQ_I64(test, mark_utc, 1769853600);
    counts = reviews_in_last_counts(reviews_in_bench_poll());
    CHECK_EQ_U64(test, counts.reviews, 2);
    CHECK_EQ_U64(test, counts.accepted, 1);
    CHECK_EQ_U64(test, counts.dropped, 1);
}

static void t_cold_start_empty_window_still_sets_mark(ctest_t *test) {
    static const char body[] =
        "{\"reviews\":["
        "{\"reviewId\":\"r-old\",\"name\":\"accounts/1/locations/2/reviews/r-old\","
        "\"starRating\":\"THREE\",\"updateTime\":\"2024-01-01T10:00:00Z\"}"
        "]}";
    int64_t mark_utc = 0;
    uint32_t mark_nanos = 0;
    CHECK(test, reviews_in_bench_open());
    CHECK(test, reviews_in_bench_set_settings(3600, 0));
    CHECK(test, reviews_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK(test, reviews_in_bench_answer_blob(200, body, NULL));
    CHECK_EQ_U64(test, reviews_in_bench_count_kind(SOURCES_MESSAGE_READY), 0);
    CHECK_EQ_U64(test, reviews_in_bench_count_kind(SOURCES_REVIEWS_MARK), 1);
    CHECK(test, reviews_in_mark(reviews_in_bench_poll(), &mark_utc, &mark_nanos));
    CHECK_EQ_I64(test, mark_utc, BENCH_BASE_TIME_S);
}

static void check_page_two_path(ctest_t *test, const char *expected) {
    static char path_room[CRED_PATH_MAX];
    ev_head head;
    const unsigned char *payload = NULL;
    core_str_t filled_path;
    CHECK(test, reviews_in_bench_go_from_want(0));
    CHECK(test, reviews_in_bench_find_kind(SOURCES_OUTCALL_REQUEST, 0, &head, &payload));
    CHECK(test, reviews_in_bench_unpack_request(payload, head.len, &req_parts));
    CHECK(test, fill_template(req_parts.path, path_room, sizeof path_room, &filled_path));
    CHECK(test, core_str_eq(filled_path, core_str_from_cstr(expected)));
}

static void t_paging_stops_at_mark_and_passes_encoded_token(ctest_t *test) {
    static const char page1[] =
        "{\"reviews\":[{\"reviewId\":\"r-one\",\"name\":\"accounts/1/locations/2/reviews/r-one\","
        "\"starRating\":\"FIVE\",\"comment\":\"newest\","
        "\"updateTime\":\"2026-02-01T08:00:00Z\"}],\"nextPageToken\":\"tok+a/b=1\"}";
    static const char page2[] =
        "{\"reviews\":[{\"reviewId\":\"r-two\",\"name\":\"accounts/1/locations/2/reviews/r-two\","
        "\"starRating\":\"FOUR\",\"comment\":\"still new\",\"updateTime\":\"2026-02-01T06:00:00Z\"},"
        "{\"reviewId\":\"r-seen\",\"name\":\"accounts/1/locations/2/reviews/r-seen\","
        "\"starRating\":\"ONE\",\"comment\":\"at mark\",\"updateTime\":\"2026-02-01T05:00:00Z\"}],"
        "\"nextPageToken\":\"tok-never-used\"}";
    reviews_in_counts counts;
    CHECK(test, reviews_in_bench_open());
    CHECK(test, reviews_in_bench_set_mark(1769922000, 0));
    CHECK(test, reviews_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK(test, reviews_in_bench_answer_blob(200, page1, NULL));
    CHECK_EQ_U64(test, reviews_in_bench_count_kind(SOURCES_REVIEWS_PAGE), 1);
    CHECK_EQ_U64(test, reviews_in_bench_count_kind(SOURCES_REVIEWS_MARK), 0);
    check_page_two_path(test, "/v4/accounts/100001/locations/200002/reviews"
                              "?pageSize=50&orderBy=updateTime%20desc&pageToken=tok%2Ba%2Fb%3D1");
    CHECK(test, reviews_in_bench_answer_blob(200, page2, NULL));
    CHECK_EQ_U64(test, reviews_in_bench_count_kind(SOURCES_REVIEWS_PAGE), 0);
    CHECK_EQ_U64(test, reviews_in_bench_count_kind(SOURCES_REVIEWS_MARK), 1);
    counts = reviews_in_last_counts(reviews_in_bench_poll());
    CHECK_EQ_U64(test, counts.reviews, 3);
    CHECK_EQ_U64(test, counts.accepted, 2);
    CHECK_EQ_U64(test, counts.dropped, 1);
}

static void t_paging_caps_at_three_pages(ctest_t *test) {
    static const char page1[] =
        "{\"reviews\":[{\"reviewId\":\"p1\",\"name\":\"accounts/1/locations/2/reviews/p1\","
        "\"starRating\":\"FIVE\",\"updateTime\":\"2026-02-01T08:00:00Z\"}],\"nextPageToken\":\"t1\"}";
    static const char page2[] =
        "{\"reviews\":[{\"reviewId\":\"p2\",\"name\":\"accounts/1/locations/2/reviews/p2\","
        "\"starRating\":\"FOUR\",\"updateTime\":\"2026-02-01T07:00:00Z\"}],\"nextPageToken\":\"t2\"}";
    static const char page3[] =
        "{\"reviews\":[{\"reviewId\":\"p3\",\"name\":\"accounts/1/locations/2/reviews/p3\","
        "\"starRating\":\"THREE\",\"updateTime\":\"2026-02-01T06:00:00Z\"}],\"nextPageToken\":\"t3\"}";
    int64_t mark_utc = 0;
    uint32_t mark_nanos = 0;
    CHECK(test, reviews_in_bench_open());
    CHECK(test, reviews_in_bench_set_mark(1769900000, 0));
    CHECK(test, reviews_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK(test, reviews_in_bench_answer_blob(200, page1, NULL));
    CHECK_EQ_U64(test, reviews_in_bench_count_kind(SOURCES_REVIEWS_PAGE), 1);
    CHECK(test, reviews_in_bench_answer_blob(200, page2, NULL));
    CHECK_EQ_U64(test, reviews_in_bench_count_kind(SOURCES_REVIEWS_PAGE), 1);
    CHECK(test, reviews_in_bench_answer_blob(200, page3, NULL));
    CHECK_EQ_U64(test, reviews_in_bench_count_kind(SOURCES_REVIEWS_PAGE), 0);
    CHECK_EQ_U64(test, reviews_in_bench_count_kind(SOURCES_REVIEWS_MARK), 1);
    CHECK(test, reviews_in_mark(reviews_in_bench_poll(), &mark_utc, &mark_nanos));
    CHECK_EQ_I64(test, mark_utc, 1769932800);
}

static bool poll_and_capture_ready(const char *body, sources_message_ready *out_ready) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!reviews_in_bench_open() || !reviews_in_bench_set_mark(1769900000, 0) || !reviews_in_bench_tick(BENCH_BASE_TIME_S)) return false;
    if (!reviews_in_bench_answer_blob(200, body, NULL)) return false;
    if (!reviews_in_bench_find_kind(SOURCES_MESSAGE_READY, 0, &head, &payload)) return false;
    memcpy(out_ready, payload, sizeof *out_ready);
    return true;
}

static void t_restart_between_answer_and_mark_repeats_same_ids(ctest_t *test) {
    static const char body[] =
        "{\"reviews\":[{\"reviewId\":\"rev-restart\",\"name\":\"accounts/1/locations/2/reviews/rev-restart\","
        "\"starRating\":\"FOUR\",\"comment\":\"repeat check\","
        "\"updateTime\":\"2026-02-01T08:00:00Z\"}]}";
    sources_message_ready first_ready;
    sources_message_ready second_ready;
    CHECK(test, poll_and_capture_ready(body, &first_ready));
    CHECK(test, poll_and_capture_ready(body, &second_ready));
    CHECK_EQ_MEM(test, &first_ready, sizeof first_ready, &second_ready, sizeof second_ready);
    CHECK(test, reviews_in_bench_done(SOURCES_OP_LIST_REVIEWS, OUTCALL_OUTCOME_OK, 0));
    CHECK(test, reviews_in_bench_tick(BENCH_BASE_TIME_S + 3600));
    CHECK(test, reviews_in_bench_answer_blob(200, body, NULL));
    CHECK_EQ_U64(test, reviews_in_bench_count_kind(SOURCES_MESSAGE_READY), 0);
}

CTEST_SUITE("reviews_in_poll",
            {"default_limits_and_ids_pinned", t_default_limits_and_ids_pinned},
            {"list_request_shape_and_period_wake", t_list_request_shape_and_period_wake},
            {"one_call_in_flight_ignores_extra_tick", t_one_call_in_flight_ignores_extra_tick},
            {"cold_start_filters_old_reviews_and_sets_mark", t_cold_start_filters_old_reviews_and_sets_mark},
            {"cold_start_empty_window_still_sets_mark", t_cold_start_empty_window_still_sets_mark},
            {"paging_stops_at_mark_and_passes_encoded_token", t_paging_stops_at_mark_and_passes_encoded_token},
            {"paging_caps_at_three_pages", t_paging_caps_at_three_pages},
            {"restart_between_answer_and_mark_repeats_same_ids",
             t_restart_between_answer_and_mark_repeats_same_ids})
