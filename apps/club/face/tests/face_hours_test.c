#include "apps/club/face/face_hours.h"
#include "ctest/ctest.h"
#include "lib/view/words/words.h"

enum { HOUR_S = 3600 };

static void t_the_phases_of_a_day_start_at_these_hours(ctest_t *test) {
    CHECK_EQ_I64(test, FACE_HOURS_DAY_FROM, 12);
    CHECK_EQ_I64(test, FACE_HOURS_EVENING_FROM, 18);
    CHECK_EQ_I64(test, FACE_HOURS_NIGHT_FROM, 23);
    CHECK_EQ_I64(test, FACE_HOURS_CLOSE_FROM, 4);
    CHECK_EQ_I64(test, FACE_HOURS_MORNING_FROM, 7);
}

static void t_tonight_changes_at_seven(ctest_t *test) {
    CHECK_EQ_I64(test, FACE_HOURS_TONIGHT_CHANGES, 7);
}

static void t_the_day_rule_of_the_words_has_the_same_hours(ctest_t *test) {
    CHECK_EQ_I64(test, FACE_HOURS_TONIGHT_CHANGES * HOUR_S, WORDS_NIGHT_OVER_S);
    CHECK_EQ_I64(test, FACE_HOURS_EVENING_FROM * HOUR_S, WORDS_EVENING_FROM_S);
}

CTEST_SUITE("face_hours", {"the_phases_of_a_day_start_at_these_hours", t_the_phases_of_a_day_start_at_these_hours},
            {"tonight_changes_at_seven", t_tonight_changes_at_seven},
            {"the_day_rule_of_the_words_has_the_same_hours", t_the_day_rule_of_the_words_has_the_same_hours})
