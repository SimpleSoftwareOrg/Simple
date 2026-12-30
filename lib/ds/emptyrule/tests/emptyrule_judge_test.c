#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/emptyrule/emptyrule.h"
#include "lib/ds/emptyrule/tests/emptyrule_kit.h"

enum { HOUR = EMPTYRULE_KIT_HOUR_MS };

typedef struct expected {
    emptyrule_verdict verdict;
    uint64_t needed_ppm;
    uint64_t fits_ppm;
    uint32_t guessed;
} expected;

static const emptyrule_time g_never = {false, 0};
static const emptyrule_need g_large[] = {{true, 400000}};
static const emptyrule_need g_small[] = {{true, 100}};
static const emptyrule_need g_least[] = {{true, 1}};

static void check_time(ctest_t *test, emptyrule_time time, emptyrule_time wanted) {
    CHECK_EQ_U64(test, time.known, wanted.known);
    CHECK_EQ_I64(test, time.at_ms, wanted.at_ms);
}

static void check_ends(ctest_t *test, const emptyrule_question *question, const emptyrule_answer *answer) {
    bool warns = answer->verdict == EMPTYRULE_MAY_BE_EMPTY || answer->verdict == EMPTYRULE_WILL_BE_EMPTY;
    emptyrule_time now = {true, question->now_ms};
    emptyrule_time early = answer->fits_ppm == 0 ? now : question->limit.early_end;
    emptyrule_time late = answer->fits_ppm == 0 ? now : question->limit.late_end;
    check_time(test, answer->early_end, warns ? early : g_never);
    check_time(test, answer->late_end, warns ? late : g_never);
}

static emptyrule_answer check(ctest_t *test, const emptyrule_question *question, expected wanted) {
    emptyrule_answer answer = emptyrule_judge(question);
    CHECK_EQ_U64(test, answer.verdict, wanted.verdict);
    CHECK_EQ_U64(test, answer.needed_ppm, wanted.needed_ppm);
    CHECK_EQ_U64(test, answer.fits_ppm, wanted.fits_ppm);
    CHECK_EQ_U64(test, answer.guessed, wanted.guessed);
    check_ends(test, question, &answer);
    if (answer.verdict != EMPTYRULE_CANNOT_TELL) check_time(test, answer.reset, question->limit.reset);
    return answer;
}

static void check_reset(ctest_t *test, emptyrule_time reset, emptyrule_verdict verdict) {
    emptyrule_question question = emptyrule_kit_question(g_large, 1);
    question.limit.reset = reset;
    check(test, &question, (expected){verdict, 400000, verdict == EMPTYRULE_ENOUGH ? 400000 : 300000, 0});
}

static void t_the_limit_comes_back_before_it_is_missed(ctest_t *test) {
    check_reset(test, emptyrule_kit_after(3 * HOUR), EMPTYRULE_ENOUGH);
    check_reset(test, emptyrule_kit_after(4 * HOUR), EMPTYRULE_ENOUGH);
    check_reset(test, emptyrule_kit_after(4 * HOUR + 1), EMPTYRULE_MAY_BE_EMPTY);
    check_reset(test, emptyrule_kit_after(6 * HOUR), EMPTYRULE_MAY_BE_EMPTY);
    check_reset(test, emptyrule_kit_after(6 * HOUR + 1), EMPTYRULE_WILL_BE_EMPTY);
}

static void check_no_answer(ctest_t *test, const emptyrule_question *question, uint64_t needed_ppm) {
    emptyrule_answer answer = check(test, question, (expected){EMPTYRULE_CANNOT_TELL, needed_ppm, 0, 0});
    bool ahead = question->limit.reset.known && question->limit.reset.at_ms > question->now_ms;
    check_time(test, answer.reset, ahead ? question->limit.reset : g_never);
}

static void t_a_stale_forecast_is_never_enough(ctest_t *test) {
    emptyrule_question large = emptyrule_kit_question(g_large, 1);
    emptyrule_question small = emptyrule_kit_question(g_small, 1);
    emptyrule_question none = emptyrule_kit_question(NULL, 0);
    large.limit.stale = true;
    small.limit.stale = true;
    none.limit.stale = true;
    check_no_answer(test, &large, 400000);
    check_no_answer(test, &small, 100);
    check_no_answer(test, &none, 0);
}

static void t_an_unknown_reset_is_never_enough(ctest_t *test) {
    emptyrule_question question = emptyrule_kit_question(g_small, 1);
    question.limit.reset = emptyrule_kit_after(0);
    check_no_answer(test, &question, 100);
    question.limit.reset = emptyrule_kit_after(-1);
    check_no_answer(test, &question, 100);
    question.limit.reset = emptyrule_kit_after(10 * HOUR);
    question.limit.reset.known = false;
    check_no_answer(test, &question, 100);
    question.count = 0;
    check_no_answer(test, &question, 0);
    question.needs = g_large;
    question.count = 1;
    question.limit.used_ppm = 1000000;
    check_no_answer(test, &question, 400000);
    check_reset(test, emptyrule_kit_after(1), EMPTYRULE_ENOUGH);
}

static void t_an_unknown_use_is_never_enough(ctest_t *test) {
    emptyrule_question large = emptyrule_kit_question(g_large, 1);
    emptyrule_question none = emptyrule_kit_question(NULL, 0);
    emptyrule_question refused = emptyrule_kit_question(g_least, 1);
    large.limit.used_known = false;
    large.limit.used_ppm = 0;
    none.limit = large.limit;
    refused.limit = large.limit;
    refused.limit.empty = true;
    refused.limit.early_end = g_never;
    refused.limit.late_end = g_never;
    check_no_answer(test, &large, 400000);
    check_no_answer(test, &none, 0);
    check(test, &refused, (expected){EMPTYRULE_WILL_BE_EMPTY, 1, 0, 0});
}

static void t_work_that_fits_exactly_is_enough(ctest_t *test) {
    static const emptyrule_need fits[] = {{true, 100000}, {true, 200000}};
    static const emptyrule_need above[] = {{true, 100000}, {true, 200001}};
    emptyrule_question question = emptyrule_kit_question(fits, 2);
    check(test, &question, (expected){EMPTYRULE_ENOUGH, 300000, 300000, 0});
    question.needs = above;
    check(test, &question, (expected){EMPTYRULE_WILL_BE_EMPTY, 300001, 300000, 0});
}

static void t_without_work_there_is_always_enough(ctest_t *test) {
    static const emptyrule_need nothing[] = {{true, 0}, {true, 0}};
    emptyrule_question question = emptyrule_kit_question(NULL, 0);
    emptyrule_question zeros = emptyrule_kit_question(nothing, 2);
    check(test, &question, (expected){EMPTYRULE_ENOUGH, 0, 0, 0});
    question.limit.early_end = g_never;
    question.limit.late_end = g_never;
    check(test, &question, (expected){EMPTYRULE_ENOUGH, 0, 0, 0});
    question.limit.used_ppm = 1000000;
    check(test, &question, (expected){EMPTYRULE_ENOUGH, 0, 0, 0});
    zeros.limit.empty = true;
    check(test, &zeros, (expected){EMPTYRULE_ENOUGH, 0, 0, 0});
}

static void t_one_large_piece_fits_in_part(ctest_t *test) {
    static const emptyrule_need piece[] = {{true, 900000}};
    static const emptyrule_need above[] = {{true, 1000001}};
    emptyrule_question question = emptyrule_kit_question(piece, 1);
    question.limit.used_ppm = 500000;
    check(test, &question, (expected){EMPTYRULE_WILL_BE_EMPTY, 900000, 500000, 0});
    question.limit.used_ppm = 0;
    check(test, &question, (expected){EMPTYRULE_ENOUGH, 900000, 900000, 0});
    question.needs = above;
    check(test, &question, (expected){EMPTYRULE_WILL_BE_EMPTY, 1000001, 1000000, 0});
}

static void t_a_window_that_is_empty_already(ctest_t *test) {
    static const emptyrule_need pieces[] = {{true, 200000}, {true, 50000}};
    emptyrule_question least = emptyrule_kit_question(g_least, 1);
    emptyrule_question refused = emptyrule_kit_question(pieces, 2);
    least.limit.used_ppm = 4000000;
    check(test, &least, (expected){EMPTYRULE_WILL_BE_EMPTY, 1, 0, 0});
    least.limit.used_ppm = 1000000;
    least.limit.early_end = g_never;
    least.limit.late_end = g_never;
    check(test, &least, (expected){EMPTYRULE_WILL_BE_EMPTY, 1, 0, 0});
    refused.limit.used_ppm = 400000;
    refused.limit.empty = true;
    check(test, &refused, (expected){EMPTYRULE_WILL_BE_EMPTY, 250000, 0, 0});
}

static void t_unknown_work_counts_with_the_middle(ctest_t *test) {
    static const emptyrule_need odd[] = {{true, 100000}, {false, 5}, {true, 300000}, {false, 5}, {true, 500000}};
    static const emptyrule_need uneven[] = {{true, 10000}, {true, 970000}, {false, 5}, {true, 10000}};
    emptyrule_question question = emptyrule_kit_question(odd, 5);
    check(test, &question, (expected){EMPTYRULE_WILL_BE_EMPTY, 1500000, 300000, 2});
    question.count = 4;
    check(test, &question, (expected){EMPTYRULE_WILL_BE_EMPTY, 600000, 300000, 2});
    question.needs = uneven;
    check(test, &question, (expected){EMPTYRULE_WILL_BE_EMPTY, 1000000, 300000, 1});
}

static void t_mostly_guessed_work_is_only_a_maybe(ctest_t *test) {
    static const emptyrule_need mostly[] = {{true, 400000}, {false, 5}, {false, 5}, {false, 5}, {true, 400000}};
    static const emptyrule_need half[] = {{true, 400000}, {false, 5}, {false, 5}, {true, 400000}};
    static const emptyrule_need tiny[] = {{true, 1}, {false, 5}, {false, 5}};
    emptyrule_question question = emptyrule_kit_question(mostly, 5);
    emptyrule_question small = emptyrule_kit_question(tiny, 3);
    check(test, &question, (expected){EMPTYRULE_MAY_BE_EMPTY, 2000000, 300000, 3});
    question.needs = half;
    question.count = 4;
    check(test, &question, (expected){EMPTYRULE_WILL_BE_EMPTY, 1600000, 300000, 2});
    check(test, &small, (expected){EMPTYRULE_ENOUGH, 3, 3, 2});
    small.limit.used_ppm = 1000000;
    check(test, &small, (expected){EMPTYRULE_MAY_BE_EMPTY, 3, 0, 2});
}

static void t_work_nobody_knows_gives_no_answer(ctest_t *test) {
    static const emptyrule_need unknown[] = {{false, 5}, {false, 5}};
    emptyrule_question question = emptyrule_kit_question(unknown, 2);
    check(test, &question, (expected){EMPTYRULE_CANNOT_TELL, 0, 0, 2});
    question.count = 1;
    question.limit.used_ppm = 1000000;
    check(test, &question, (expected){EMPTYRULE_CANNOT_TELL, 0, 0, 1});
}

static void t_without_a_pace_only_work_that_fits_is_enough(ctest_t *test) {
    static const emptyrule_need fits[] = {{true, 300000}};
    emptyrule_question large = emptyrule_kit_question(g_large, 1);
    emptyrule_question exact = emptyrule_kit_question(fits, 1);
    large.limit.late_end = g_never;
    check(test, &large, (expected){EMPTYRULE_MAY_BE_EMPTY, 400000, 300000, 0});
    large.limit.reset = emptyrule_kit_after(4 * HOUR);
    check(test, &large, (expected){EMPTYRULE_ENOUGH, 400000, 400000, 0});
    large.limit.early_end = g_never;
    check_no_answer(test, &large, 400000);
    exact.limit = large.limit;
    check(test, &exact, (expected){EMPTYRULE_ENOUGH, 300000, 300000, 0});
}

static void t_the_largest_shares_do_not_wrap(ctest_t *test) {
    static const emptyrule_need both[] = {{true, UINT64_MAX}, {true, UINT64_MAX}};
    static const emptyrule_need guessed[] = {{true, UINT64_MAX}, {false, 5}};
    static const emptyrule_need edge[] = {{true, UINT64_MAX - 1}, {true, 1}};
    emptyrule_question question = emptyrule_kit_question(both, 2);
    emptyrule_question least = emptyrule_kit_question(g_least, 1);
    check(test, &question, (expected){EMPTYRULE_WILL_BE_EMPTY, UINT64_MAX, 300000, 0});
    question.needs = guessed;
    check(test, &question, (expected){EMPTYRULE_WILL_BE_EMPTY, UINT64_MAX, 300000, 1});
    question.needs = edge;
    check(test, &question, (expected){EMPTYRULE_WILL_BE_EMPTY, UINT64_MAX, 300000, 0});
    least.limit.used_ppm = UINT32_MAX;
    check(test, &least, (expected){EMPTYRULE_WILL_BE_EMPTY, 1, 0, 0});
}

static void t_the_furthest_times_do_not_wrap(ctest_t *test) {
    emptyrule_question question = emptyrule_kit_question(g_large, 1);
    question.now_ms = INT64_MIN;
    question.limit.early_end.at_ms = INT64_MIN;
    question.limit.late_end.at_ms = INT64_MIN;
    question.limit.reset.at_ms = INT64_MAX;
    check(test, &question, (expected){EMPTYRULE_WILL_BE_EMPTY, 400000, 300000, 0});
    question.now_ms = 0;
    question.limit.early_end.at_ms = INT64_MAX;
    question.limit.late_end.at_ms = INT64_MAX;
    check(test, &question, (expected){EMPTYRULE_ENOUGH, 400000, 400000, 0});
    question.limit.early_end.at_ms = INT64_MAX - 1;
    question.limit.late_end.at_ms = INT64_MAX - 1;
    check(test, &question, (expected){EMPTYRULE_WILL_BE_EMPTY, 400000, 300000, 0});
    question.now_ms = INT64_MAX;
    check_no_answer(test, &question, 400000);
}

CTEST_SUITE("emptyrule_judge",
            {"the_limit_comes_back_before_it_is_missed", t_the_limit_comes_back_before_it_is_missed},
            {"a_stale_forecast_is_never_enough", t_a_stale_forecast_is_never_enough},
            {"an_unknown_reset_is_never_enough", t_an_unknown_reset_is_never_enough},
            {"an_unknown_use_is_never_enough", t_an_unknown_use_is_never_enough},
            {"work_that_fits_exactly_is_enough", t_work_that_fits_exactly_is_enough},
            {"without_work_there_is_always_enough", t_without_work_there_is_always_enough},
            {"one_large_piece_fits_in_part", t_one_large_piece_fits_in_part},
            {"a_window_that_is_empty_already", t_a_window_that_is_empty_already},
            {"unknown_work_counts_with_the_middle", t_unknown_work_counts_with_the_middle},
            {"mostly_guessed_work_is_only_a_maybe", t_mostly_guessed_work_is_only_a_maybe},
            {"work_nobody_knows_gives_no_answer", t_work_nobody_knows_gives_no_answer},
            {"without_a_pace_only_work_that_fits_is_enough", t_without_a_pace_only_work_that_fits_is_enough},
            {"the_largest_shares_do_not_wrap", t_the_largest_shares_do_not_wrap},
            {"the_furthest_times_do_not_wrap", t_the_furthest_times_do_not_wrap})
