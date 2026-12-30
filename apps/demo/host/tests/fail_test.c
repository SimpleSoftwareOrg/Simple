#include <stdint.h>

#include "apps/demo/host/tests/harm_kit.h"
#include "ctest/ctest.h"

enum { SHARES = 12, LEAST = 10, RUNS_ON_MS = 250 };

static void check(ctest_t *test, harm_share kind) {
    const steps_order order = {.harm = kind.order.harm, .runs_on_ms = RUNS_ON_MS, .after_exchange = HARM_AFTER_EXCHANGE, .files_before = HARM_FILES_BEFORE,
                               .from_its_opening = true};
    CHECK_EQ_STR(test, harm_over((harm_share){.order = order, .gives_way = kind.gives_way, .first = kind.first, .shares = SHARES, .least = LEAST}), "right");
}

static void check_fail(ctest_t *test, uint32_t first) {
    check(test, (harm_share){.order = {.harm = STEPS_FAIL}, .first = first});
}

static void check_back(ctest_t *test, uint32_t first) {
    check(test, (harm_share){.order = {.harm = STEPS_FAIL}, .gives_way = true, .first = first});
}

static void check_full(ctest_t *test, uint32_t first) {
    check(test, (harm_share){.order = {.harm = STEPS_FULL}, .first = first});
}

static void t_fail_00(ctest_t *test) { check_fail(test, 0); }
static void t_fail_01(ctest_t *test) { check_fail(test, 1); }
static void t_fail_02(ctest_t *test) { check_fail(test, 2); }
static void t_fail_03(ctest_t *test) { check_fail(test, 3); }
static void t_fail_04(ctest_t *test) { check_fail(test, 4); }
static void t_fail_05(ctest_t *test) { check_fail(test, 5); }
static void t_fail_06(ctest_t *test) { check_fail(test, 6); }
static void t_fail_07(ctest_t *test) { check_fail(test, 7); }
static void t_fail_08(ctest_t *test) { check_fail(test, 8); }
static void t_fail_09(ctest_t *test) { check_fail(test, 9); }
static void t_fail_10(ctest_t *test) { check_fail(test, 10); }
static void t_fail_11(ctest_t *test) { check_fail(test, 11); }
static void t_full_00(ctest_t *test) { check_full(test, 0); }
static void t_full_01(ctest_t *test) { check_full(test, 1); }
static void t_full_02(ctest_t *test) { check_full(test, 2); }
static void t_full_03(ctest_t *test) { check_full(test, 3); }
static void t_full_04(ctest_t *test) { check_full(test, 4); }
static void t_full_05(ctest_t *test) { check_full(test, 5); }
static void t_full_06(ctest_t *test) { check_full(test, 6); }
static void t_full_07(ctest_t *test) { check_full(test, 7); }
static void t_full_08(ctest_t *test) { check_full(test, 8); }
static void t_full_09(ctest_t *test) { check_full(test, 9); }
static void t_full_10(ctest_t *test) { check_full(test, 10); }
static void t_full_11(ctest_t *test) { check_full(test, 11); }
static void t_back_00(ctest_t *test) { check_back(test, 0); }
static void t_back_01(ctest_t *test) { check_back(test, 1); }
static void t_back_02(ctest_t *test) { check_back(test, 2); }
static void t_back_03(ctest_t *test) { check_back(test, 3); }
static void t_back_04(ctest_t *test) { check_back(test, 4); }
static void t_back_05(ctest_t *test) { check_back(test, 5); }
static void t_back_06(ctest_t *test) { check_back(test, 6); }
static void t_back_07(ctest_t *test) { check_back(test, 7); }
static void t_back_08(ctest_t *test) { check_back(test, 8); }
static void t_back_09(ctest_t *test) { check_back(test, 9); }
static void t_back_10(ctest_t *test) { check_back(test, 10); }
static void t_back_11(ctest_t *test) { check_back(test, 11); }

CTEST_SUITE("fail",
            {"back_00", t_back_00}, {"back_01", t_back_01}, {"back_02", t_back_02},
            {"back_03", t_back_03}, {"back_04", t_back_04}, {"back_05", t_back_05},
            {"back_06", t_back_06}, {"back_07", t_back_07}, {"back_08", t_back_08},
            {"back_09", t_back_09}, {"back_10", t_back_10}, {"back_11", t_back_11},
            {"fail_00", t_fail_00}, {"fail_01", t_fail_01}, {"fail_02", t_fail_02},
            {"fail_03", t_fail_03}, {"fail_04", t_fail_04}, {"fail_05", t_fail_05},
            {"fail_06", t_fail_06}, {"fail_07", t_fail_07}, {"fail_08", t_fail_08},
            {"fail_09", t_fail_09}, {"fail_10", t_fail_10}, {"fail_11", t_fail_11},
            {"full_00", t_full_00}, {"full_01", t_full_01}, {"full_02", t_full_02},
            {"full_03", t_full_03}, {"full_04", t_full_04}, {"full_05", t_full_05},
            {"full_06", t_full_06}, {"full_07", t_full_07}, {"full_08", t_full_08},
            {"full_09", t_full_09}, {"full_10", t_full_10}, {"full_11", t_full_11})
