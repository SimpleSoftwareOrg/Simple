#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/clock/catalog/clockwake.h"
#include "systems/outside/icash/icash_wait/icash_wait.h"

enum { NOW_S = 1800000000, BASE_S = 60, CAP_S = 900 };

static void t_the_larger_and_the_smaller_keep_a_data_time_only_when_both_are(ctest_t *test) {
    icash_wait soon = icash_wait_plain(5);
    icash_wait later = icash_wait_data(NOW_S + 9, NOW_S);
    icash_wait same = icash_wait_data(NOW_S + 5, NOW_S);
    CHECK_EQ_U64(test, icash_wait_larger(soon, later).seconds, 9);
    CHECK(test, icash_wait_larger(soon, later).data_time);
    CHECK_EQ_U64(test, icash_wait_smaller(soon, later).seconds, 5);
    CHECK(test, !icash_wait_smaller(soon, later).data_time);
    CHECK(test, !icash_wait_larger(soon, same).data_time);
    CHECK(test, icash_wait_smaller(same, same).data_time);
}

static void t_a_data_wait_is_zero_when_due_and_capped_far_off(ctest_t *test) {
    CHECK_EQ_U64(test, icash_wait_data(NOW_S, NOW_S).seconds, 0);
    CHECK(test, icash_wait_data(NOW_S - 1, NOW_S).data_time);
    CHECK_EQ_U64(test, icash_wait_data(NOW_S + 1, NOW_S).seconds, 1);
    CHECK_EQ_U64(test, icash_wait_data(NOW_S + 86400, NOW_S).seconds, CLOCKWAKE_DATA_MAX_S);
}

static void t_a_streak_doubles_the_base_up_to_the_cap(ctest_t *test) {
    CHECK_EQ_U64(test, icash_wait_doubled(BASE_S, 0, CAP_S), BASE_S);
    CHECK_EQ_U64(test, icash_wait_doubled(BASE_S, 1, CAP_S), BASE_S);
    CHECK_EQ_U64(test, icash_wait_doubled(BASE_S, 3, CAP_S), 4 * BASE_S);
    CHECK_EQ_U64(test, icash_wait_doubled(BASE_S, 5, CAP_S), CAP_S);
    CHECK_EQ_U64(test, icash_wait_doubled(1, 200, UINT32_MAX), 1u << (ICASH_WAIT_STREAK_MAX - 1));
    CHECK_EQ_U64(test, icash_wait_streak(0), 1);
    CHECK_EQ_U64(test, icash_wait_streak(ICASH_WAIT_STREAK_MAX), ICASH_WAIT_STREAK_MAX);
    CHECK_EQ_U64(test, icash_wait_streak(200), ICASH_WAIT_STREAK_MAX);
}

CTEST_SUITE("icash_wait",
            {"the_larger_and_the_smaller_keep_a_data_time_only_when_both_are",
             t_the_larger_and_the_smaller_keep_a_data_time_only_when_both_are},
            {"a_data_wait_is_zero_when_due_and_capped_far_off", t_a_data_wait_is_zero_when_due_and_capped_far_off},
            {"a_streak_doubles_the_base_up_to_the_cap", t_a_streak_doubles_the_base_up_to_the_cap})
