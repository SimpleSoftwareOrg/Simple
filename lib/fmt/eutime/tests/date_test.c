#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"

static const int32_t untouched = 777;

static bool is(eutime_date date, int32_t year, int32_t month, int32_t day) {
    return date.year == year && date.month == month && date.day == day;
}

static int32_t day_of(int32_t year, int32_t month, int32_t day) {
    int32_t found = untouched;
    return eutime_day_of_date((eutime_date){year, month, day}, &found) ? found : -untouched;
}

static bool refused(int32_t year, int32_t month, int32_t day) {
    int32_t found = untouched;
    return !eutime_day_of_date((eutime_date){year, month, day}, &found) && found == untouched;
}

static bool at(const eutime_stamp *stamp, int32_t hour, int32_t minute, int32_t second) {
    return stamp->hour == hour && stamp->minute == minute && stamp->second == second;
}

static bool reads(const char *text, eutime_stamp *stamp) {
    return eutime_stamp_read(core_str_from_cstr(text), stamp);
}

static void t_known_days_have_their_dates(ctest_t *t) {
    CHECK(t, is(eutime_date_of_day(0), 1970, 1, 1));
    CHECK(t, is(eutime_date_of_day(-1), 1969, 12, 31));
    CHECK(t, is(eutime_date_of_day(11016), 2000, 2, 29));
    CHECK(t, is(eutime_date_of_day(84005), 2199, 12, 31));
    CHECK(t, is(eutime_date_of_day(-719162), 1, 1, 1));
    CHECK(t, is(eutime_date_of_day(2932896), 9999, 12, 31));
}

static void t_days_beyond_the_years_give_the_nearest_date(ctest_t *t) {
    CHECK(t, is(eutime_date_of_day(-719163), 1, 1, 1));
    CHECK(t, is(eutime_date_of_day(INT32_MIN), 1, 1, 1));
    CHECK(t, is(eutime_date_of_day(2932897), 9999, 12, 31));
    CHECK(t, is(eutime_date_of_day(INT32_MAX), 9999, 12, 31));
}

static void t_every_day_goes_to_its_date_and_back(ctest_t *t) {
    eutime_date before = eutime_date_of_day(-719162);
    int32_t wrong = 0;
    for (int32_t day = -719161; day <= 2932896; day++) {
        eutime_date now = eutime_date_of_day(day);
        bool next = is(now, before.year, before.month, before.day + 1) || is(now, before.year, before.month + 1, 1) ||
                    (before.month == 12 && before.day == 31 && is(now, before.year + 1, 1, 1));
        if (!next || day_of(now.year, now.month, now.day) != day) {
            wrong++;
        }
        before = now;
    }
    CHECK_EQ_I64(t, wrong, 0);
}

static void t_what_is_no_date_is_refused(ctest_t *t) {
    CHECK(t, refused(0, 12, 31) && refused(10000, 1, 1) && refused(-1, 1, 1));
    CHECK(t, refused(2026, 0, 1) && refused(2026, 13, 1) && refused(2026, 1, 0) && refused(2026, 1, 32));
    CHECK(t, !eutime_day_of_date((eutime_date){2026, 1, 1}, NULL));
}

static void t_a_short_month_ends_early(ctest_t *t) {
    CHECK(t, refused(2026, 2, 29) && refused(1900, 2, 29) && refused(2026, 4, 31));
    CHECK_EQ_I64(t, day_of(2000, 2, 29), 11016);
    CHECK_EQ_I64(t, day_of(2200, 1, 1), 84006);
}

static void t_a_stamp_gives_its_numbers(ctest_t *t) {
    eutime_stamp stamp = {0};
    CHECK(t, reads("2026-12-30T22:14:05", &stamp));
    CHECK(t, is(stamp.date, 2026, 12, 30));
    CHECK(t, at(&stamp, 22, 14, 5));
    CHECK(t, reads("0000-99-00 99:98:97.5+02:00", &stamp));
    CHECK(t, is(stamp.date, 0, 99, 0));
    CHECK(t, at(&stamp, 99, 98, 97));
}

static void t_a_text_of_another_shape_is_no_stamp(ctest_t *t) {
    static const char *const others[] = {"", "2026-12-30", "2026-12-30T22:14:0", "2026/12-30T22:14:05", "2026-12/30T22:14:05", "2026-12-30T22.14:05",
                                         "2026-12-30T22:14.05", "x026-12-30T22:14:05", "2026-1x-30T22:14:05", "2026-12-3xT22:14:05",
                                         "2026-12-30Tx2:14:05", "2026-12-30T22:1x:05", "2026-12-30T22:14:x5"};
    eutime_stamp stamp;
    for (size_t index = 0; index < sizeof others / sizeof others[0]; index++) {
        CHECK_EQ_STR(t, reads(others[index], &stamp) ? others[index] : "", "");
    }
    CHECK(t, !eutime_stamp_read((core_str_t){NULL, 19}, &stamp));
    CHECK(t, !reads("2026-12-30T22:14:05", NULL));
}

CTEST_SUITE("eutime_date",
    {"known_days_have_their_dates", t_known_days_have_their_dates},
    {"days_beyond_the_years_give_the_nearest_date", t_days_beyond_the_years_give_the_nearest_date},
    {"every_day_goes_to_its_date_and_back", t_every_day_goes_to_its_date_and_back},
    {"what_is_no_date_is_refused", t_what_is_no_date_is_refused},
    {"a_short_month_ends_early", t_a_short_month_ends_early},
    {"a_stamp_gives_its_numbers", t_a_stamp_gives_its_numbers},
    {"a_text_of_another_shape_is_no_stamp", t_a_text_of_another_shape_is_no_stamp})
