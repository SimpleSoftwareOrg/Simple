#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/view/face/face_words.h"
#include "lib/view/rows/rows.h"

enum { WORDS_BASE_S = 7200, WORDS_TODAY = 20812, WORDS_SPRING = 20541, WORDS_AUTUMN = 20751, WORDS_HOUR = 3600 };

static face_words words_place;

static face_words *words_begin(void) {
    words_place = (face_words){.today = WORDS_TODAY, .base_offset_s = WORDS_BASE_S};
    return &words_place;
}

static bool words_are(core_str_t shown, const char *expected) {
    return core_str_eq(shown, core_str_from_cstr(expected));
}

static bool words_none(core_str_t shown) {
    return shown.ptr == NULL && shown.len == 0;
}

static void t_an_amount_has_comma_point_two_digits_and_a_hard_space(ctest_t *test) {
    face_words *words = words_begin();
    CHECK(test, words_are(face_words_money(words, 431050), "4,310.50\xC2\xA0\xE2\x82\xAC"));
    CHECK(test, words_are(face_words_money(words, 99999), "999.99\xC2\xA0\xE2\x82\xAC"));
    CHECK(test, words_are(face_words_money(words, 100000), "1,000.00\xC2\xA0\xE2\x82\xAC"));
    CHECK(test, words_are(face_words_money(words, 100000000), "1,000,000.00\xC2\xA0\xE2\x82\xAC"));
}

static void t_zero_cents_only_and_minus(ctest_t *test) {
    face_words *words = words_begin();
    CHECK(test, words_are(face_words_decimal(words, 1234567, 1), "123,456.7") && words_are(face_words_decimal(words, -5, 3), "\xE2\x88\x92" "0.005"));
    CHECK(test, face_words_decimal(words, 1, FACE_WORDS_DECIMALS_MOST + 1).ptr == NULL);
    CHECK(test, words_are(face_words_money(words, 0), "0.00\xC2\xA0\xE2\x82\xAC"));
    CHECK(test, words_are(face_words_money(words, 5), "0.05\xC2\xA0\xE2\x82\xAC"));
    CHECK(test, words_are(face_words_money(words, -5), "\xE2\x88\x92" "0.05\xC2\xA0\xE2\x82\xAC"));
    CHECK(test, words_are(face_words_money(words, -1200), "\xE2\x88\x92" "12.00\xC2\xA0\xE2\x82\xAC"));
}

static void t_the_largest_and_the_smallest_amount_fit(ctest_t *test) {
    face_words *words = words_begin();
    CHECK(test, words_are(face_words_money(words, INT64_MAX), "92,233,720,368,547,758.07\xC2\xA0\xE2\x82\xAC"));
    core_str_t least = face_words_money(words, INT64_MIN);
    CHECK(test, words_are(least, "\xE2\x88\x92" "92,233,720,368,547,758.08\xC2\xA0\xE2\x82\xAC"));
    CHECK_EQ_U64(test, least.len, 33);
}

static void t_a_number_is_grouped_by_three(ctest_t *test) {
    face_words *words = words_begin();
    CHECK(test, words_are(face_words_number(words, 0), "0"));
    CHECK(test, words_are(face_words_number(words, 999), "999"));
    CHECK(test, words_are(face_words_number(words, -4310), "\xE2\x88\x92" "4,310"));
    CHECK(test, words_are(face_words_number(words, INT64_MAX), "9,223,372,036,854,775,807"));
}

static void t_a_fact_has_its_plain_day_and_time(ctest_t *test) {
    face_words *words = words_begin();
    int64_t noon = (int64_t)WORDS_TODAY * 24 * WORDS_HOUR + (int64_t)12 * WORDS_HOUR;
    CHECK(test, words_are(face_words_plain(words, ROWS_COLUMN_DAY, WORDS_TODAY), "2026-12-25"));
    CHECK(test, words_are(face_words_plain(words, ROWS_COLUMN_MOMENT, noon), "2026-12-25T14:00"));
    CHECK(test, words_are(face_words_plain(words, ROWS_COLUMN_CLOCK, 1320), "22:00"));
    CHECK(test, words_none(face_words_plain(words, ROWS_COLUMN_MONEY, 5)));
    CHECK(test, words_none(face_words_plain(words, ROWS_COLUMN_DAY, -1)));
    CHECK(test, words_none(face_words_plain(words, ROWS_COLUMN_CLOCK, 1440)));
}

static void t_a_day_says_its_year_only_when_it_is_another_one(ctest_t *test) {
    face_words *words = words_begin();
    CHECK(test, words_are(face_words_day(words, WORDS_TODAY), "Fri 25 Dec"));
    CHECK(test, words_are(face_words_day(words, WORDS_TODAY + 1), "Sat 26 Dec"));
    CHECK(test, words_are(face_words_day(words, WORDS_TODAY + 6), "Thu 31 Dec"));
    CHECK(test, words_are(face_words_day(words, WORDS_TODAY + 7), "Fri 1 Jan 2027"));
    CHECK(test, words_are(face_words_day(words, WORDS_TODAY - 358), "Thu 1 Jan"));
    CHECK(test, words_are(face_words_day(words, WORDS_TODAY - 359), "Wed 31 Dec 2025"));
}

static void t_a_day_outside_1970_to_2199_has_no_words(ctest_t *test) {
    face_words *words = words_begin();
    CHECK(test, words_are(face_words_day(words, 0), "Thu 1 Jan 1970"));
    CHECK(test, words_are(face_words_day(words, 84005), "Tue 31 Dec 2199"));
    CHECK(test, words_none(face_words_day(words, -1)));
    CHECK(test, words_none(face_words_day(words, 84006)));
}

static void t_a_clock_has_two_digits_on_both_sides(ctest_t *test) {
    face_words *words = words_begin();
    CHECK(test, words_are(face_words_clock(words, 0), "00:00"));
    CHECK(test, words_are(face_words_clock(words, 545), "09:05"));
    CHECK(test, words_are(face_words_clock(words, 1439), "23:59"));
    CHECK(test, words_none(face_words_clock(words, 1440)));
    CHECK(test, words_none(face_words_clock(words, -1)));
}

static int64_t words_at(int32_t day, int32_t hour) {
    return eutime_local_to_utc(day, hour * WORDS_HOUR, WORDS_BASE_S);
}

static void t_a_moment_follows_both_changes_of_summer_time(ctest_t *test) {
    face_words *words = words_begin();
    int64_t spring = words_at(WORDS_SPRING, 2);
    int64_t autumn = words_at(WORDS_AUTUMN, 2);
    CHECK(test, words_are(face_words_moment(words, spring), "Sun 29 Mar, 02:00"));
    CHECK(test, words_are(face_words_moment(words, spring + WORDS_HOUR), "Sun 29 Mar, 04:00"));
    CHECK(test, words_are(face_words_moment(words, autumn), "Sun 25 Oct, 02:00"));
    CHECK(test, words_are(face_words_moment(words, autumn + WORDS_HOUR), "Sun 25 Oct, 03:00"));
    CHECK(test, words_are(face_words_moment(words, autumn + 2 * WORDS_HOUR), "Sun 25 Oct, 03:00"));
    CHECK(test, words_are(face_words_moment(words, autumn + 3 * WORDS_HOUR), "Sun 25 Oct, 04:00"));
}

static void t_a_moment_before_1970_or_after_2199_has_no_words(ctest_t *test) {
    face_words *words = words_begin();
    CHECK(test, words_are(face_words_moment(words, 0), "Thu 1 Jan 1970, 02:00"));
    CHECK(test, words_none(face_words_moment(words, -1)));
    CHECK(test, words_are(face_words_moment(words, (int64_t)84005 * 86400 - 1), "Tue 31 Dec 2199, 01:59"));
    CHECK(test, words_none(face_words_moment(words, (int64_t)84005 * 86400)));
}

static void t_a_plain_kind_is_written_for_a_machine(ctest_t *test) {
    face_words *words = words_begin();
    CHECK(test, words_are(face_words_told(words, ROWS_PLAIN_DAY, WORDS_TODAY), "2026-12-25"));
    CHECK(test, words_are(face_words_told(words, ROWS_PLAIN_CLOCK, 1200), "20:00"));
    CHECK(test, words_are(face_words_told(words, ROWS_PLAIN_MOMENT, words_at(WORDS_TODAY, 22)), "2026-12-25T22:00"));
}

static void t_the_kind_of_a_column_chooses_the_words(ctest_t *test) {
    face_words *words = words_begin();
    CHECK(test, words_are(face_words_told(words, ROWS_COLUMN_NUMBER, 1200), "1,200"));
    CHECK(test, words_are(face_words_told(words, ROWS_COLUMN_MONEY, 1200), "12.00\xC2\xA0\xE2\x82\xAC"));
    CHECK(test, words_are(face_words_told(words, ROWS_COLUMN_DAY, WORDS_TODAY), "Fri 25 Dec"));
    CHECK(test, words_are(face_words_told(words, ROWS_COLUMN_CLOCK, 1200), "20:00"));
    CHECK(test, words_are(face_words_told(words, ROWS_COLUMN_MOMENT, words_at(WORDS_TODAY, 22)), "Fri 25 Dec, 22:00"));
    CHECK(test, words_none(face_words_told(words, ROWS_COLUMN_WORDS, 1200)));
    CHECK(test, words_none(face_words_told(words, ROWS_COLUMN_LINK, 1200)));
    CHECK(test, words_none(face_words_told(NULL, ROWS_COLUMN_MONEY, 1200)));
}

CTEST_SUITE("face_words",
            {"an_amount_has_comma_point_two_digits_and_a_hard_space", t_an_amount_has_comma_point_two_digits_and_a_hard_space},
            {"zero_cents_only_and_minus", t_zero_cents_only_and_minus},
            {"the_largest_and_the_smallest_amount_fit", t_the_largest_and_the_smallest_amount_fit},
            {"a_number_is_grouped_by_three", t_a_number_is_grouped_by_three},
            {"a_fact_has_its_plain_day_and_time", t_a_fact_has_its_plain_day_and_time},
            {"a_day_says_its_year_only_when_it_is_another_one", t_a_day_says_its_year_only_when_it_is_another_one},
            {"a_day_outside_1970_to_2199_has_no_words", t_a_day_outside_1970_to_2199_has_no_words},
            {"a_clock_has_two_digits_on_both_sides", t_a_clock_has_two_digits_on_both_sides},
            {"a_moment_follows_both_changes_of_summer_time", t_a_moment_follows_both_changes_of_summer_time},
            {"a_moment_before_1970_or_after_2199_has_no_words", t_a_moment_before_1970_or_after_2199_has_no_words},
            {"the_kind_of_a_column_chooses_the_words", t_the_kind_of_a_column_chooses_the_words},
            {"a_plain_kind_is_written_for_a_machine", t_a_plain_kind_is_written_for_a_machine})
