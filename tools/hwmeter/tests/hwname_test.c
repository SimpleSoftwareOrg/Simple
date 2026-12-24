#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/hwmeter/hwname.h"

static char test_name[HWNAME_LENGTH + 1];

static core_str_t hwname_test_text(hwname_kind kind, int64_t at_ms) {
    core_buf_t into;
    (void)core_buf_init(&into, test_name, sizeof test_name);
    (void)hwname_write(&into, kind, at_ms);
    return core_buf_str(&into);
}

static void hwname_test_write(ctest_t *test) {
    (void)hwname_test_text(HWNAME_SECONDS, INT64_C(1767268800000));
    CHECK_EQ_STR(test, test_name, "hw1s-20260101T120000000.csv");
    (void)hwname_test_text(HWNAME_MINUTES, INT64_C(1709251199987));
    CHECK_EQ_STR(test, test_name, "hw1m-20240229T235959987.csv");
    (void)hwname_test_text(HWNAME_SECONDS, INT64_C(1767258245006));
    CHECK_EQ_STR(test, test_name, "hw1s-20260101T090405006.csv");
    CHECK_EQ_U64(test, hwname_test_text(HWNAME_SECONDS, -1).len, 0);
    CHECK_EQ_U64(test, hwname_test_text(HWNAME_SECONDS, INT64_MAX).len, 0);
    CHECK_EQ_U64(test, hwname_test_text(HWNAME_KINDS, 0).len, 0);
}

static void hwname_test_read(ctest_t *test) {
    static const int64_t times[] = {0, 1, INT64_C(1709251199987), INT64_C(1767268800000), INT64_C(1767258245006)};
    for (size_t index = 0; index < sizeof times / sizeof times[0]; index++) {
        int64_t at_ms = -1;
        CHECK(test, hwname_read(hwname_test_text(HWNAME_MINUTES, times[index]), HWNAME_MINUTES, &at_ms));
        CHECK_EQ_I64(test, at_ms, times[index]);
        CHECK(test, !hwname_read(core_str_from_cstr(test_name), HWNAME_SECONDS, &at_ms));
    }
}

static void hwname_test_refuse(ctest_t *test) {
    static const char *const wrong[] = {
        "",
        "hw1s-20260101T120000000.csv ",
        "hw1s-20260101T12000000.csv",
        "hw1s-20260001T120000000.csv",
        "hw1s-20261301T120000000.csv",
        "hw1s-20260132T120000000.csv",
        "hw1s-20250229T120000000.csv",
        "hw1s-20260101T240000000.csv",
        "hw1s-20260101T126000000.csv",
        "hw1s-20260101T120060000.csv",
        "hw1s-00000101T120000000.csv",
        "hw1s-20260101t120000000.csv",
    };
    int64_t at_ms = 7;
    for (size_t index = 0; index < sizeof wrong / sizeof wrong[0]; index++) {
        CHECK(test, !hwname_read(core_str_from_cstr(wrong[index]), HWNAME_SECONDS, &at_ms));
    }
    for (size_t place = 0; place < HWNAME_LENGTH; place++) {
        core_str_t name = hwname_test_text(HWNAME_SECONDS, INT64_C(1767268800000));
        test_name[place] = 'x';
        CHECK(test, !hwname_read(name, HWNAME_SECONDS, &at_ms));
    }
    CHECK_EQ_I64(test, at_ms, 7);
}

CTEST_SUITE("hwname", {"write", hwname_test_write}, {"read", hwname_test_read}, {"refuse", hwname_test_refuse})
