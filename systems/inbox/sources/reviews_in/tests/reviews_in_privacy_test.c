#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/cred/cred.h"
#include "systems/inbox/sources/reviews_in/tests/reviews_in_bench.h"

static bool no_sensitive_bytes_in_outputs(void) {
    static const char *const forbidden[] = {
        "FAKE_ACCESS_TOKEN_777",
        "FAKE_CLIENT_ID_888",
        "FAKE_CLIENT_SECRET_999",
        "FAKE_REFRESH_TOKEN_111",
        "Invented Reviewer Name",
        "https://avatar.example/photo",
        "PRIVATE_REVIEW_COMMENT_XYZ",
        "OWNER_REPLY_SECRET_ABC",
        "SENSITIVE_ERROR_DETAIL",
        "accounts/1/locations/2/reviews/rev-priv",
    };
    for (size_t index = 0; index < sizeof forbidden / sizeof forbidden[0]; index++) {
        if (!reviews_in_bench_all_outputs_lack(forbidden[index])) return false;
    }
    return true;
}

static bool run_first_list_and_401(const char *err_body) {
    if (!reviews_in_bench_tick(BENCH_BASE_TIME_S)) return false;
    if (!no_sensitive_bytes_in_outputs()) return false;
    if (!reviews_in_bench_go_from_want(0)) return false;
    if (!no_sensitive_bytes_in_outputs()) return false;
    if (!reviews_in_bench_answer_inline(401, err_body)) return false;
    return no_sensitive_bytes_in_outputs();
}

static bool run_refresh_cycle(const char *err_body) {
    if (!run_first_list_and_401(err_body)) return false;
    if (!reviews_in_bench_go_from_want(0)) return false;
    if (!no_sensitive_bytes_in_outputs()) return false;
    if (!reviews_in_bench_answer_refresh(200, 1, 0)) return false;
    if (!no_sensitive_bytes_in_outputs()) return false;
    if (!reviews_in_bench_go_from_want(0)) return false;
    return no_sensitive_bytes_in_outputs();
}

static void t_no_token_name_or_comment_in_any_emitted_event(ctest_t *test) {
    static const char body[] =
        "{\"reviews\":[{\"reviewId\":\"rev-priv\","
        "\"reviewer\":{\"displayName\":\"Invented Reviewer Name\","
        "\"profilePhotoUrl\":\"https://avatar.example/photo\",\"isAnonymous\":false},"
        "\"starRating\":\"FOUR\",\"comment\":\"PRIVATE_REVIEW_COMMENT_XYZ\","
        "\"createTime\":\"2026-01-31T20:00:00Z\",\"updateTime\":\"2026-02-01T08:00:00Z\","
        "\"reviewReply\":{\"comment\":\"OWNER_REPLY_SECRET_ABC\",\"updateTime\":\"2026-02-01T08:30:00Z\"},"
        "\"name\":\"accounts/1/locations/2/reviews/rev-priv\"}],"
        "\"nextPageToken\":\"SECRET_PAGE_TOKEN_456\"}";
    static const char err_body[] =
        "{\"error\":{\"code\":401,\"message\":\"SENSITIVE_ERROR_DETAIL\"}}";
    CHECK(test, reviews_in_bench_open());
    CHECK(test, reviews_in_bench_set_mark(1769900000, 0));
    CHECK(test, run_refresh_cycle(err_body));
    CHECK(test, reviews_in_bench_answer_blob(200, body, NULL));
    CHECK_EQ_U64(test, reviews_in_bench_count_kind(SOURCES_MESSAGE_READY), 1);
    CHECK(test, no_sensitive_bytes_in_outputs());
    CHECK(test, reviews_in_bench_refold());
}

CTEST_SUITE("reviews_in_privacy",
            {"no_token_name_or_comment_in_any_emitted_event",
             t_no_token_name_or_comment_in_any_emitted_event})
