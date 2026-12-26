#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/measure/file/tests/measurekit.h"

enum { TEST_STEP_MS = 600000, TEST_HOURS_A_DAY = 24, TEST_DAYS_A_YEAR = 365 };

static measurekit_run run;

static void hours(int64_t first, int64_t count) {
    for (int64_t step = first * 6; step < (first + count) * 6; step++) {
        measurekit_second(&run, measurekit_noon() + step * TEST_STEP_MS);
    }
}

static void t_three_days_leave_48_hours(ctest_t *test) {
    ports_kfs_t folder = measurekit_folder();
    measurekit_open(&run, folder, measurekit_noon());
    hours(0, 3 * TEST_HOURS_A_DAY);
    measurefile_close(&run.file);
    CHECK_EQ_U64(test, measurekit_read(folder, 1).files, 49);
    CHECK_EQ_U64(test, measurekit_read(folder, 1).closed, 49);
    CHECK_EQ_U64(test, measurekit_read(folder, 1).wrong, 0);
    CHECK(test, !measurekit_has("m-20260102T100000-1.raw"));
    CHECK(test, measurekit_has("m-20260102T110000-1.raw"));
    CHECK(test, measurekit_has("m-20260104T110000-1.raw"));
}

static void t_a_clock_that_jumps_a_year_removes_two_files(ctest_t *test) {
    ports_kfs_t folder = measurekit_folder();
    int64_t later = (3 + TEST_DAYS_A_YEAR) * (int64_t)TEST_HOURS_A_DAY;
    measurekit_open(&run, folder, measurekit_noon());
    hours(0, TEST_HOURS_A_DAY);
    CHECK_EQ_U64(test, measurekit_removed(), 0);
    hours(later, 1);
    CHECK_EQ_U64(test, measurekit_removed(), 2);
    CHECK_EQ_U64(test, measurekit_names(), TEST_HOURS_A_DAY - 2 + 1);
    CHECK(test, !measurekit_has("m-20260101T130000-1.raw") && measurekit_has("m-20260101T140000-1.raw"));
    hours(later + 1, 1);
    CHECK_EQ_U64(test, measurekit_removed(), 4);
    hours(TEST_HOURS_A_DAY, 3);
    CHECK_EQ_U64(test, measurekit_removed(), 4);
}

static void t_a_limit_in_bytes_removes_the_oldest_earlier(ctest_t *test) {
    ports_kfs_t folder = measurekit_folder();
    measurefile_settings settings = measurekit_settings(folder);
    settings.bytes_most = 10000;
    measurekit_open(&run, folder, measurekit_noon());
    measurefile_open(&run.file, &settings, measurekit_noon());
    measurekit_put("m-20260101T100000-1.raw", "short");
    hours(0, TEST_HOURS_A_DAY);
    measurefile_close(&run.file);
    CHECK(test, !measurekit_has("m-20260101T100000-1.raw") && measurekit_has("m-20260102T110000-1.raw"));
    CHECK(test, measurekit_names() > 5u && measurekit_names() < 12u);
    CHECK_EQ_U64(test, measurekit_read(folder, 1).wrong, 0);
    settings.bytes_most = 0;
    measurefile_open(&run.file, &settings, measurekit_noon() + 2 * MEASUREKIT_DAY_MS);
    run.number = 0;
    for (int64_t step = 0; step < 20; step++) {
        measurekit_second(&run, measurekit_noon() + 2 * MEASUREKIT_DAY_MS + step * MEASUREKIT_HOUR_MS);
    }
    measurefile_close(&run.file);
    CHECK_EQ_U64(test, measurekit_names(), 1);
}

static void t_the_running_file_stays(ctest_t *test) {
    ports_kfs_t folder = measurekit_folder();
    measurefile_settings settings = measurekit_settings(folder);
    settings.bytes_most = 0;
    measurekit_put("m-20270101T100000-1.raw", "from a clock that was wrong");
    measurekit_open(&run, folder, measurekit_noon());
    measurefile_open(&run.file, &settings, measurekit_noon());
    hours(0, 1);
    measurefile_close(&run.file);
    CHECK_EQ_U64(test, measurekit_names(), 1);
    CHECK_EQ_U64(test, measurekit_read(folder, 2).closed, 1);
    CHECK(test, measurekit_balanced(&run, folder));
}

static void t_other_names_are_never_touched(ctest_t *test) {
    static const char old[] = "m-20250601T100000-1.raw";
    char name[sizeof old];
    ports_kfs_t folder = measurekit_folder();
    for (size_t place = 0; place < sizeof old - 1u; place++) {
        memcpy(name, old, sizeof old);
        name[place] = 'x';
        measurekit_put(name, "other");
    }
    measurekit_put("m-20250601T100000-1.raw.cut", "other");
    measurekit_put("m-20250601T100000-1.raw.poisoned", "other");
    measurekit_put("m-20250601T100000-01.raw", "other");
    measurekit_put("m-0", "other");
    measurekit_put("events.raw", "other");
    measurekit_remember();
    measurekit_put(old, "ours");
    measurekit_open(&run, folder, measurekit_noon());
    hours(0, 3 * TEST_HOURS_A_DAY);
    CHECK(test, !measurekit_has(old));
    CHECK(test, measurekit_unchanged());
    CHECK_EQ_U64(test, measurekit_read(folder, run.file.start).files, 49);
}

static void t_the_end_date_counts_without_room_too(ctest_t *test) {
    ports_kfs_t folder = measurekit_folder();
    measurekit_open(&run, folder, measurekit_noon());
    hours(0, 5);
    CHECK_EQ_U64(test, measurekit_names(), 5);
    measurekit_free(0);
    hours(5, 48);
    CHECK_EQ_U64(test, measurekit_names(), 1);
    CHECK_EQ_U64(test, measurekit_removed(), 4);
    hours(53, 1);
    measurefile_close(&run.file);
    CHECK_EQ_U64(test, measurekit_names(), 0);
}

CTEST_SUITE("measurefile_age",
            {"three_days_leave_48_hours", t_three_days_leave_48_hours},
            {"a_clock_that_jumps_a_year_removes_two_files", t_a_clock_that_jumps_a_year_removes_two_files},
            {"a_limit_in_bytes_removes_the_oldest_earlier", t_a_limit_in_bytes_removes_the_oldest_earlier},
            {"the_running_file_stays", t_the_running_file_stays},
            {"other_names_are_never_touched", t_other_names_are_never_touched},
            {"the_end_date_counts_without_room_too", t_the_end_date_counts_without_room_too})
