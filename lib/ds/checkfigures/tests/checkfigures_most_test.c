#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/checkfigures/checkfigures.h"

enum { MILLION = 1000000, FEW = 3000 };

static uint32_t most(uint32_t catches, uint32_t runs) {
    checkfigures_row row = {.runs = runs, .catches = catches};
    return checkfigures_most(&row);
}

static void t_a_hundred_quiet_runs_leave_three_percent(ctest_t *test) {
    CHECK_EQ_U64(test, most(0, 100), 30000);
    CHECK_EQ_U64(test, most(0, 300), 10000);
    CHECK_EQ_U64(test, most(0, 1000), 3000);
}

static void t_no_run_is_not_known(ctest_t *test) {
    CHECK_EQ_U64(test, most(0, 0), CHECKFIGURES_NOT_KNOWN);
    CHECK_EQ_U64(test, most(5, 0), CHECKFIGURES_NOT_KNOWN);
}

static void t_a_catch_raises_the_limit(ctest_t *test) {
    CHECK_EQ_U64(test, most(1, 600), 10000);
    CHECK_EQ_U64(test, most(4, 1100), 10000);
    CHECK_EQ_U64(test, most(100, 1000), 123000);
}

static void t_the_root_is_rounded_up(ctest_t *test) {
    CHECK_EQ_U64(test, most(2, 1000), 8000);
    CHECK_EQ_U64(test, most(5, 1000), 13000);
    for (uint64_t catches = 1; catches <= FEW; catches++) {
        uint64_t root = most(catches & UINT32_MAX, MILLION) - catches - 3u;
        CHECK(test, root * root >= 4u * catches && (root - 1u) * (root - 1u) < 4u * catches);
    }
}

static void t_a_known_limit_is_never_zero(ctest_t *test) {
    CHECK_EQ_U64(test, most(0, 7), 428572);
    CHECK_EQ_U64(test, most(0, 3 * MILLION), 1);
    CHECK_EQ_U64(test, most(0, 3 * MILLION + 1), 1);
    CHECK_EQ_U64(test, most(0, UINT32_MAX), 1);
}

static void t_a_limit_is_never_above_certain(ctest_t *test) {
    CHECK_EQ_U64(test, most(0, 1), CHECKFIGURES_CERTAIN);
    CHECK_EQ_U64(test, most(0, 3), CHECKFIGURES_CERTAIN);
    CHECK_EQ_U64(test, most(0, 4), 750000);
    CHECK_EQ_U64(test, most(UINT32_MAX, UINT32_MAX), CHECKFIGURES_CERTAIN);
    CHECK_EQ_U64(test, most(4 * MILLION, UINT32_MAX), 933);
    CHECK_EQ_U64(test, most(4000000000u, UINT32_MAX), 931353);
}

CTEST_SUITE("checkfigures_most",
            {"a_hundred_quiet_runs_leave_three_percent", t_a_hundred_quiet_runs_leave_three_percent},
            {"no_run_is_not_known", t_no_run_is_not_known},
            {"a_catch_raises_the_limit", t_a_catch_raises_the_limit},
            {"the_root_is_rounded_up", t_the_root_is_rounded_up},
            {"a_known_limit_is_never_zero", t_a_known_limit_is_never_zero},
            {"a_limit_is_never_above_certain", t_a_limit_is_never_above_certain})
