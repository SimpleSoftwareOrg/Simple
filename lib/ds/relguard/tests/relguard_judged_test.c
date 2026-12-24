#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/relguard/relguard.h"
#include "lib/ds/relguard/tests/relguard_kit.h"

enum { ENOUGH = 200, MANY = 1000 };

static const relguard_limit g_payment = {.name = "payment", .factor = 110, .least_total = 300};

static relguard_judgement judged(relguard_sum before, relguard_sum now) {
    relguard *guard = relguard_kit_guard();
    (void)relguard_kit_count(guard, "errors", before, now);
    return relguard_judged(guard);
}

static void too_few(ctest_t *test, relguard_judgement judgement, uint32_t counted, uint32_t needed) {
    CHECK_EQ_U64(test, judgement.fact, RELGUARD_TOO_FEW);
    CHECK_EQ_U64(test, judgement.counted, counted);
    CHECK_EQ_U64(test, judgement.needed, needed);
}

static void worse(ctest_t *test, relguard_judgement judgement, relguard_sum before, relguard_sum now) {
    CHECK_EQ_U64(test, judgement.fact, RELGUARD_GOT_WORSE);
    CHECK_EQ_U64(test, judgement.before.cases, before.cases);
    CHECK_EQ_U64(test, judgement.before.total, before.total);
    CHECK_EQ_U64(test, judgement.now.cases, now.cases);
    CHECK_EQ_U64(test, judgement.now.total, now.total);
}

static void t_three_answers_and_no_fourth(ctest_t *test) {
    relguard_sum before = {MANY, 10 * MANY};
    relguard_sum none = {0, ENOUGH};
    CHECK_EQ_U64(test, RELGUARD_FACTS, 3);
    worse(test, judged(before, (relguard_sum){1200, 10 * MANY}), before, (relguard_sum){1200, 10 * MANY});
    CHECK_EQ_U64(test, judged(before, (relguard_sum){1199, 10 * MANY}).fact, RELGUARD_NOT_WORSE);
    too_few(test, judged(none, (relguard_sum){0, ENOUGH - 1}), ENOUGH - 1, ENOUGH);
    too_few(test, judged((relguard_sum){0, ENOUGH - 1}, none), ENOUGH - 1, ENOUGH);
    CHECK_EQ_U64(test, judged(none, none).fact, RELGUARD_NOT_WORSE);
    too_few(test, relguard_judged(relguard_kit_guard()), 0, ENOUGH);
}

static void t_worse_needs_5_cases_more(ctest_t *test) {
    relguard_sum before = {9, 9 * MANY};
    CHECK_EQ_U64(test, judged(before, (relguard_sum){5, MANY}).fact, RELGUARD_NOT_WORSE);
    CHECK_EQ_U64(test, judged(before, (relguard_sum){6, MANY}).fact, RELGUARD_GOT_WORSE);
}

static void t_a_figure_that_nobody_counted_is_too_few(ctest_t *test) {
    relguard *guard = relguard_kit_guard();
    CHECK(test, relguard_step(guard, &g_payment, 1));
    (void)relguard_kit_count(guard, "errors", (relguard_sum){0, MANY}, (relguard_sum){0, MANY});
    too_few(test, relguard_judged(guard), 0, 300);
    CHECK_EQ_STR(test, relguard_judged(guard).name, "payment");
    (void)relguard_kit_count(guard, "payment", (relguard_sum){0, 299}, (relguard_sum){0, 300});
    too_few(test, relguard_judged(guard), 299, 300);
    (void)relguard_kit_count(guard, "payment", (relguard_sum){0, 1}, (relguard_sum){0, 0});
    CHECK_EQ_U64(test, relguard_judged(guard).fact, RELGUARD_NOT_WORSE);
}

static void t_a_small_number_of_its_own_does_not_make_200_less(ctest_t *test) {
    relguard_limit limit = {.name = "payment", .factor = 200, .least_total = 20};
    relguard *guard = relguard_kit_guard();
    CHECK(test, relguard_step(guard, &limit, 1));
    (void)relguard_kit_count(guard, "payment", (relguard_sum){0, 20}, (relguard_sum){0, 20});
    CHECK(test, relguard_counted(guard, "payment"));
    too_few(test, relguard_judged(guard), 20, ENOUGH);
}

static void t_worse_goes_before_too_few(ctest_t *test) {
    relguard *guard = relguard_kit_guard();
    (void)relguard_kit_count(guard, "forms", (relguard_sum){0, 1}, (relguard_sum){0, 1});
    (void)relguard_kit_count(guard, "taps", (relguard_sum){0, MANY}, (relguard_sum){0, MANY});
    too_few(test, relguard_judged(guard), 1, ENOUGH);
    CHECK_EQ_STR(test, relguard_judged(guard).name, "forms");
    (void)relguard_kit_count(guard, "errors", (relguard_sum){100, MANY}, (relguard_sum){160, MANY});
    worse(test, relguard_judged(guard), (relguard_sum){100, MANY}, (relguard_sum){160, MANY});
    CHECK_EQ_STR(test, relguard_judged(guard).name, "errors");
}

static void t_what_stopped_as_worse_is_worse(ctest_t *test) {
    relguard *guard = relguard_kit_guard();
    CHECK(test, relguard_step(guard, &g_payment, 1));
    CHECK_EQ_U64(test, relguard_kit_count(guard, "payment", (relguard_sum){10 * MANY, 100 * MANY}, (relguard_sum){11 * MANY + 1, 100 * MANY}).word,
                 RELGUARD_STOP);
    worse(test, relguard_judged(guard), (relguard_sum){10 * MANY, 100 * MANY}, (relguard_sum){11 * MANY + 1, 100 * MANY});
    CHECK_EQ_STR(test, relguard_judged(guard).name, "payment");
}

static void refuses(ctest_t *test, relguard *guard, relguard_row row) {
    relguard_kit_quiet(test, relguard_count(guard, &row, KIT_START_NS));
    too_few(test, relguard_judged(guard), 0, ENOUGH);
    CHECK_EQ_STR(test, relguard_judged(guard).name, "");
    CHECK(test, relguard_step(guard, NULL, 0));
    (void)relguard_kit_count(guard, "errors", (relguard_sum){0, MANY}, (relguard_sum){0, MANY});
    CHECK_EQ_U64(test, relguard_judged(guard).fact, RELGUARD_NOT_WORSE);
}

static void t_a_refused_row_is_never_not_worse(ctest_t *test) {
    relguard *guard = relguard_kit_guard();
    (void)relguard_kit_count(guard, "errors", (relguard_sum){0, MANY}, (relguard_sum){0, MANY});
    refuses(test, guard, (relguard_row){.name = "", .side = RELGUARD_NEW, .total = 1});
    refuses(test, guard, (relguard_row){.name = "errors", .side = RELGUARD_NEW, .cases = 2, .total = 1});
    refuses(test, guard, (relguard_row){.name = "errors", .side = RELGUARD_NEW, .total = UINT32_MAX - MANY + 1});
    refuses(test, guard, (relguard_row){.name = "errors", .side = RELGUARD_OLD, .total = UINT32_MAX - MANY + 1});
}

static void t_a_seventeenth_figure_is_refused(ctest_t *test) {
    relguard *guard = relguard_kit_guard();
    relguard_row row = {.name = "a", .side = RELGUARD_NEW, .total = 1};
    for (uint32_t index = 0; index < RELGUARD_FIGURES; index++) {
        row.name[0]++;
        (void)relguard_kit_count(guard, row.name, (relguard_sum){0, MANY}, (relguard_sum){0, MANY});
    }
    CHECK_EQ_U64(test, relguard_judged(guard).fact, RELGUARD_NOT_WORSE);
    relguard_kit_quiet(test, relguard_count(guard, &row, KIT_START_NS));
    CHECK_EQ_U64(test, relguard_judged(guard).fact, RELGUARD_NOT_WORSE);
    row.name[0]++;
    refuses(test, guard, row);
}

static relguard *guard_with(uint32_t judged_total) {
    relguard_rule rule = relguard_usual();
    rule.worse_factor = 300;
    rule.worse_cases = 6;
    rule.worse_total = 10;
    rule.worse_apart = 1;
    rule.judged_factor = 150;
    rule.judged_cases = 2;
    rule.judged_total = judged_total;
    rule.judged_apart = 0;
    return relguard_kit_guard_with(&rule);
}

static void t_the_numbers_of_worse_are_configuration(ctest_t *test) {
    relguard *guard = guard_with(20);
    relguard_kit_quiet(test, relguard_kit_count(guard, "errors", (relguard_sum){0, 10}, (relguard_sum){5, 9}));
    relguard_kit_quiet(test, relguard_kit_count(guard, "errors", (relguard_sum){0, 0}, (relguard_sum){0, 1}));
    relguard_kit_stopped(test, relguard_kit_count(guard, "errors", (relguard_sum){2, 2}, (relguard_sum){3, 3}), RELGUARD_WORSE,
                         (relguard_kit_edge){8, 7});
}

static void t_the_numbers_of_the_judgement_are_configuration(ctest_t *test) {
    relguard *guard = guard_with(20);
    relguard_kit_quiet(test, relguard_kit_count(guard, "errors", (relguard_sum){4, 20}, (relguard_sum){5, 20}));
    CHECK_EQ_U64(test, relguard_judged(guard).fact, RELGUARD_NOT_WORSE);
    relguard_kit_quiet(test, relguard_kit_count(guard, "errors", (relguard_sum){0, 0}, (relguard_sum){2, 2}));
    CHECK_EQ_U64(test, relguard_judged(guard).fact, RELGUARD_GOT_WORSE);
}

static void t_one_answer_on_each_side_is_the_least(ctest_t *test) {
    relguard *guard = guard_with(0);
    relguard_kit_quiet(test, relguard_kit_count(guard, "errors", (relguard_sum){0, 0}, (relguard_sum){1, 1}));
    too_few(test, relguard_judged(guard), 0, 1);
}

CTEST_SUITE("relguard_judged",
            {"three_answers_and_no_fourth", t_three_answers_and_no_fourth},
            {"worse_needs_5_cases_more", t_worse_needs_5_cases_more},
            {"a_figure_that_nobody_counted_is_too_few", t_a_figure_that_nobody_counted_is_too_few},
            {"a_small_number_of_its_own_does_not_make_200_less", t_a_small_number_of_its_own_does_not_make_200_less},
            {"worse_goes_before_too_few", t_worse_goes_before_too_few},
            {"what_stopped_as_worse_is_worse", t_what_stopped_as_worse_is_worse},
            {"a_refused_row_is_never_not_worse", t_a_refused_row_is_never_not_worse},
            {"a_seventeenth_figure_is_refused", t_a_seventeenth_figure_is_refused},
            {"the_numbers_of_worse_are_configuration", t_the_numbers_of_worse_are_configuration},
            {"the_numbers_of_the_judgement_are_configuration", t_the_numbers_of_the_judgement_are_configuration},
            {"one_answer_on_each_side_is_the_least", t_one_answer_on_each_side_is_the_least})
