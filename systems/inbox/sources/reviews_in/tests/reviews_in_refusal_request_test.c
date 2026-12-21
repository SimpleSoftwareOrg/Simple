#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/reviews_in/tests/reviews_in_bench.h"

static bool reviews_in_refusal_request_fold(const void *payload, uint32_t len, uint16_t kind) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload,
                          .time_us = (int64_t)BENCH_BASE_TIME_S * 1000000, .stored = true};
    return evtest_kit_fold(reviews_in_bench_kit(), &event) == EVTEST_OK;
}

static bool reviews_in_refusal_request_go(uint16_t service, uint16_t operation,
                                          uint8_t page_index, uint8_t reserved) {
    outcall_go event;
    reviews_in_arg arg;
    memset(&event, 0, sizeof event);
    memset(&arg, 0, sizeof arg);
    event.call = 1U;
    event.service = service;
    event.operation = operation;
    event.budget_ms = REVIEWS_IN_REQUEST_BUDGET_MS;
    event.attempt = 1U;
    arg.page_index = page_index;
    arg.reserved[0] = reserved;
    memcpy(event.arg, &arg, sizeof arg);
    return reviews_in_bench_go(&event);
}

static void t_request_wrong_service_refused(ctest_t *test) {
    CHECK(test, reviews_in_bench_open());
    CHECK(test, reviews_in_refusal_request_go(1U, SOURCES_OP_LIST_REVIEWS, 1U, 0U));
    CHECK_EQ_U64(test, reviews_in_bench_count_kind(SOURCES_OUTCALL_REQUEST), 0);
}

static void t_request_reserved_nonzero_refused(ctest_t *test) {
    CHECK(test, reviews_in_bench_open());
    CHECK(test, reviews_in_refusal_request_go(SOURCES_SERVICE_REVIEWS, SOURCES_OP_LIST_REVIEWS, 1U, 1U));
    CHECK_EQ_U64(test, reviews_in_bench_count_kind(SOURCES_OUTCALL_REQUEST), 0);
}

static void t_request_refresh_page_index_nonzero_refused(ctest_t *test) {
    CHECK(test, reviews_in_bench_open());
    CHECK(test, reviews_in_refusal_request_go(SOURCES_SERVICE_REVIEWS, SOURCES_OP_REFRESH_TOKEN, 1U, 0U));
    CHECK_EQ_U64(test, reviews_in_bench_count_kind(SOURCES_OUTCALL_REQUEST), 0);
}

static void t_request_unknown_operation_refused(ctest_t *test) {
    CHECK(test, reviews_in_bench_open());
    CHECK(test, reviews_in_refusal_request_go(SOURCES_SERVICE_REVIEWS, 1U, 1U, 0U));
    CHECK_EQ_U64(test, reviews_in_bench_count_kind(SOURCES_OUTCALL_REQUEST), 0);
}

static void t_request_list_page_index_zero_refused(ctest_t *test) {
    CHECK(test, reviews_in_bench_open());
    CHECK(test, reviews_in_refusal_request_go(SOURCES_SERVICE_REVIEWS, SOURCES_OP_LIST_REVIEWS, 0U, 0U));
    CHECK_EQ_U64(test, reviews_in_bench_count_kind(SOURCES_OUTCALL_REQUEST), 0);
}

static void t_request_list_page_index_above_three_refused(ctest_t *test) {
    CHECK(test, reviews_in_bench_open());
    CHECK(test, reviews_in_refusal_request_go(SOURCES_SERVICE_REVIEWS, SOURCES_OP_LIST_REVIEWS, 4U, 0U));
    CHECK_EQ_U64(test, reviews_in_bench_count_kind(SOURCES_OUTCALL_REQUEST), 0);
}

static void t_request_page_two_without_token_refused(ctest_t *test) {
    sources_reviews_page page;
    memset(&page, 0, sizeof page);
    page.channel = SOURCES_CHANNEL_REVIEWS;
    page.page_index = 2U;
    CHECK(test, reviews_in_bench_open());
    CHECK(test, reviews_in_refusal_request_fold(&page, sizeof page, SOURCES_REVIEWS_PAGE));
    CHECK(test, reviews_in_refusal_request_go(SOURCES_SERVICE_REVIEWS, SOURCES_OP_LIST_REVIEWS, 2U, 0U));
    CHECK_EQ_U64(test, reviews_in_bench_count_kind(SOURCES_OUTCALL_REQUEST), 0);
}

static void t_request_page_two_token_1024_accepted(ctest_t *test) {
    static unsigned char room[sizeof(sources_reviews_page) + 1024];
    ev_head head;
    const unsigned char *payload = NULL;
    bench_req_parts parts;
    sources_reviews_page page;
    memset(&page, 0, sizeof page);
    page.channel = SOURCES_CHANNEL_REVIEWS;
    page.page_index = 2U;
    page.token_bytes = 1024U;
    memset(room, 't', sizeof room);
    memcpy(room, &page, sizeof page);
    CHECK(test, reviews_in_bench_open());
    CHECK(test, reviews_in_refusal_request_fold(room, sizeof room, SOURCES_REVIEWS_PAGE));
    CHECK(test, reviews_in_refusal_request_go(SOURCES_SERVICE_REVIEWS, SOURCES_OP_LIST_REVIEWS, 2U, 0U));
    CHECK(test, reviews_in_bench_find_kind(SOURCES_OUTCALL_REQUEST, 0U, &head, &payload));
    CHECK(test, reviews_in_bench_unpack_request(payload, head.len, &parts));
    CHECK(test, reviews_in_bench_contains_bytes((const unsigned char *)parts.path.ptr,
                                                parts.path.len, "pageToken="));
    CHECK(test, parts.path.len <= 2048U);
}

CTEST_SUITE("reviews_in_refusal_request",
            {"request_wrong_service_refused", t_request_wrong_service_refused},
            {"request_reserved_nonzero_refused", t_request_reserved_nonzero_refused},
            {"request_refresh_page_index_nonzero_refused", t_request_refresh_page_index_nonzero_refused},
            {"request_unknown_operation_refused", t_request_unknown_operation_refused},
            {"request_list_page_index_zero_refused", t_request_list_page_index_zero_refused},
            {"request_list_page_index_above_three_refused", t_request_list_page_index_above_three_refused},
            {"request_page_two_without_token_refused", t_request_page_two_without_token_refused},
            {"request_page_two_token_1024_accepted", t_request_page_two_token_1024_accepted})
