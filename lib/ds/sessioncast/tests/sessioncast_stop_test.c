#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/sessioncast/tests/sessioncast_kit.h"

enum { LINES = SESSIONCAST_KIT_LINES, OTHER_LINES = 5000 };

static void add_runs(ctest_t *test, uint32_t lines, uint32_t value, uint32_t times) {
    for (uint32_t index = 0; index < times; index++) CHECK(test, sessioncast_kit_run(lines, value));
}

static void careful_is(ctest_t *test, uint32_t lines, uint32_t careful, bool raised) {
    sessioncast_forecast forecast = sessioncast_kit_time(lines);
    CHECK_EQ_U64(test, forecast.careful, careful);
    CHECK_EQ_U64(test, forecast.raised, raised);
}

static void t_a_stopped_run_never_lowers_the_answer(ctest_t *test) {
    sessioncast_answer before;
    sessioncast_answer after;
    sessioncast_kit_begin(8);
    add_runs(test, LINES, 9000, 1);
    add_runs(test, LINES, 5000, 15);
    before = sessioncast_kit_ask(sessioncast_kit_who(LINES), sessioncast_kit_all(1));
    for (uint32_t index = 0; index < 16; index++) CHECK(test, sessioncast_kit_stop(LINES, 20));
    after = sessioncast_kit_ask(sessioncast_kit_who(LINES), sessioncast_kit_all(1));
    for (uint32_t figure = 0; figure < SESSIONCAST_FIGURES; figure++) {
        CHECK_EQ_U64(test, after.of[figure].middle, before.of[figure].middle);
        CHECK_EQ_U64(test, after.of[figure].careful, before.of[figure].careful);
        CHECK_EQ_U64(test, after.of[figure].runs, before.of[figure].runs);
        CHECK(test, !after.of[figure].raised);
    }
    CHECK_EQ_U64(test, after.of[SESSIONCAST_PEAK_KIB].careful, 11250);
}

static void t_a_stopped_run_teaches_at_least_this_much(ctest_t *test) {
    sessioncast_kit_begin(8);
    add_runs(test, LINES, 5000, 3);
    CHECK(test, sessioncast_kit_stop(LINES, 8000));
    careful_is(test, LINES, 8000, true);
    CHECK_EQ_U64(test, sessioncast_kit_time(LINES).middle, 5000);
    CHECK_EQ_U64(test, sessioncast_kit_time(LINES).runs, 3);
    CHECK_EQ_U64(test, sessioncast_kit_peak(LINES).careful, 10000);
    CHECK(test, sessioncast_kit_stop(LINES, 7000));
    careful_is(test, LINES, 8000, true);
    CHECK(test, sessioncast_kit_stop(LINES, 8001));
    careful_is(test, LINES, 8001, true);
}

static void t_an_unknown_figure_of_a_stopped_run_teaches_nothing(ctest_t *test) {
    sessioncast_kit_begin(8);
    add_runs(test, LINES, 5000, 3);
    (void)sessioncast_kit_add(sessioncast_kit_who(LINES), sessioncast_kit_only(SESSIONCAST_PEAK_KIB, 8000), true);
    careful_is(test, LINES, 5000, false);
    CHECK_EQ_U64(test, sessioncast_kit_peak(LINES).careful, 10000);
    CHECK(test, sessioncast_kit_stop(LINES, 6000));
    (void)sessioncast_kit_add(sessioncast_kit_who(LINES), sessioncast_kit_only(SESSIONCAST_PEAK_KIB, 7000), true);
    careful_is(test, LINES, 6000, true);
}

static void t_a_stop_is_forgotten_after_sixteen_whole_runs(ctest_t *test) {
    sessioncast_kit_begin(8);
    CHECK(test, sessioncast_kit_stop(LINES, 8000));
    add_runs(test, LINES, 5000, 10);
    CHECK(test, sessioncast_kit_stop(LINES, 20));
    add_runs(test, LINES, 5000, 15);
    careful_is(test, LINES, 8000, true);
    add_runs(test, LINES, 5000, 1);
    careful_is(test, LINES, 5000, false);
}

static void t_a_stop_counts_before_the_first_whole_run(ctest_t *test) {
    sessioncast_answer answer;
    sessioncast_kit_begin(8);
    CHECK(test, sessioncast_kit_stop(LINES, 8000));
    careful_is(test, LINES, 8000, true);
    CHECK_EQ_U64(test, sessioncast_kit_time(LINES).middle, DEMAND_UNKNOWN);
    CHECK_EQ_U64(test, sessioncast_kit_time(LINES).from, SESSIONCAST_FROM_NOTHING);
    answer = sessioncast_kit_ask(sessioncast_kit_who(LINES), sessioncast_kit_all(8000));
    CHECK(test, !answer.of[SESSIONCAST_TIME_MS].raised);
    CHECK_EQ_U64(test, answer.of[SESSIONCAST_PEAK_KIB].careful, 10000);
}

static void t_a_stop_of_this_size_counts_when_the_wider_row_answers(ctest_t *test) {
    sessioncast_kit_begin(8);
    CHECK(test, sessioncast_kit_stop(LINES, 8000));
    add_runs(test, OTHER_LINES, 100, 16);
    CHECK_EQ_U64(test, sessioncast_kit_time(LINES).from, SESSIONCAST_FROM_MODEL);
    careful_is(test, LINES, 8000, true);
}

static void t_a_stop_of_another_size_does_not_touch_a_row_that_answers(ctest_t *test) {
    sessioncast_kit_begin(8);
    add_runs(test, LINES, 100, 3);
    CHECK(test, sessioncast_kit_stop(OTHER_LINES, 8000));
    careful_is(test, LINES, 100, false);
    careful_is(test, OTHER_LINES, 8000, true);
    CHECK_EQ_U64(test, sessioncast_kit_time(1).from, SESSIONCAST_FROM_MODEL);
    careful_is(test, 1, 8000, true);
}

static void t_a_stopped_run_pushes_out_no_row(ctest_t *test) {
    sessioncast_who other = sessioncast_kit_who(LINES);
    other.role++;
    sessioncast_kit_begin(3);
    add_runs(test, LINES, 100, 3);
    CHECK(test, !sessioncast_kit_add(other, sessioncast_kit_all(8000), true));
    CHECK_EQ_U64(test, sessioncast_kit_time(LINES).from, SESSIONCAST_FROM_SIZE);
    CHECK_EQ_U64(test, sessioncast_kit_time(OTHER_LINES).from, SESSIONCAST_FROM_MODEL);
    CHECK(test, sessioncast_kit_add(other, sessioncast_kit_all(8000), false));
}

CTEST_SUITE("sessioncast_stop",
            {"a_stopped_run_never_lowers_the_answer", t_a_stopped_run_never_lowers_the_answer},
            {"a_stopped_run_teaches_at_least_this_much", t_a_stopped_run_teaches_at_least_this_much},
            {"an_unknown_figure_of_a_stopped_run_teaches_nothing", t_an_unknown_figure_of_a_stopped_run_teaches_nothing},
            {"a_stop_is_forgotten_after_sixteen_whole_runs", t_a_stop_is_forgotten_after_sixteen_whole_runs},
            {"a_stop_counts_before_the_first_whole_run", t_a_stop_counts_before_the_first_whole_run},
            {"a_stop_of_this_size_counts_when_the_wider_row_answers", t_a_stop_of_this_size_counts_when_the_wider_row_answers},
            {"a_stop_of_another_size_does_not_touch_a_row_that_answers",
             t_a_stop_of_another_size_does_not_touch_a_row_that_answers},
            {"a_stopped_run_pushes_out_no_row", t_a_stopped_run_pushes_out_no_row})
