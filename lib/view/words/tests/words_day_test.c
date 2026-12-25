#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/view/words/tests/kit.h"

static char day_place[WORDS_DAY_BYTES];

static const char *day_of(int64_t day) {
    size_t length = words_day_text(day, day_place, sizeof day_place);
    day_place[length < sizeof day_place ? length : sizeof day_place - 1u] = 0;
    return day_place;
}

static void t_a_day_is_written_with_its_weekday_and_month(ctest_t *test) {
    CHECK_EQ_STR(test, day_of(0), "Thu 1 Jan");
    CHECK_EQ_STR(test, day_of(20791), "Fri 4 Dec");
    CHECK_EQ_STR(test, day_of(20726), "Wed 30 Sep");
    CHECK_EQ_STR(test, day_of(WORDS_LAST_DAY), "Tue 31 Dec");
    CHECK_EQ_STR(test, day_of(-1), "Thu 1 Jan");
}

static void t_a_small_or_missing_place_gets_nothing(ctest_t *test) {
    CHECK_EQ_U64(test, words_day_text(0, NULL, sizeof day_place), 0);
    CHECK_EQ_U64(test, words_day_text(0, day_place, WORDS_DAY_BYTES - 1), 0);
}

static void t_today_and_tomorrow_have_their_own_words(ctest_t *test) {
    CHECK_EQ_STR(test, words_near_day(10, 10), "Today");
    CHECK_EQ_STR(test, words_near_day(11, 10), "Tomorrow");
    CHECK(test, words_near_day(12, 10) == NULL);
    CHECK(test, words_near_day(9, 10) == NULL);
    CHECK(test, words_near_day(INT64_MIN, INT64_MAX) == NULL);
}

enum { NEAR_BASE = 7200, NEAR_DAY = 20813, NEAR_SPRING = 20905, NEAR_AUTUMN = 20751, NEAR_HOUR = 3600 };

static int64_t near_at(int32_t day, int32_t hour, int32_t minute) {
    return eutime_local_to_utc(day, hour * NEAR_HOUR + minute * 60, NEAR_BASE);
}

static const char *near_of(int64_t start, int64_t now) {
    const char *words = words_near_span((words_span){start, start + 6 * NEAR_HOUR}, now, NEAR_BASE);
    return words == NULL ? "none" : words;
}

static void t_an_evening_of_the_shown_day_is_tonight(ctest_t *test) {
    int64_t noon = near_at(NEAR_DAY, 12, 0);
    CHECK_EQ_STR(test, near_of(near_at(NEAR_DAY, 22, 0), noon), "Tonight");
    CHECK_EQ_STR(test, near_of(near_at(NEAR_DAY, 18, 0), noon), "Tonight");
    CHECK_EQ_STR(test, near_of(near_at(NEAR_DAY, 17, 59), noon), "Today");
    CHECK_EQ_STR(test, near_of(near_at(NEAR_DAY + 1, 2, 0), noon), "Tonight");
    CHECK_EQ_STR(test, near_of(near_at(NEAR_DAY + 1, 22, 0), noon), "Tomorrow");
    CHECK_EQ_STR(test, near_of(near_at(NEAR_DAY + 2, 22, 0), noon), "none");
    CHECK_EQ_STR(test, near_of(near_at(NEAR_DAY - 1, 22, 0), noon), "none");
}

static void check_change_at_seven(ctest_t *test, int32_t day) {
    int64_t evening = near_at(day, 22, 0);
    CHECK_EQ_STR(test, near_of(evening, near_at(day, 6, 59)), "Tomorrow");
    CHECK_EQ_STR(test, near_of(evening, near_at(day, 7, 0)), "Tonight");
    CHECK_EQ_STR(test, near_of(evening, near_at(day + 1, 6, 59)), "Tonight");
    CHECK_EQ_STR(test, near_of(evening, near_at(day + 1, 7, 0)), "none");
    CHECK_EQ_I64(test, words_shown_day(near_at(day, 6, 59), NEAR_BASE), day - 1);
    CHECK_EQ_I64(test, words_shown_day(near_at(day, 7, 0), NEAR_BASE), day);
}

static void t_the_shown_day_changes_at_seven(ctest_t *test) {
    CHECK_EQ_STR(test, day_of(NEAR_DAY), "Sat 26 Dec");
    CHECK_EQ_STR(test, day_of(NEAR_SPRING), "Sun 28 Mar");
    CHECK_EQ_STR(test, day_of(NEAR_AUTUMN), "Sun 25 Oct");
    check_change_at_seven(test, NEAR_DAY);
    check_change_at_seven(test, NEAR_SPRING);
    check_change_at_seven(test, NEAR_AUTUMN);
}

static void t_a_start_belongs_to_a_day_by_the_same_border(ctest_t *test) {
    int64_t evening = near_at(NEAR_DAY, 18, 0);
    CHECK_EQ_STR(test, near_of(near_at(NEAR_DAY, 23, 59), evening), "Tonight");
    CHECK_EQ_STR(test, near_of(near_at(NEAR_DAY + 1, 0, 0), evening), "Tonight");
    CHECK_EQ_STR(test, near_of(near_at(NEAR_DAY + 1, 7, 0) - 1, evening), "Tonight");
    CHECK_EQ_STR(test, near_of(near_at(NEAR_DAY + 1, 7, 0), evening), "Tomorrow");
    CHECK_EQ_STR(test, near_of(near_at(NEAR_DAY + 1, 11, 59), evening), "Tomorrow");
    CHECK_EQ_STR(test, near_of(near_at(NEAR_DAY + 1, 11, 0), near_at(NEAR_DAY + 1, 7, 0)), "Today");
}

static void t_what_runs_is_of_the_shown_day_until_it_ends(ctest_t *test) {
    words_span night = {near_at(NEAR_DAY, 22, 0), near_at(NEAR_DAY + 1, 9, 0)};
    words_span day = {near_at(NEAR_DAY, 15, 0), near_at(NEAR_DAY + 1, 9, 0)};
    CHECK_EQ_STR(test, words_near_span(night, near_at(NEAR_DAY + 1, 7, 0), NEAR_BASE), "Tonight");
    CHECK_EQ_STR(test, words_near_span(night, night.end_utc - 1, NEAR_BASE), "Tonight");
    CHECK(test, words_near_span(night, night.end_utc, NEAR_BASE) == NULL);
    CHECK_EQ_STR(test, words_near_span(day, day.end_utc - 1, NEAR_BASE), "Today");
    CHECK_EQ_I64(test, words_span_day(night, night.start_utc, NEAR_BASE), NEAR_DAY);
    CHECK_EQ_I64(test, words_span_day(night, night.end_utc - 1, NEAR_BASE), NEAR_DAY + 1);
    CHECK_EQ_I64(test, words_span_day(night, night.end_utc, NEAR_BASE), NEAR_DAY);
}

static char long_place[WORDS_LONG_DAY_BYTES + 1];

static const char *long_of(int64_t day) {
    size_t length = words_long_day_text(day, long_place, WORDS_LONG_DAY_BYTES);
    long_place[length < sizeof long_place ? length : 0] = 0;
    return long_place;
}

static void t_a_long_day_has_whole_words(ctest_t *test) {
    CHECK_EQ_STR(test, long_of(NEAR_DAY), "Saturday 26 December");
    CHECK_EQ_STR(test, long_of(20726), "Wednesday 30 September");
    CHECK_EQ_U64(test, words_long_day_text(20726, long_place, WORDS_LONG_DAY_BYTES), 22);
    CHECK_EQ_U64(test, words_long_day_text(20726, long_place, 22), 0);
    CHECK_EQ_U64(test, words_long_day_text(0, NULL, WORDS_LONG_DAY_BYTES), 0);
}

CTEST_SUITE("words_day", {"a_day_is_written_with_its_weekday_and_month", t_a_day_is_written_with_its_weekday_and_month},
            {"a_small_or_missing_place_gets_nothing", t_a_small_or_missing_place_gets_nothing},
            {"today_and_tomorrow_have_their_own_words", t_today_and_tomorrow_have_their_own_words},
            {"an_evening_of_the_shown_day_is_tonight", t_an_evening_of_the_shown_day_is_tonight},
            {"the_shown_day_changes_at_seven", t_the_shown_day_changes_at_seven},
            {"a_start_belongs_to_a_day_by_the_same_border", t_a_start_belongs_to_a_day_by_the_same_border},
            {"what_runs_is_of_the_shown_day_until_it_ends", t_what_runs_is_of_the_shown_day_until_it_ends},
            {"a_long_day_has_whole_words", t_a_long_day_has_whole_words})
