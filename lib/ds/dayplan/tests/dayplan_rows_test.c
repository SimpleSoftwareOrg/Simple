#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/dayplan/tests/dayplan_kit.h"

enum { NOW_MS = 1000, THIRTEEN = 13, ELEVEN = 11, TOO_MANY = DAYPLAN_WORKS + 1, STRANGE = 9 };

static void rows_are(ctest_t *test, const dayplan_question *question, const dayplan_row *rows, uint32_t count) {
    CHECK_EQ_U64(test, dayplan_kit_equal_rows(dayplan_kit_ask(question), rows, count), count);
}

static void t_works_are_laid_one_after_the_other(ctest_t *test) {
    const dayplan_work works[] = {dayplan_kit_work(2, 1000, 0), dayplan_kit_work(1, 500, 0), dayplan_kit_work(1, 700, 0)};
    const dayplan_row one_place[] = {{1000, 3000, 0, 2, DAYPLAN_NOTHING}, {3000, 3500, 1, 1, DAYPLAN_MACHINE}, {3500, 4200, 2, 1, DAYPLAN_MACHINE}};
    const dayplan_row two_places[] = {{1000, 3000, 0, 2, DAYPLAN_NOTHING}, {1000, 1500, 1, 1, DAYPLAN_NOTHING}, {1500, 2200, 2, 1, DAYPLAN_MACHINE}};
    dayplan_question question = {.works = works, .count = 3, .free_places = 1, .now_ms = NOW_MS};
    rows_are(test, &question, one_place, 3);
    question.free_places = 2;
    rows_are(test, &question, two_places, 3);
}

static void t_ten_rows_at_most_and_the_first_ones_first(ctest_t *test) {
    static const uint64_t starts[DAYPLAN_ROWS] = {1000, 1000, 1000, 1100, 1200, 1300, 1500, 1700, 1900, 2200};
    static const uint64_t ends[DAYPLAN_ROWS] = {1100, 1200, 1300, 1500, 1700, 1900, 2200, 2500, 2800, 3200};
    static dayplan_work works[THIRTEEN];
    static dayplan_row rows[DAYPLAN_ROWS];
    const dayplan_question question = {.works = works, .count = THIRTEEN, .free_places = 3, .now_ms = NOW_MS};
    for (uint32_t index = 0; index < THIRTEEN; index++) works[index] = dayplan_kit_work(1, 100 * (index + 1), 0);
    for (uint32_t index = 0; index < DAYPLAN_ROWS; index++) {
        rows[index] = (dayplan_row){starts[index], ends[index], index, 1, index < 3 ? DAYPLAN_NOTHING : DAYPLAN_MACHINE};
    }
    rows_are(test, &question, rows, DAYPLAN_ROWS);
}

static void t_works_for_a_person_come_last(ctest_t *test) {
    const dayplan_work works[] = {dayplan_kit_person(1), dayplan_kit_work(1, 200, 0), dayplan_kit_person(3), dayplan_kit_work(1, 300, 0)};
    const dayplan_row rows[] = {
        {1000, 1200, 1, 1, DAYPLAN_NOTHING},
        {1000, 1300, 3, 1, DAYPLAN_NOTHING},
        {DAYPLAN_NO_TIME, DAYPLAN_NO_TIME, 0, 1, DAYPLAN_PERSON},
        {DAYPLAN_NO_TIME, DAYPLAN_NO_TIME, 2, 3, DAYPLAN_PERSON},
    };
    const dayplan_question question = {.works = works, .count = 4, .free_places = 2, .now_ms = NOW_MS};
    rows_are(test, &question, rows, 4);
}

static void t_the_tenth_row_may_be_for_a_person(ctest_t *test) {
    static dayplan_work works[ELEVEN];
    static dayplan_row rows[DAYPLAN_ROWS];
    const dayplan_question question = {.works = works, .count = ELEVEN, .free_places = 9, .now_ms = NOW_MS};
    works[0] = dayplan_kit_person(1);
    works[1] = dayplan_kit_person(1);
    for (uint32_t index = 2; index < ELEVEN; index++) {
        works[index] = dayplan_kit_work(1, 100, 0);
        rows[index - 2] = (dayplan_row){1000, 1100, index, 1, DAYPLAN_NOTHING};
    }
    rows[DAYPLAN_ROWS - 1] = (dayplan_row){DAYPLAN_NO_TIME, DAYPLAN_NO_TIME, 0, 1, DAYPLAN_PERSON};
    rows_are(test, &question, rows, DAYPLAN_ROWS);
}

static void t_a_work_without_a_forecast_has_no_time(ctest_t *test) {
    const dayplan_work work = dayplan_kit_work(3, DAYPLAN_NO_FORECAST, 0);
    const dayplan_row row = {DAYPLAN_NO_TIME, DAYPLAN_NO_TIME, 0, 3, DAYPLAN_NOTHING};
    const dayplan_question question = {.works = &work, .count = 1, .free_places = 1, .now_ms = NOW_MS};
    rows_are(test, &question, &row, 1);
}

static void t_it_keeps_its_place_for_the_whole_plan(ctest_t *test) {
    const dayplan_work works[] = {dayplan_kit_work(3, DAYPLAN_NO_FORECAST, 0), dayplan_kit_work(1, 500, 0), dayplan_kit_work(1, 700, 0)};
    const dayplan_row unknown = {DAYPLAN_NO_TIME, DAYPLAN_NO_TIME, 0, 3, DAYPLAN_NOTHING};
    const dayplan_row one_place[] = {unknown, {DAYPLAN_NO_TIME, DAYPLAN_NO_TIME, 1, 1, DAYPLAN_MACHINE}};
    const dayplan_row two_places[] = {unknown, {1000, 1500, 1, 1, DAYPLAN_NOTHING}, {1500, 2200, 2, 1, DAYPLAN_MACHINE}};
    dayplan_question question = {.works = works, .count = 2, .free_places = 1, .now_ms = NOW_MS};
    rows_are(test, &question, one_place, 2);
    question.count = 3;
    question.free_places = 2;
    rows_are(test, &question, two_places, 3);
}

static void t_a_running_work_gives_its_place_back(ctest_t *test) {
    const dayplan_work works[] = {dayplan_kit_work(1, 500, 0), dayplan_kit_running(2, 1000, 0, 400), dayplan_kit_work(1, 300, 0)};
    const dayplan_row rows[] = {{2600, 3100, 0, 1, DAYPLAN_MACHINE}, {600, 2600, 1, 2, DAYPLAN_NOTHING}, {3100, 3400, 2, 1, DAYPLAN_MACHINE}};
    const dayplan_question question = {.works = works, .count = 3, .now_ms = NOW_MS};
    rows_are(test, &question, rows, 3);
}

static void t_a_run_over_its_careful_time_has_no_time(ctest_t *test) {
    const dayplan_work works[] = {dayplan_kit_running(1, 1000, 0, 1000), dayplan_kit_running(1, 1000, 0, 999), dayplan_kit_work(1, 50, 0)};
    const dayplan_row rows[] = {
        {DAYPLAN_NO_TIME, DAYPLAN_NO_TIME, 0, 1, DAYPLAN_NOTHING},
        {1, 1001, 1, 1, DAYPLAN_NOTHING},
        {1001, 1051, 2, 1, DAYPLAN_MACHINE},
    };
    const dayplan_question question = {.works = works, .count = 3, .now_ms = NOW_MS};
    rows_are(test, &question, rows, 3);
}

static void t_a_run_older_than_the_clock_starts_at_zero(ctest_t *test) {
    const dayplan_work older = dayplan_kit_running(1, 5000, 0, 1500);
    const dayplan_work without_runs = dayplan_kit_running(0, 5000, 0, 1500);
    const dayplan_row older_row = {0, 4500, 0, 1, DAYPLAN_NOTHING};
    const dayplan_row without_runs_row = {DAYPLAN_NO_TIME, DAYPLAN_NO_TIME, 0, 0, DAYPLAN_NOTHING};
    dayplan_question question = {.works = &older, .count = 1, .now_ms = NOW_MS};
    rows_are(test, &question, &older_row, 1);
    question.works = &without_runs;
    rows_are(test, &question, &without_runs_row, 1);
}

static void t_a_work_without_runs_needs_nothing(ctest_t *test) {
    const dayplan_work works[] = {dayplan_kit_work(1, 100, 0), dayplan_kit_work(0, DAYPLAN_NO_FORECAST, DAYPLAN_NO_FORECAST), dayplan_kit_work(0, 5, 5)};
    const dayplan_row rows[] = {
        {DAYPLAN_NO_TIME, DAYPLAN_NO_TIME, 0, 1, DAYPLAN_MACHINE},
        {1000, 1000, 1, 0, DAYPLAN_NOTHING},
        {1000, 1000, 2, 0, DAYPLAN_NOTHING},
    };
    const dayplan_question question = {.works = works, .count = 3, .now_ms = NOW_MS, .reset_ms = 5000};
    rows_are(test, &question, rows, 3);
}

static void t_a_run_that_takes_no_time_takes_no_place(ctest_t *test) {
    const dayplan_work works[] = {dayplan_kit_work(1, 0, 0), dayplan_kit_work(1, 0, 0), dayplan_kit_work(1, 100, 0)};
    const dayplan_row rows[] = {{1000, 1000, 0, 1, DAYPLAN_NOTHING}, {1000, 1000, 1, 1, DAYPLAN_NOTHING}, {1000, 1100, 2, 1, DAYPLAN_NOTHING}};
    const dayplan_question question = {.works = works, .count = 3, .free_places = 1, .now_ms = NOW_MS};
    rows_are(test, &question, rows, 3);
}

static void t_no_work_gives_no_row(ctest_t *test) {
    static dayplan_work works[TOO_MANY];
    static dayplan_table table;
    static dayplan_answer answer;
    dayplan_question question = {.free_places = 1, .now_ms = NOW_MS};
    answer.count = 1;
    CHECK(test, dayplan_lay(&table, &question, &answer));
    CHECK_EQ_U64(test, answer.count, 0);
    question.works = works;
    question.count = TOO_MANY;
    answer.count = 1;
    CHECK(test, !dayplan_lay(&table, &question, &answer));
    CHECK_EQ_U64(test, answer.count, 0);
    question.count = DAYPLAN_WORKS;
    CHECK(test, dayplan_lay(&table, &question, &answer));
    CHECK_EQ_U64(test, answer.count, DAYPLAN_ROWS);
}

static void t_the_largest_values_have_no_time(ctest_t *test) {
    const dayplan_work works[] = {dayplan_kit_work(UINT32_MAX, UINT32_MAX - 1, 0), dayplan_kit_work(1, 5, 0)};
    const dayplan_row rows[] = {
        {DAYPLAN_NO_TIME, DAYPLAN_NO_TIME, 0, UINT32_MAX, DAYPLAN_NOTHING},
        {DAYPLAN_NO_TIME, DAYPLAN_NO_TIME, 1, 1, DAYPLAN_MACHINE},
    };
    const dayplan_question question = {.works = works, .count = 2, .free_places = 1, .now_ms = UINT64_MAX - 10};
    rows_are(test, &question, rows, 2);
}

static void t_the_largest_agent_time_is_counted(ctest_t *test) {
    const dayplan_work work = dayplan_kit_work(UINT32_MAX, 1, UINT32_MAX - 1);
    const dayplan_row row = {1000, 4294968295, 0, UINT32_MAX, DAYPLAN_NOTHING};
    const dayplan_row held = {5000, 4294972295, 0, UINT32_MAX, DAYPLAN_ACCOUNT};
    const uint64_t need_ms = (uint64_t)UINT32_MAX * (UINT32_MAX - 1);
    dayplan_question question = {&work, 1, UINT32_MAX, NOW_MS, need_ms, 5000};
    rows_are(test, &question, &row, 1);
    question.agent_left_ms = need_ms - 1;
    rows_are(test, &question, &held, 1);
}

static void t_an_unknown_state_waits(ctest_t *test) {
    const dayplan_work work = {.state = (dayplan_state)STRANGE, .runs_left = 1, .run_ms = 100};
    const dayplan_row row = {1000, 1100, 0, 1, DAYPLAN_NOTHING};
    const dayplan_question question = {.works = &work, .count = 1, .free_places = 1, .now_ms = NOW_MS};
    rows_are(test, &question, &row, 1);
}

CTEST_SUITE("dayplan_rows",
            {"works_are_laid_one_after_the_other", t_works_are_laid_one_after_the_other},
            {"ten_rows_at_most_and_the_first_ones_first", t_ten_rows_at_most_and_the_first_ones_first},
            {"works_for_a_person_come_last", t_works_for_a_person_come_last},
            {"the_tenth_row_may_be_for_a_person", t_the_tenth_row_may_be_for_a_person},
            {"a_work_without_a_forecast_has_no_time", t_a_work_without_a_forecast_has_no_time},
            {"it_keeps_its_place_for_the_whole_plan", t_it_keeps_its_place_for_the_whole_plan},
            {"a_running_work_gives_its_place_back", t_a_running_work_gives_its_place_back},
            {"a_run_over_its_careful_time_has_no_time", t_a_run_over_its_careful_time_has_no_time},
            {"a_run_older_than_the_clock_starts_at_zero", t_a_run_older_than_the_clock_starts_at_zero},
            {"a_work_without_runs_needs_nothing", t_a_work_without_runs_needs_nothing},
            {"a_run_that_takes_no_time_takes_no_place", t_a_run_that_takes_no_time_takes_no_place},
            {"no_work_gives_no_row", t_no_work_gives_no_row},
            {"the_largest_values_have_no_time", t_the_largest_values_have_no_time},
            {"the_largest_agent_time_is_counted", t_the_largest_agent_time_is_counted},
            {"an_unknown_state_waits", t_an_unknown_state_waits})
