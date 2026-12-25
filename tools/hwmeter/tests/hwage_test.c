#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/hwmeter/tests/hwfolder.h"

enum { TEST_STEP_MS = 600000, TEST_STEPS_A_DAY = 144, TEST_HOUR_MS = 3600000, TEST_DAY_MS = 86400000, TEST_DAYS_JUMPED = 730 };

static const int64_t test_midnight_ms = HWFOLDER_START_S * INT64_C(1000) - TEST_DAY_MS / 2;
static hwfolder_run test_run;
static char test_first[PORTS_KFS_NAME_MAX + 1u];

static void hwage_test_days(int64_t days) {
    for (int64_t step = 0; step < days * TEST_STEPS_A_DAY; step++) {
        hwfolder_add(&test_run, test_midnight_ms + step * TEST_STEP_MS, TEST_STEP_MS);
    }
    (void)hwkeep_flush(&test_run.keep);
}

static void hwage_test_eight_days(ctest_t *test) {
    hwfolder_begin(&test_run, hwfolder_open());
    hwage_test_days(8);
    CHECK_EQ_I64(test, hwfolder_count(HWNAME_SECONDS).files, 192);
    CHECK_EQ_I64(test, hwfolder_count(HWNAME_SECONDS).lines, 1152);
    CHECK_EQ_I64(test, hwfolder_count(HWNAME_MINUTES).files, 8);
    CHECK_EQ_I64(test, hwfolder_count(HWNAME_MINUTES).lines, 3456);
    CHECK_EQ_I64(test, hwfolder_count(HWNAME_MINUTES).lost, 0);
    hwfolder_first(HWNAME_SECONDS, test_first);
    CHECK_EQ_STR(test, test_first, "hw1s-20260101T000000000.csv");
}

static void hwage_test_fifteen_days(ctest_t *test) {
    hwfolder_begin(&test_run, hwfolder_open());
    hwage_test_days(15);
    CHECK_EQ_I64(test, hwfolder_count(HWNAME_SECONDS).files, 337);
    CHECK_EQ_I64(test, hwfolder_count(HWNAME_SECONDS).lines, 2022);
    CHECK_EQ_I64(test, hwfolder_count(HWNAME_MINUTES).files, 15);
    CHECK_EQ_I64(test, hwfolder_count(HWNAME_MINUTES).lines, 6480);
    CHECK_EQ_I64(test, hwfolder_count(HWNAME_MINUTES).lost, 0);
    hwfolder_first(HWNAME_SECONDS, test_first);
    CHECK_EQ_STR(test, test_first, "hw1s-20260101T230000000.csv");
}

static void hwage_test_other_days(ctest_t *test) {
    hwfolder_begin(&test_run, hwfolder_open());
    test_run.keep.days = (hwkeep_days){{3, 30}};
    hwage_test_days(15);
    CHECK_EQ_I64(test, hwfolder_count(HWNAME_SECONDS).files, 73);
    CHECK_EQ_I64(test, hwfolder_count(HWNAME_SECONDS).lines, 438);
    CHECK_EQ_I64(test, hwfolder_count(HWNAME_MINUTES).files, 15);
    CHECK_EQ_I64(test, hwfolder_count(HWNAME_MINUTES).lines, 6480);
    hwfolder_first(HWNAME_SECONDS, test_first);
    CHECK_EQ_STR(test, test_first, "hw1s-20260112T230000000.csv");
}

static void hwage_test_two_years(ctest_t *test) {
    hwfolder_begin(&test_run, hwfolder_open());
    for (int64_t day = 0; day < 735; day++) {
        hwfolder_add(&test_run, test_midnight_ms + day * TEST_DAY_MS, TEST_STEP_MS);
    }
    (void)hwkeep_flush(&test_run.keep);
    CHECK_EQ_I64(test, hwfolder_count(HWNAME_MINUTES).files, 732);
    hwfolder_first(HWNAME_MINUTES, test_first);
    CHECK_EQ_STR(test, test_first, "hw1m-20260104T000000000.csv");
    CHECK_EQ_I64(test, hwfolder_count(HWNAME_SECONDS).files, 15);
}

static void hwage_test_clock_jumps(ctest_t *test) {
    int64_t later_ms = test_midnight_ms + INT64_C(3) * TEST_DAY_MS + (int64_t)TEST_DAYS_JUMPED * TEST_DAY_MS;
    hwfolder_begin(&test_run, hwfolder_open());
    hwage_test_days(3);
    CHECK_EQ_I64(test, hwfolder_count(HWNAME_SECONDS).files, 72);
    hwfolder_add(&test_run, later_ms, TEST_STEP_MS);
    (void)hwkeep_flush(&test_run.keep);
    CHECK_EQ_I64(test, hwfolder_count(HWNAME_SECONDS).files, 72 + 1 - 2);
    CHECK_EQ_I64(test, hwfolder_count(HWNAME_MINUTES).files, 3 + 1 - 2);
    hwfolder_add(&test_run, later_ms + TEST_STEP_MS, TEST_STEP_MS);
    (void)hwkeep_flush(&test_run.keep);
    CHECK_EQ_I64(test, hwfolder_count(HWNAME_SECONDS).files, 71);
    hwfolder_add(&test_run, later_ms + TEST_HOUR_MS, TEST_STEP_MS);
    (void)hwkeep_flush(&test_run.keep);
    CHECK_EQ_I64(test, hwfolder_count(HWNAME_SECONDS).files, 71 + 1 - 2);
    hwfolder_add(&test_run, test_midnight_ms + INT64_C(3) * TEST_DAY_MS, TEST_STEP_MS);
    (void)hwkeep_flush(&test_run.keep);
    CHECK_EQ_I64(test, hwfolder_count(HWNAME_SECONDS).files, 71);
    CHECK_EQ_I64(test, hwfolder_count(HWNAME_MINUTES).lost, 0);
}

static void hwage_test_other_names(ctest_t *test) {
    static const char expired[] = "hw1s-20250601T100000000.csv";
    char name[sizeof expired];
    hwfolder_begin(&test_run, hwfolder_open());
    for (int number = 0; number < 10; number++) {
        (void)snprintf(name, sizeof name, "hw1s-0000010%dT100000000.csv", number);
        hwfolder_put(name, "other");
    }
    for (size_t place = 0; place < sizeof expired - 1u; place++) {
        memcpy(name, expired, sizeof expired);
        name[place] = 'x';
        hwfolder_put(name, "other");
    }
    hwfolder_put("hw1s-20250601T100000000.csv.gz", "other");
    hwfolder_put("hw1s-20250601T100000000.cs", "other");
    hwfolder_put(expired, "old");
    hwfolder_add(&test_run, test_midnight_ms, TEST_STEP_MS);
    (void)hwkeep_flush(&test_run.keep);
    CHECK(test, !hwfolder_has(expired));
    for (int number = 0; number < 10; number++) {
        (void)snprintf(name, sizeof name, "hw1s-0000010%dT100000000.csv", number);
        CHECK(test, hwfolder_has(name));
    }
    for (size_t place = 0; place < sizeof expired - 1u; place++) {
        memcpy(name, expired, sizeof expired);
        name[place] = 'x';
        CHECK(test, hwfolder_has(name));
    }
    CHECK(test, hwfolder_has("hw1s-20250601T100000000.csv.gz") && hwfolder_has("hw1s-20250601T100000000.cs"));
}

CTEST_SUITE(
    "hwage",
    {"eight_days", hwage_test_eight_days},
    {"fifteen_days", hwage_test_fifteen_days},
    {"other_days", hwage_test_other_days},
    {"two_years", hwage_test_two_years},
    {"clock_jumps", hwage_test_clock_jumps},
    {"other_names", hwage_test_other_names})
