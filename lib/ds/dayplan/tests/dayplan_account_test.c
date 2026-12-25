#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/dayplan/tests/dayplan_kit.h"

enum { NOW_MS = 1000, ELEVEN = 11 };

static void rows_are(ctest_t *test, const dayplan_question *question, const dayplan_row *rows, uint32_t count) {
    CHECK_EQ_U64(test, dayplan_kit_equal_rows(dayplan_kit_ask(question), rows, count), count);
}

static void t_an_empty_account_holds_the_work_until_its_reset(ctest_t *test) {
    const dayplan_work works[] = {dayplan_kit_work(1, 500, 300), dayplan_kit_work(1, 400, 0)};
    const dayplan_row rows[] = {{5000, 5500, 0, 1, DAYPLAN_ACCOUNT}, {1000, 1400, 1, 1, DAYPLAN_NOTHING}};
    const dayplan_question question = {works, 2, 1, NOW_MS, 299, 5000};
    rows_are(test, &question, rows, 2);
}

static void t_the_whole_need_must_be_there(ctest_t *test) {
    const dayplan_work works[] = {dayplan_kit_work(1, 500, 300), dayplan_kit_work(1, 400, 1)};
    const dayplan_row rows[] = {{1000, 1500, 0, 1, DAYPLAN_NOTHING}, {5000, 5400, 1, 1, DAYPLAN_ACCOUNT}};
    const dayplan_question question = {works, 2, 2, NOW_MS, 300, 5000};
    rows_are(test, &question, rows, 2);
}

static void t_all_runs_of_a_work_are_counted(ctest_t *test) {
    const dayplan_work work = dayplan_kit_work(3, 1000, 100);
    const dayplan_row enough = {1000, 4000, 0, 3, DAYPLAN_NOTHING};
    const dayplan_row held = {9000, 12000, 0, 3, DAYPLAN_ACCOUNT};
    dayplan_question question = {&work, 1, 1, NOW_MS, 300, 9000};
    rows_are(test, &question, &enough, 1);
    question.agent_left_ms = 299;
    rows_are(test, &question, &held, 1);
}

static void t_a_smaller_work_passes_one_that_waits(ctest_t *test) {
    const dayplan_work works[] = {dayplan_kit_work(2, 500, 300), dayplan_kit_work(1, 400, 300)};
    const dayplan_row rows[] = {{5000, 6000, 0, 2, DAYPLAN_ACCOUNT}, {1000, 1400, 1, 1, DAYPLAN_NOTHING}};
    const dayplan_question question = {works, 2, 2, NOW_MS, 400, 5000};
    rows_are(test, &question, rows, 2);
}

static void t_a_reset_that_is_now_limits_nothing(ctest_t *test) {
    const dayplan_work work = dayplan_kit_work(1, 500, 300);
    const dayplan_row free_row = {1000, 1500, 0, 1, DAYPLAN_NOTHING};
    const dayplan_row held = {1001, 1501, 0, 1, DAYPLAN_ACCOUNT};
    dayplan_question question = {&work, 1, 1, NOW_MS, 0, NOW_MS};
    rows_are(test, &question, &free_row, 1);
    question.reset_ms = NOW_MS + 1;
    rows_are(test, &question, &held, 1);
}

static void t_without_a_known_reset_there_is_no_time(ctest_t *test) {
    const dayplan_work works[] = {dayplan_kit_work(1, 500, 300), dayplan_kit_work(1, 400, 0)};
    const dayplan_row rows[] = {{DAYPLAN_NO_TIME, DAYPLAN_NO_TIME, 0, 1, DAYPLAN_ACCOUNT}, {1000, 1400, 1, 1, DAYPLAN_NOTHING}};
    const dayplan_question question = {works, 2, 1, NOW_MS, 0, DAYPLAN_NO_TIME};
    rows_are(test, &question, rows, 2);
}

static void t_the_account_is_asked_before_the_place(ctest_t *test) {
    const dayplan_work works[] = {dayplan_kit_running(1, DAYPLAN_NO_FORECAST, 0, 0), dayplan_kit_work(1, 500, 300)};
    const dayplan_row rows[] = {{DAYPLAN_NO_TIME, DAYPLAN_NO_TIME, 0, 1, DAYPLAN_NOTHING}, {DAYPLAN_NO_TIME, DAYPLAN_NO_TIME, 1, 1, DAYPLAN_ACCOUNT}};
    const dayplan_question question = {works, 2, 0, NOW_MS, 0, DAYPLAN_NO_TIME};
    rows_are(test, &question, rows, 2);
}

static void t_after_the_reset_only_a_place_is_missing(ctest_t *test) {
    const dayplan_work works[] = {dayplan_kit_work(1, 5000, 0), dayplan_kit_work(1, 500, 300)};
    const dayplan_row rows[] = {{1000, 6000, 0, 1, DAYPLAN_NOTHING}, {6000, 6500, 1, 1, DAYPLAN_MACHINE}};
    dayplan_question question = {works, 2, 1, NOW_MS, 0, 5000};
    rows_are(test, &question, rows, 2);
    question.agent_left_ms = 300;
    rows_are(test, &question, rows, 2);
}

static void t_a_later_work_may_hold_the_place_after_the_reset(ctest_t *test) {
    const dayplan_work works[] = {dayplan_kit_work(1, 1000, 300), dayplan_kit_work(1, 5000, 0)};
    const dayplan_row rows[] = {{6000, 7000, 0, 1, DAYPLAN_MACHINE}, {1000, 6000, 1, 1, DAYPLAN_NOTHING}};
    const dayplan_question question = {works, 2, 1, NOW_MS, 0, 5000};
    rows_are(test, &question, rows, 2);
}

static void t_works_behind_the_tenth_take_places_too(ctest_t *test) {
    static dayplan_work works[ELEVEN];
    static dayplan_row rows[DAYPLAN_ROWS];
    const dayplan_question question = {works, ELEVEN, 1, NOW_MS, 0, 1500};
    works[DAYPLAN_ROWS] = dayplan_kit_work(1, 900, 0);
    for (uint32_t index = 0; index < DAYPLAN_ROWS; index++) {
        works[index] = dayplan_kit_work(1, 100, 9);
        rows[index] = (dayplan_row){1900 + index * 100, 2000 + index * 100, index, 1, DAYPLAN_MACHINE};
    }
    rows_are(test, &question, rows, DAYPLAN_ROWS);
}

static void t_running_works_take_agent_time_first(ctest_t *test) {
    const dayplan_work works[] = {dayplan_kit_work(1, 500, 300), dayplan_kit_running(1, 1000, 200, 400)};
    const dayplan_row held[] = {{8000, 8500, 0, 1, DAYPLAN_ACCOUNT}, {600, 1600, 1, 1, DAYPLAN_NOTHING}};
    const dayplan_row enough[] = {{1000, 1500, 0, 1, DAYPLAN_NOTHING}, {600, 1600, 1, 1, DAYPLAN_NOTHING}};
    dayplan_question question = {works, 2, 1, NOW_MS, 499, 8000};
    rows_are(test, &question, held, 2);
    question.agent_left_ms = 500;
    rows_are(test, &question, enough, 2);
}

static void t_an_unknown_agent_time_uses_up_what_is_left(ctest_t *test) {
    const dayplan_work works[] = {dayplan_kit_work(1, 500, DAYPLAN_NO_FORECAST), dayplan_kit_work(1, 500, 1), dayplan_kit_work(1, 500, 0)};
    const dayplan_row rows[] = {
        {DAYPLAN_NO_TIME, DAYPLAN_NO_TIME, 0, 1, DAYPLAN_NOTHING},
        {9000, 9500, 1, 1, DAYPLAN_ACCOUNT},
        {1000, 1500, 2, 1, DAYPLAN_NOTHING},
    };
    const dayplan_question question = {works, 3, 3, NOW_MS, 100, 9000};
    rows_are(test, &question, rows, 3);
}

static void t_an_unknown_agent_time_needs_more_than_nothing(ctest_t *test) {
    const dayplan_work work = dayplan_kit_work(1, 500, DAYPLAN_NO_FORECAST);
    const dayplan_row row = {DAYPLAN_NO_TIME, DAYPLAN_NO_TIME, 0, 1, DAYPLAN_ACCOUNT};
    const dayplan_question question = {&work, 1, 1, NOW_MS, 0, 9000};
    rows_are(test, &question, &row, 1);
}

CTEST_SUITE("dayplan_account",
            {"an_empty_account_holds_the_work_until_its_reset", t_an_empty_account_holds_the_work_until_its_reset},
            {"the_whole_need_must_be_there", t_the_whole_need_must_be_there},
            {"all_runs_of_a_work_are_counted", t_all_runs_of_a_work_are_counted},
            {"a_smaller_work_passes_one_that_waits", t_a_smaller_work_passes_one_that_waits},
            {"a_reset_that_is_now_limits_nothing", t_a_reset_that_is_now_limits_nothing},
            {"without_a_known_reset_there_is_no_time", t_without_a_known_reset_there_is_no_time},
            {"the_account_is_asked_before_the_place", t_the_account_is_asked_before_the_place},
            {"after_the_reset_only_a_place_is_missing", t_after_the_reset_only_a_place_is_missing},
            {"a_later_work_may_hold_the_place_after_the_reset", t_a_later_work_may_hold_the_place_after_the_reset},
            {"works_behind_the_tenth_take_places_too", t_works_behind_the_tenth_take_places_too},
            {"running_works_take_agent_time_first", t_running_works_take_agent_time_first},
            {"an_unknown_agent_time_uses_up_what_is_left", t_an_unknown_agent_time_uses_up_what_is_left},
            {"an_unknown_agent_time_needs_more_than_nothing", t_an_unknown_agent_time_needs_more_than_nothing})
