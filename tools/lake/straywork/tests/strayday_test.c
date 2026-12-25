#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/lake/straywork/strayday.h"

enum { TEST_DAY = 20454 };

static const int64_t test_start = INT64_C(1767225600000);
static const char test_line[] = "day,20260101,1767311999000,86395000,2,1500,300000,5,strays\n";
static char test_storage[STRAYDAY_LINE_MAX];

static strayday strayday_test_day(void) {
    strayday day = strayday_begin(TEST_DAY);
    day.until_ms = test_start + 86399000;
    day.watched_ms = 86395000;
    strayday_add(&day, 2, 150, 30000);
    return day;
}

static const char *strayday_test_write(const strayday *day) {
    core_buf_t into;
    (void)core_buf_init(&into, test_storage, sizeof test_storage);
    return strayday_write(&into, day) ? test_storage : "";
}

static int64_t strayday_test_watched(int64_t from_ms, int64_t to_ms) {
    strayday day = strayday_begin(TEST_DAY);
    strayday_watch(&day, test_start + from_ms, test_start + to_ms);
    return day.watched_ms;
}

static void t_23_hours_are_the_border(ctest_t *test) {
    strayday day = strayday_begin(TEST_DAY);
    day.watched_ms = 82799999;
    CHECK_EQ_I64(test, strayday_judge(&day), STRAYDAY_NOT_WATCHED);
    strayday_add(&day, 1, 0, 0);
    CHECK_EQ_I64(test, strayday_judge(&day), STRAYDAY_NOT_WATCHED);
    day.watched_ms = 82800000;
    CHECK_EQ_I64(test, strayday_judge(&day), STRAYDAY_STRAYS);
    day.strays = 0;
    CHECK_EQ_I64(test, strayday_judge(&day), STRAYDAY_CLEAN);
}

static void t_a_gap_is_not_watched(ctest_t *test) {
    CHECK_EQ_I64(test, strayday_test_watched(1000, 2000), 1000);
    CHECK_EQ_I64(test, strayday_test_watched(1000, 11000), 10000);
    CHECK_EQ_I64(test, strayday_test_watched(1000, 11001), 0);
    CHECK_EQ_I64(test, strayday_test_watched(1000, 1000), 0);
    CHECK_EQ_I64(test, strayday_test_watched(1000, 500), 0);
}

static void t_a_clock_that_goes_back_counts_nothing_twice(ctest_t *test) {
    strayday day = strayday_begin(TEST_DAY);
    strayday_watch(&day, test_start, test_start + 5000);
    strayday_watch(&day, test_start + 3000, test_start + 4000);
    strayday_watch(&day, test_start + 4000, test_start + 6000);
    CHECK_EQ_I64(test, day.watched_ms, 6000);
    CHECK_EQ_I64(test, day.until_ms, test_start + 6000);
}

static void t_a_day_begins_at_midnight(ctest_t *test) {
    strayday day = strayday_begin(TEST_DAY + 1);
    strayday_watch(&day, test_start + 86399500, test_start + 86400500);
    CHECK_EQ_I64(test, day.watched_ms, 500);
    CHECK_EQ_I64(test, strayday_of(test_start), TEST_DAY);
    CHECK_EQ_I64(test, strayday_of(test_start - 1), TEST_DAY - 1);
    CHECK_EQ_I64(test, strayday_of(test_start + 86399999), TEST_DAY);
    CHECK_EQ_I64(test, strayday_of(-1), -1);
    CHECK_EQ_I64(test, strayday_of(INT64_MAX), -1);
}

static void t_the_line_of_a_day(ctest_t *test) {
    strayday day = strayday_test_day();
    strayday again = {0};
    CHECK_EQ_STR(test, strayday_test_write(&day), test_line);
    CHECK(test, strayday_read(core_str_from_cstr(test_line), &again));
    CHECK_EQ_I64(test, again.day, TEST_DAY);
    CHECK_EQ_STR(test, strayday_test_write(&again), test_line);
}

static void t_a_line_that_was_changed_is_refused(ctest_t *test) {
    static const char *const wrong[] = {
        "day,20260101,1767311999000,86395000,2,1500,300000,6,strays\n",
        "day,20260101,1767311999000,86395000,2,1500,300000,5,clean\n",
        "day,20260101,1767311999000,86395000,02,1500,300000,5,strays\n",
        "day,20260230,1767311999000,86395000,2,1500,300000,5,strays\n",
        "day,20260102,1767311999000,86395000,2,1500,300000,5,strays\n",
        "day,20260101,1767311999000,86400001,2,1500,300000,5,strays\n",
        "day,20260101,1767311999000,86395000,2,1501,300000,5,strays\n",
        "day,20260101,1767311999000,86395000,2,1500,300000,5,strays\nx",
        "dax,20260101,1767311999000,86395000,2,1500,300000,5,strays\n",
    };
    strayday day = {.day = 7};
    for (size_t index = 0; index < sizeof wrong / sizeof wrong[0]; index++) {
        CHECK(test, !strayday_read(core_str_from_cstr(wrong[index]), &day));
    }
    for (size_t length = 0; length + 1u < sizeof test_line; length++) {
        CHECK(test, !strayday_read((core_str_t){test_line, length}, &day));
    }
    CHECK_EQ_I64(test, day.day, 7);
}

static void t_the_share_has_borders(ctest_t *test) {
    static const struct {
        uint64_t strays;
        uint64_t all;
        const char *text;
    } rows[] = {
        {0, 0, ",0,0,0,not"},      {5, 0, ",50,0,1000,not"}, {5, 5, ",50,50,1000,not"},
        {9, 5, ",90,50,1000,not"}, {4, 5, ",40,50,800,not"}, {1, 3000, ",10,30000,0,not"},
    };
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        strayday day = strayday_begin(TEST_DAY);
        strayday_add(&day, 0, rows[index].strays, rows[index].all);
        CHECK(test, strstr(strayday_test_write(&day), rows[index].text) != NULL);
    }
}

static void t_great_figures_stop_at_an_end(ctest_t *test) {
    strayday day = strayday_begin(TEST_DAY);
    strayday again;
    strayday_add(&day, UINT64_MAX, UINT64_MAX, UINT64_MAX);
    strayday_add(&day, 1, 1, 1);
    CHECK_EQ_U64(test, day.all_ticks, UINT64_C(1) << 53);
    CHECK(test, strayday_read(core_str_from_cstr(strayday_test_write(&day)), &again));
    CHECK_EQ_U64(test, again.strays, UINT64_C(1) << 53);
}

CTEST_SUITE("strayday",
            {"23_hours_are_the_border", t_23_hours_are_the_border},
            {"a_gap_is_not_watched", t_a_gap_is_not_watched},
            {"a_clock_that_goes_back_counts_nothing_twice", t_a_clock_that_goes_back_counts_nothing_twice},
            {"a_day_begins_at_midnight", t_a_day_begins_at_midnight},
            {"the_line_of_a_day", t_the_line_of_a_day},
            {"a_line_that_was_changed_is_refused", t_a_line_that_was_changed_is_refused},
            {"the_share_has_borders", t_the_share_has_borders},
            {"great_figures_stop_at_an_end", t_great_figures_stop_at_an_end})
