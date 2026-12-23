#include <limits.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_missed/posting_missed.h"

static void t_missed_limits_are_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, POSTING_MISSED_DEFAULT_S, 21600u);
    CHECK_EQ_U64(test, POSTING_MISSED_MIN_S, 60u);
    CHECK_EQ_U64(test, POSTING_MISSED_MAX_S, 604800u);
}

static void t_missed_bad_stored_limit_means_default(ctest_t *test) {
    CHECK_EQ_U64(test, posting_missed_limit(0u), 21600u);
    CHECK_EQ_U64(test, posting_missed_limit(59u), 21600u);
    CHECK_EQ_U64(test, posting_missed_limit(60u), 60u);
    CHECK_EQ_U64(test, posting_missed_limit(604800u), 604800u);
    CHECK_EQ_U64(test, posting_missed_limit(604801u), 21600u);
    CHECK(test, !posting_missed_limit_valid(59u));
    CHECK(test, posting_missed_limit_valid(60u));
    CHECK(test, posting_missed_limit_valid(604800u));
    CHECK(test, !posting_missed_limit_valid(UINT32_MAX));
}

static void t_missed_exactly_the_limit_is_not_late(ctest_t *test) {
    CHECK(test, !posting_missed_is_late(1000, 1000, 60u));
    CHECK(test, !posting_missed_is_late(1000, 1060, 60u));
    CHECK(test, posting_missed_is_late(1000, 1061, 60u));
    CHECK(test, !posting_missed_is_late(1000, 22600, 0u));
    CHECK(test, posting_missed_is_late(1000, 22601, 0u));
}

static void t_missed_future_and_extreme_times_are_safe(ctest_t *test) {
    CHECK(test, !posting_missed_is_late(1000, 999, 60u));
    CHECK(test, !posting_missed_is_late(INT64_MAX, INT64_MIN, 60u));
    CHECK(test, posting_missed_is_late(INT64_MIN, INT64_MAX, 604800u));
}

static void t_missed_the_last_moment_is_not_late(ctest_t *test) {
    CHECK_EQ_I64(test, posting_missed_last(1000, 60u), 1060);
    CHECK_EQ_I64(test, posting_missed_last(1000, 0u), 22600);
    CHECK(test, !posting_missed_is_late(1000, posting_missed_last(1000, 60u), 60u));
    CHECK(test, posting_missed_is_late(1000, posting_missed_last(1000, 60u) + 1, 60u));
    CHECK_EQ_I64(test, posting_missed_last(INT64_MAX - 60, 60u), INT64_MAX);
    CHECK_EQ_I64(test, posting_missed_last(INT64_MAX - 59, 60u), INT64_MAX);
    CHECK_EQ_I64(test, posting_missed_last(INT64_MIN, 60u), INT64_MIN + 60);
}

CTEST_SUITE("posting_missed",
            {"limits_are_pinned", t_missed_limits_are_pinned},
            {"bad_stored_limit_means_default", t_missed_bad_stored_limit_means_default},
            {"exactly_the_limit_is_not_late", t_missed_exactly_the_limit_is_not_late},
            {"future_and_extreme_times_are_safe", t_missed_future_and_extreme_times_are_safe},
            {"the_last_moment_is_not_late", t_missed_the_last_moment_is_not_late})
