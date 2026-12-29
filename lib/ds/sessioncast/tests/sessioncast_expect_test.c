#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/sessioncast/tests/sessioncast_kit.h"

enum { LINES = SESSIONCAST_KIT_LINES, OTHER_LINES = 5000, NONE = 0 };

typedef struct wanted {
    uint32_t middle;
    sessioncast_from from;
    uint32_t runs;
} wanted;

static void answers(ctest_t *test, sessioncast_forecast forecast, wanted right) {
    CHECK_EQ_U64(test, forecast.middle, right.middle);
    CHECK_EQ_U64(test, forecast.from, right.from);
    CHECK_EQ_U64(test, forecast.runs, right.runs);
    CHECK(test, !forecast.raised);
}

static void t_a_run_of_three_known_ones_uses_their_middle(ctest_t *test) {
    sessioncast_kit_begin(8);
    CHECK(test, sessioncast_kit_run(OTHER_LINES, 1));
    CHECK(test, sessioncast_kit_run(LINES, 900));
    CHECK(test, sessioncast_kit_run(LINES, 100));
    CHECK(test, sessioncast_kit_run(LINES, 500));
    answers(test, sessioncast_kit_time(LINES), (wanted){500, SESSIONCAST_FROM_SIZE, 3});
}

static void t_two_runs_are_not_enough_and_the_wider_row_answers(ctest_t *test) {
    sessioncast_who other_model = sessioncast_kit_who(LINES);
    other_model.model++;
    sessioncast_kit_begin(16);
    CHECK(test, sessioncast_kit_run(LINES, 900));
    CHECK(test, sessioncast_kit_run(LINES, 800));
    answers(test, sessioncast_kit_time(LINES), (wanted){DEMAND_UNKNOWN, SESSIONCAST_FROM_NOTHING, NONE});
    (void)sessioncast_kit_add(other_model, sessioncast_kit_all(100), false);
    answers(test, sessioncast_kit_time(LINES), (wanted){800, SESSIONCAST_FROM_ROLE, 3});
    CHECK(test, sessioncast_kit_run(OTHER_LINES, 850));
    answers(test, sessioncast_kit_time(LINES), (wanted){850, SESSIONCAST_FROM_MODEL, 3});
    CHECK(test, sessioncast_kit_run(LINES, 700));
    answers(test, sessioncast_kit_time(LINES), (wanted){800, SESSIONCAST_FROM_SIZE, 3});
}

static void t_another_role_teaches_nothing(ctest_t *test) {
    sessioncast_who other = sessioncast_kit_who(LINES);
    other.role++;
    sessioncast_kit_begin(16);
    for (uint32_t index = 0; index < 5; index++) (void)sessioncast_kit_add(other, sessioncast_kit_all(70), false);
    answers(test, sessioncast_kit_time(LINES), (wanted){DEMAND_UNKNOWN, SESSIONCAST_FROM_NOTHING, NONE});
}

static uint32_t careful_after(ctest_t *test, uint32_t runs) {
    sessioncast_kit_begin(8);
    for (uint32_t index = 0; index < runs; index++) CHECK(test, sessioncast_kit_run(LINES, 10 * (1 + (index * 7) % runs)));
    return sessioncast_kit_time(LINES).careful;
}

static void t_the_careful_one_of_sixteen_is_the_third_largest(ctest_t *test) {
    CHECK_EQ_U64(test, careful_after(test, 16), 140);
    CHECK_EQ_U64(test, sessioncast_kit_time(LINES).middle, 80);
    CHECK_EQ_U64(test, sessioncast_kit_time(LINES).runs, 16);
}

static void t_fewer_runs_stay_nearer_to_the_largest(ctest_t *test) {
    CHECK_EQ_U64(test, careful_after(test, 3), 30);
    CHECK_EQ_U64(test, careful_after(test, 8), 80);
    CHECK_EQ_U64(test, careful_after(test, 9), 80);
    CHECK_EQ_U64(test, careful_after(test, 13), 120);
    CHECK_EQ_U64(test, careful_after(test, 15), 130);
}

static void t_only_the_last_sixteen_count(ctest_t *test) {
    sessioncast_kit_begin(8);
    for (uint32_t index = 0; index < 3; index++) CHECK(test, sessioncast_kit_run(LINES, 900));
    for (uint32_t index = 0; index < 13; index++) CHECK(test, sessioncast_kit_run(LINES, 100));
    CHECK_EQ_U64(test, sessioncast_kit_time(LINES).careful, 900);
    CHECK(test, sessioncast_kit_run(LINES, 100));
    CHECK_EQ_U64(test, sessioncast_kit_time(LINES).careful, 100);
    CHECK_EQ_U64(test, sessioncast_kit_time(LINES).runs, 16);
}

static uint32_t peak_after(ctest_t *test, uint32_t highest) {
    sessioncast_kit_begin(8);
    CHECK(test, sessioncast_kit_run(LINES, highest));
    for (uint32_t index = 0; index < 15; index++) CHECK(test, sessioncast_kit_run(LINES, 1));
    return sessioncast_kit_peak(LINES).careful;
}

static void t_the_peak_is_the_highest_and_a_quarter(ctest_t *test) {
    CHECK_EQ_U64(test, peak_after(test, 4000), 5000);
    CHECK_EQ_U64(test, sessioncast_kit_peak(LINES).middle, 1);
    CHECK_EQ_U64(test, peak_after(test, 4001), 5002);
    CHECK_EQ_U64(test, peak_after(test, DEMAND_LARGEST), DEMAND_LARGEST);
}

static void t_each_figure_has_its_own_source(ctest_t *test) {
    sessioncast_figures first = sessioncast_kit_only(SESSIONCAST_SPACE_KIB, 77);
    sessioncast_answer answer;
    sessioncast_kit_begin(8);
    for (uint32_t index = 0; index < 3; index++) {
        (void)sessioncast_kit_add(sessioncast_kit_who(LINES), sessioncast_kit_only(SESSIONCAST_REST_KIB, 40), false);
        (void)sessioncast_kit_add(sessioncast_kit_who(OTHER_LINES), sessioncast_kit_only(SESSIONCAST_WRITTEN_KIB, 50), false);
    }
    answer = sessioncast_kit_ask(sessioncast_kit_who(LINES), first);
    answers(test, answer.of[SESSIONCAST_REST_KIB], (wanted){40, SESSIONCAST_FROM_SIZE, 3});
    answers(test, answer.of[SESSIONCAST_WRITTEN_KIB], (wanted){50, SESSIONCAST_FROM_MODEL, 3});
    answers(test, answer.of[SESSIONCAST_SPACE_KIB], (wanted){77, SESSIONCAST_FROM_FIRST, NONE});
    answers(test, answer.of[SESSIONCAST_TIME_MS], (wanted){DEMAND_UNKNOWN, SESSIONCAST_FROM_NOTHING, NONE});
}

static void t_a_first_value_is_taken_as_it_is(ctest_t *test) {
    sessioncast_answer answer;
    sessioncast_kit_begin(8);
    answer = sessioncast_kit_ask(sessioncast_kit_who(LINES), sessioncast_kit_all(4000));
    for (uint32_t figure = 0; figure < SESSIONCAST_FIGURES; figure++) {
        answers(test, answer.of[figure], (wanted){4000, SESSIONCAST_FROM_FIRST, NONE});
        CHECK_EQ_U64(test, answer.of[figure].careful, 4000);
    }
}

static sessioncast_from from_between(ctest_t *test, uint32_t learned, uint32_t asked) {
    sessioncast_kit_begin(8);
    for (uint32_t index = 0; index < 3; index++) CHECK(test, sessioncast_kit_run(learned, 5));
    return sessioncast_kit_time(asked).from;
}

static void t_modules_have_four_sizes(ctest_t *test) {
    const uint32_t edges[] = {200, 600, 2000};
    CHECK_EQ_U64(test, from_between(test, 0, 200), SESSIONCAST_FROM_SIZE);
    CHECK_EQ_U64(test, from_between(test, 2001, DEMAND_LARGEST), SESSIONCAST_FROM_SIZE);
    for (uint32_t index = 0; index < 3; index++) {
        CHECK_EQ_U64(test, from_between(test, edges[index], edges[index] + 1), SESSIONCAST_FROM_MODEL);
        if (index > 0) CHECK_EQ_U64(test, from_between(test, edges[index - 1] + 1, edges[index]), SESSIONCAST_FROM_SIZE);
    }
}

static void t_an_unknown_size_uses_the_wider_rows(ctest_t *test) {
    CHECK_EQ_U64(test, from_between(test, DEMAND_UNKNOWN, DEMAND_UNKNOWN), SESSIONCAST_FROM_MODEL);
    CHECK_EQ_U64(test, sessioncast_kit_used_rows(), 2);
    CHECK_EQ_U64(test, from_between(test, DEMAND_UNKNOWN, OTHER_LINES), SESSIONCAST_FROM_MODEL);
    CHECK_EQ_U64(test, from_between(test, OTHER_LINES, DEMAND_UNKNOWN), SESSIONCAST_FROM_MODEL);
}

CTEST_SUITE("sessioncast_expect",
            {"a_run_of_three_known_ones_uses_their_middle", t_a_run_of_three_known_ones_uses_their_middle},
            {"two_runs_are_not_enough_and_the_wider_row_answers", t_two_runs_are_not_enough_and_the_wider_row_answers},
            {"another_role_teaches_nothing", t_another_role_teaches_nothing},
            {"the_careful_one_of_sixteen_is_the_third_largest", t_the_careful_one_of_sixteen_is_the_third_largest},
            {"fewer_runs_stay_nearer_to_the_largest", t_fewer_runs_stay_nearer_to_the_largest},
            {"only_the_last_sixteen_count", t_only_the_last_sixteen_count},
            {"the_peak_is_the_highest_and_a_quarter", t_the_peak_is_the_highest_and_a_quarter},
            {"each_figure_has_its_own_source", t_each_figure_has_its_own_source},
            {"a_first_value_is_taken_as_it_is", t_a_first_value_is_taken_as_it_is},
            {"modules_have_four_sizes", t_modules_have_four_sizes},
            {"an_unknown_size_uses_the_wider_rows", t_an_unknown_size_uses_the_wider_rows})
