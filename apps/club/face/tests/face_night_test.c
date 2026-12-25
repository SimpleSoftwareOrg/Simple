#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/club/face/face_night.h"
#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"

typedef struct night_case {
    int64_t now_utc;
    const char *shown;
} night_case;

static int32_t day_of(const char *text) {
    int32_t day = -1;
    if (!eutime_day_from_text(core_str_from_cstr(text), &day)) {
        return -1;
    }
    return day;
}

static void check_cases(ctest_t *test, const night_case *cases, size_t count) {
    for (size_t index = 0; index < count; index++) {
        CHECK_EQ_I64(test, face_night_shown(cases[index].now_utc), day_of(cases[index].shown));
        CHECK_EQ_I64(test, face_night_last(cases[index].now_utc), day_of(cases[index].shown) - 1);
    }
}

static void t_tonight_changes_at_seven_in_the_morning(ctest_t *test) {
    static const night_case cases[] = {{1800045000, "2027-01-15"}, {1800075599, "2027-01-15"},
                                       {1800075600, "2027-01-16"}, {1800007199, "2027-01-15"}};
    check_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_midnight_does_not_change_tonight(ctest_t *test) {
    static const night_case cases[] = {{1800050399, "2027-01-15"}, {1799964000, "2027-01-14"}};
    check_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_the_spring_change_of_summer_time_keeps_seven_local(ctest_t *test) {
    static const night_case cases[] = {{1806195599, "2027-03-27"}, {1806195600, "2027-03-27"},
                                       {1806206399, "2027-03-27"}, {1806206400, "2027-03-28"}};
    check_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_the_autumn_change_of_summer_time_keeps_seven_local(ctest_t *test) {
    static const night_case cases[] = {{1824944400, "2027-10-30"}, {1824958799, "2027-10-30"},
                                       {1824958800, "2027-10-31"}};
    check_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_new_year(ctest_t *test) {
    static const night_case cases[] = {{1798754399, "2026-12-31"}, {1798754400, "2026-12-31"},
                                       {1798779599, "2026-12-31"}, {1798779600, "2027-01-01"}};
    check_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_times_outside_the_calendar_stay_inside_it(ctest_t *test) {
    CHECK_EQ_I64(test, face_night_shown(INT64_MIN), 0);
    CHECK_EQ_I64(test, face_night_shown(-1), 0);
    CHECK_EQ_I64(test, face_night_last(0), 0);
    CHECK_EQ_I64(test, face_night_shown(INT64_MAX), 84004);
}

CTEST_SUITE("face_night", {"tonight_changes_at_seven_in_the_morning", t_tonight_changes_at_seven_in_the_morning},
            {"midnight_does_not_change_tonight", t_midnight_does_not_change_tonight},
            {"the_spring_change_of_summer_time_keeps_seven_local", t_the_spring_change_of_summer_time_keeps_seven_local},
            {"the_autumn_change_of_summer_time_keeps_seven_local", t_the_autumn_change_of_summer_time_keeps_seven_local},
            {"new_year", t_new_year},
            {"times_outside_the_calendar_stay_inside_it", t_times_outside_the_calendar_stay_inside_it})
