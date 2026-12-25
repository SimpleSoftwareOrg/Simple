#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/piecerule/piecerule.h"

enum { START_DAY = 20000 };

typedef struct ruling {
    piecerule_piece piece;
    uint32_t today;
    piecerule_answer answer;
} ruling;

typedef struct limit_ruling {
    piecerule_limits limits;
    ruling expected;
} limit_ruling;

static void judged(ctest_t *test, const piecerule_limits *limits, const ruling *expected) {
    piecerule_answer answer = {PIECERULE_GOES_ON, PIECERULE_NO_REASON};
    CHECK(test, piecerule_judge(&expected->piece, limits, expected->today, &answer));
    CHECK_EQ_U64(test, answer.verdict, expected->answer.verdict);
    CHECK_EQ_U64(test, answer.reason, expected->answer.reason);
}

static void check_rulings(ctest_t *test, const piecerule_limits *limits, const ruling *rulings, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) judged(test, limits, &rulings[index]);
}

static void refused(ctest_t *test, piecerule_piece piece, uint32_t today) {
    piecerule_limits limits = piecerule_usual();
    piecerule_answer answer = {PIECERULE_SOON, PIECERULE_LARGE};
    CHECK(test, !piecerule_judge(&piece, &limits, today, &answer));
    CHECK_EQ_U64(test, answer.verdict, PIECERULE_SOON);
    CHECK_EQ_U64(test, answer.reason, PIECERULE_LARGE);
}

static void t_twelve_days_without_use_asks(ctest_t *test) {
    static const ruling rulings[] = {
        {{400, 100, START_DAY, UINT32_MAX}, START_DAY + 11, {PIECERULE_SOON, PIECERULE_NO_FIRST_USE}},
        {{400, 100, START_DAY, UINT32_MAX}, START_DAY + 12, {PIECERULE_STOP_AND_ASK, PIECERULE_NO_FIRST_USE}},
        {{400, 100, START_DAY, UINT32_MAX}, START_DAY + 13, {PIECERULE_STOP_AND_ASK, PIECERULE_NO_FIRST_USE}},
    };
    piecerule_limits limits = piecerule_usual();
    check_rulings(test, &limits, rulings, sizeof rulings / sizeof rulings[0]);
}

static void t_nine_days_without_use_are_soon(ctest_t *test) {
    static const ruling rulings[] = {
        {{400, 100, START_DAY, UINT32_MAX}, START_DAY, {PIECERULE_GOES_ON, PIECERULE_NO_REASON}},
        {{400, 100, START_DAY, UINT32_MAX}, START_DAY + 8, {PIECERULE_GOES_ON, PIECERULE_NO_REASON}},
        {{400, 100, START_DAY, UINT32_MAX}, START_DAY + 9, {PIECERULE_SOON, PIECERULE_NO_FIRST_USE}},
    };
    piecerule_limits limits = piecerule_usual();
    check_rulings(test, &limits, rulings, sizeof rulings / sizeof rulings[0]);
}

static void t_a_used_piece_is_still_stopped_by_its_size(ctest_t *test) {
    static const ruling rulings[] = {
        {{400, 601, START_DAY, START_DAY + 3}, START_DAY + 40, {PIECERULE_STOP_AND_ASK, PIECERULE_LARGE}},
        {{400, 600, START_DAY, START_DAY + 3}, START_DAY + 40, {PIECERULE_SOON, PIECERULE_LARGE}},
        {{400, 399, START_DAY, START_DAY + 3}, START_DAY + 40, {PIECERULE_GOES_ON, PIECERULE_NO_REASON}},
    };
    piecerule_limits limits = piecerule_usual();
    check_rulings(test, &limits, rulings, sizeof rulings / sizeof rulings[0]);
}

static void t_a_used_piece_is_not_judged_by_days(ctest_t *test) {
    static const ruling rulings[] = {
        {{400, 100, START_DAY, START_DAY}, START_DAY + 400, {PIECERULE_GOES_ON, PIECERULE_NO_REASON}},
        {{400, 100, START_DAY, START_DAY + 12}, START_DAY + 13, {PIECERULE_GOES_ON, PIECERULE_NO_REASON}},
    };
    piecerule_limits limits = piecerule_usual();
    check_rulings(test, &limits, rulings, sizeof rulings / sizeof rulings[0]);
}

static void t_one_and_a_half_times_the_agreed_size_is_the_border(ctest_t *test) {
    static const ruling rulings[] = {
        {{400, 399, START_DAY, UINT32_MAX}, START_DAY + 1, {PIECERULE_GOES_ON, PIECERULE_NO_REASON}},
        {{400, 400, START_DAY, UINT32_MAX}, START_DAY + 1, {PIECERULE_SOON, PIECERULE_LARGE}},
        {{400, 600, START_DAY, UINT32_MAX}, START_DAY + 1, {PIECERULE_SOON, PIECERULE_LARGE}},
        {{400, 601, START_DAY, UINT32_MAX}, START_DAY + 1, {PIECERULE_STOP_AND_ASK, PIECERULE_LARGE}},
        {{3, 4, START_DAY, UINT32_MAX}, START_DAY + 1, {PIECERULE_SOON, PIECERULE_LARGE}},
        {{3, 5, START_DAY, UINT32_MAX}, START_DAY + 1, {PIECERULE_STOP_AND_ASK, PIECERULE_LARGE}},
        {{1, 1, START_DAY, UINT32_MAX}, START_DAY + 1, {PIECERULE_SOON, PIECERULE_LARGE}},
        {{1, 2, START_DAY, UINT32_MAX}, START_DAY + 1, {PIECERULE_STOP_AND_ASK, PIECERULE_LARGE}},
    };
    piecerule_limits limits = piecerule_usual();
    check_rulings(test, &limits, rulings, sizeof rulings / sizeof rulings[0]);
}

static void t_no_agreed_size_means_no_start(ctest_t *test) {
    static const ruling rulings[] = {
        {{0, 0, UINT32_MAX, UINT32_MAX}, START_DAY, {PIECERULE_MAY_NOT_START, PIECERULE_NO_SIZE}},
        {{0, 900, START_DAY, UINT32_MAX}, START_DAY + 1, {PIECERULE_MAY_NOT_START, PIECERULE_NO_SIZE}},
        {{0, 900, START_DAY, START_DAY + 1}, START_DAY + 1, {PIECERULE_MAY_NOT_START, PIECERULE_NO_SIZE}},
        {{0, 0, START_DAY, UINT32_MAX}, START_DAY + 12, {PIECERULE_MAY_NOT_START, PIECERULE_NO_SIZE}},
        {{400, 0, UINT32_MAX, UINT32_MAX}, START_DAY, {PIECERULE_GOES_ON, PIECERULE_NO_REASON}},
        {{400, 400, UINT32_MAX, UINT32_MAX}, START_DAY, {PIECERULE_SOON, PIECERULE_LARGE}},
    };
    piecerule_limits limits = piecerule_usual();
    check_rulings(test, &limits, rulings, sizeof rulings / sizeof rulings[0]);
}

static void t_a_stop_beats_a_soon_and_the_days_are_named_first(ctest_t *test) {
    static const ruling rulings[] = {
        {{400, 601, START_DAY, UINT32_MAX}, START_DAY + 12, {PIECERULE_STOP_AND_ASK, PIECERULE_NO_FIRST_USE}},
        {{400, 601, START_DAY, UINT32_MAX}, START_DAY + 9, {PIECERULE_STOP_AND_ASK, PIECERULE_LARGE}},
        {{400, 400, START_DAY, UINT32_MAX}, START_DAY + 12, {PIECERULE_STOP_AND_ASK, PIECERULE_NO_FIRST_USE}},
        {{400, 400, START_DAY, UINT32_MAX}, START_DAY + 9, {PIECERULE_SOON, PIECERULE_NO_FIRST_USE}},
    };
    piecerule_limits limits = piecerule_usual();
    check_rulings(test, &limits, rulings, sizeof rulings / sizeof rulings[0]);
}

static void t_a_day_that_lies_in_the_future_is_refused(ctest_t *test) {
    static const ruling same_day = {{400, 1, START_DAY, START_DAY}, START_DAY, {PIECERULE_GOES_ON, PIECERULE_NO_REASON}};
    piecerule_limits limits = piecerule_usual();
    refused(test, (piecerule_piece){400, 1, START_DAY + 1, PIECERULE_NO_DAY}, START_DAY);
    refused(test, (piecerule_piece){400, 1, START_DAY, START_DAY + 1}, START_DAY);
    refused(test, (piecerule_piece){0, 1, START_DAY + 1, PIECERULE_NO_DAY}, START_DAY);
    judged(test, &limits, &same_day);
}

static void t_days_that_contradict_each_other_are_refused(ctest_t *test) {
    refused(test, (piecerule_piece){400, 1, START_DAY, START_DAY - 1}, START_DAY);
    refused(test, (piecerule_piece){400, 1, PIECERULE_NO_DAY, START_DAY - 1}, START_DAY);
    refused(test, (piecerule_piece){400, 1, START_DAY, PIECERULE_NO_DAY}, UINT32_MAX);
}

static void t_the_limits_are_input(ctest_t *test) {
    static const limit_ruling cases[] = {
        {{4, 3, 1200}, {{100, 120, 10, UINT32_MAX}, 12, {PIECERULE_SOON, PIECERULE_LARGE}}},
        {{4, 3, 1200}, {{100, 121, 10, UINT32_MAX}, 12, {PIECERULE_STOP_AND_ASK, PIECERULE_LARGE}}},
        {{4, 3, 1200}, {{100, 10, 10, UINT32_MAX}, 13, {PIECERULE_SOON, PIECERULE_NO_FIRST_USE}}},
        {{4, 3, 1200}, {{100, 10, 10, UINT32_MAX}, 14, {PIECERULE_STOP_AND_ASK, PIECERULE_NO_FIRST_USE}}},
        {{4, 9, 1500}, {{100, 10, 10, UINT32_MAX}, 14, {PIECERULE_STOP_AND_ASK, PIECERULE_NO_FIRST_USE}}},
        {{0, 0, 1500}, {{100, 10, 10, UINT32_MAX}, 10, {PIECERULE_STOP_AND_ASK, PIECERULE_NO_FIRST_USE}}},
        {{12, 9, 800}, {{100, 81, 10, 10}, 10, {PIECERULE_STOP_AND_ASK, PIECERULE_LARGE}}},
        {{12, 9, 0}, {{100, 0, 10, 10}, 10, {PIECERULE_GOES_ON, PIECERULE_NO_REASON}}},
        {{12, 9, 0}, {{100, 1, 10, 10}, 10, {PIECERULE_STOP_AND_ASK, PIECERULE_LARGE}}},
    };
    piecerule_limits usual = piecerule_usual();
    CHECK_EQ_U64(test, usual.stop_days, 12);
    CHECK_EQ_U64(test, usual.soon_days, 9);
    CHECK_EQ_U64(test, usual.stop_milli, 1500);
    for (uint32_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        judged(test, &cases[index].limits, &cases[index].expected);
    }
}

static void t_the_largest_figures_fit(ctest_t *test) {
    static const ruling rulings[] = {
        {{UINT32_MAX, UINT32_MAX, 0, 0}, UINT32_MAX - 1, {PIECERULE_SOON, PIECERULE_LARGE}},
        {{1, UINT32_MAX, 0, 0}, 5, {PIECERULE_STOP_AND_ASK, PIECERULE_LARGE}},
        {{UINT32_MAX, 1, 0, UINT32_MAX}, UINT32_MAX - 1, {PIECERULE_STOP_AND_ASK, PIECERULE_NO_FIRST_USE}},
        {{1, 4294968, 0, 0}, 5, {PIECERULE_STOP_AND_ASK, PIECERULE_LARGE}},
        {{2863312, 1, 0, 0}, 5, {PIECERULE_GOES_ON, PIECERULE_NO_REASON}},
    };
    static const ruling max_milli_case = {{UINT32_MAX, UINT32_MAX, 10, 10}, 10, {PIECERULE_SOON, PIECERULE_LARGE}};
    piecerule_limits usual = piecerule_usual();
    piecerule_limits max_milli = {12, 9, UINT32_MAX};
    check_rulings(test, &usual, rulings, sizeof rulings / sizeof rulings[0]);
    judged(test, &max_milli, &max_milli_case);
}

CTEST_SUITE("piecerule",
            {"twelve_days_without_use_asks", t_twelve_days_without_use_asks},
            {"nine_days_without_use_are_soon", t_nine_days_without_use_are_soon},
            {"a_used_piece_is_still_stopped_by_its_size", t_a_used_piece_is_still_stopped_by_its_size},
            {"a_used_piece_is_not_judged_by_days", t_a_used_piece_is_not_judged_by_days},
            {"one_and_a_half_times_the_agreed_size_is_the_border", t_one_and_a_half_times_the_agreed_size_is_the_border},
            {"no_agreed_size_means_no_start", t_no_agreed_size_means_no_start},
            {"a_stop_beats_a_soon_and_the_days_are_named_first", t_a_stop_beats_a_soon_and_the_days_are_named_first},
            {"a_day_that_lies_in_the_future_is_refused", t_a_day_that_lies_in_the_future_is_refused},
            {"days_that_contradict_each_other_are_refused", t_days_that_contradict_each_other_are_refused},
            {"the_limits_are_input", t_the_limits_are_input},
            {"the_largest_figures_fit", t_the_largest_figures_fit})
