#include <stdint.h>

#include "ctest/ctest.h"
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

CTEST_SUITE("words_day", {"a_day_is_written_with_its_weekday_and_month", t_a_day_is_written_with_its_weekday_and_month},
            {"a_small_or_missing_place_gets_nothing", t_a_small_or_missing_place_gets_nothing},
            {"today_and_tomorrow_have_their_own_words", t_today_and_tomorrow_have_their_own_words})
