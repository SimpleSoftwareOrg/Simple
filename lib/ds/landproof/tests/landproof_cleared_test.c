#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/landproof/tests/landproof_kit.h"

static landproof_kit g_kit;

static void begin(uint64_t reds) {
    landproof_kit_begin(&g_kit);
    landproof_kit_red(&g_kit, reds);
}

static void expect(ctest_t *test, landproof_result result, landproof_refusal refusal, size_t line) {
    CHECK_EQ_U64(test, landproof_kit_judge(&g_kit), result);
    CHECK_EQ_U64(test, g_kit.view.refusal, refusal);
    CHECK_EQ_U64(test, g_kit.view.refused_line, line);
    CHECK_EQ_U64(test, landproof_kit_lands(&g_kit), result == LANDPROOF_RED_ALL_CLEARED);
}

static void t_a_cleared_red_lands(ctest_t *test) {
    for (landproof_why why = LANDPROOF_UNSTEADY; why <= LANDPROOF_OWED_BY_AGREEMENT; why++) {
        begin(1);
        landproof_kit_line(&g_kit, 0, why);
        expect(test, LANDPROOF_RED_ALL_CLEARED, LANDPROOF_LINES_FINE, 0);
    }
}

static void t_a_red_that_nobody_cleared_is_refused(ctest_t *test) {
    begin(2);
    landproof_kit_line(&g_kit, 1, LANDPROOF_UNSTEADY);
    expect(test, LANDPROOF_RED, LANDPROOF_LINES_FINE, 0);
    landproof_kit_line(&g_kit, 0, LANDPROOF_OWED_BY_LANDING);
    expect(test, LANDPROOF_RED_ALL_CLEARED, LANDPROOF_LINES_FINE, 0);
}

static void t_a_green_on_another_tree_clears_nothing(ctest_t *test) {
    begin(1);
    landproof_kit_line(&g_kit, 0, LANDPROOF_UNSTEADY);
    g_kit.lines[0].tree = g_kit.order.question.against;
    expect(test, LANDPROOF_RED, LANDPROOF_OTHER_TREE, 0);
}

static void t_seventeen_reds_are_not_cleared_by_sixteen_lines(ctest_t *test) {
    begin(BUILDASK_REDS);
    for (uint64_t red = 0; red < BUILDASK_REDS; red++) landproof_kit_line(&g_kit, red, LANDPROOF_UNSTEADY);
    expect(test, LANDPROOF_RED_ALL_CLEARED, LANDPROOF_LINES_FINE, 0);
    g_kit.answer.red = BUILDASK_REDS + 1;
    expect(test, LANDPROOF_RED, LANDPROOF_LINES_FINE, 0);
    landproof_kit_line(&g_kit, BUILDASK_REDS, LANDPROOF_UNSTEADY);
    expect(test, LANDPROOF_RED, LANDPROOF_NOT_RED, BUILDASK_REDS);
}

static void t_a_count_of_reds_that_wraps_round_clears_nothing(ctest_t *test) {
    begin(UINT64_MAX);
    g_kit.answer.checks[0].said = BUILDASK_CHECK_RED;
    expect(test, LANDPROOF_RED, LANDPROOF_LINES_FINE, 0);
    CHECK_EQ_U64(test, g_kit.proof.rows[0].word, LANDPROOF_STANDS_RED);
}

static void t_a_line_for_a_check_that_was_not_red_is_refused(ctest_t *test) {
    begin(2);
    landproof_kit_line(&g_kit, 0, LANDPROOF_UNSTEADY);
    landproof_kit_line(&g_kit, 2, LANDPROOF_UNSTEADY);
    expect(test, LANDPROOF_RED, LANDPROOF_NOT_RED, 1);
    landproof_kit_begin(&g_kit);
    landproof_kit_line(&g_kit, 0, LANDPROOF_UNSTEADY);
    expect(test, LANDPROOF_GREEN, LANDPROOF_NOT_RED, 0);
}

static void t_two_lines_for_one_red_are_one_too_many(ctest_t *test) {
    begin(2);
    landproof_kit_line(&g_kit, 0, LANDPROOF_UNSTEADY);
    landproof_kit_line(&g_kit, 0, LANDPROOF_OWED_BY_LANDING);
    expect(test, LANDPROOF_RED, LANDPROOF_NOT_RED, 1);
    g_kit.answer.reds[1].name = landproof_kit_name(0);
    expect(test, LANDPROOF_RED_ALL_CLEARED, LANDPROOF_LINES_FINE, 0);
}

static void t_a_line_without_a_reason_is_refused(ctest_t *test) {
    static const landproof_why wrong[] = {LANDPROOF_NO_WHY, LANDPROOF_OWED_BY_AGREEMENT + 1};
    for (size_t index = 0; index < 2; index++) {
        begin(1);
        landproof_kit_line(&g_kit, 0, wrong[index]);
        expect(test, LANDPROOF_RED, LANDPROOF_NO_REASON, 0);
    }
    for (landproof_why why = LANDPROOF_UNSTEADY; why <= LANDPROOF_OWED_BY_AGREEMENT; why++) {
        begin(1);
        landproof_kit_line(&g_kit, 0, why);
        g_kit.lines[0].number = 0;
        expect(test, LANDPROOF_RED, LANDPROOF_NO_REASON, 0);
    }
}

static void t_a_red_answer_does_not_clear_itself(ctest_t *test) {
    begin(1);
    landproof_kit_line(&g_kit, 0, LANDPROOF_UNSTEADY);
    g_kit.lines[0].number = LANDPROOF_KIT_NUMBER;
    expect(test, LANDPROOF_RED, LANDPROOF_OWN_ANSWER, 0);
}

static void t_an_owed_red_moves_latest_and_not_good(ctest_t *test) {
    for (landproof_why why = LANDPROOF_UNSTEADY; why <= LANDPROOF_OWED_BY_AGREEMENT; why++) {
        bool lands = why == LANDPROOF_UNSTEADY;
        landproof_kit_begin(&g_kit);
        g_kit.question.use = LANDQUESTION_GOOD;
        landproof_kit_order(&g_kit);
        landproof_kit_answer(&g_kit, LANDPROOF_KIT_NUMBER);
        landproof_kit_red(&g_kit, 1);
        landproof_kit_line(&g_kit, 0, why);
        expect(test, lands ? LANDPROOF_RED_ALL_CLEARED : LANDPROOF_RED, lands ? LANDPROOF_LINES_FINE : LANDPROOF_OWED_HOLDS_GOOD, 0);
    }
}

static void t_a_rule_of_the_house_that_is_red_needs_its_line_too(ctest_t *test) {
    landproof_kit_begin(&g_kit);
    g_kit.answer.checks[0].said = BUILDASK_CHECK_RED;
    expect(test, LANDPROOF_RED, LANDPROOF_LINES_FINE, 0);
    landproof_kit_line(&g_kit, 0, LANDPROOF_UNSTEADY);
    g_kit.lines[0].check = g_kit.answer.checks[0].name;
    expect(test, LANDPROOF_RED_ALL_CLEARED, LANDPROOF_LINES_FINE, 0);
}

static void t_sixteen_reds_and_a_rule_are_cleared_by_seventeen_lines(ctest_t *test) {
    begin(BUILDASK_REDS);
    g_kit.answer.checks[0].said = BUILDASK_CHECK_RED;
    for (uint64_t red = 0; red < BUILDASK_REDS; red++) landproof_kit_line(&g_kit, red, LANDPROOF_UNSTEADY);
    expect(test, LANDPROOF_RED, LANDPROOF_LINES_FINE, 0);
    landproof_kit_line(&g_kit, BUILDASK_REDS, LANDPROOF_UNSTEADY);
    g_kit.lines[BUILDASK_REDS].check = g_kit.answer.checks[0].name;
    expect(test, LANDPROOF_RED_ALL_CLEARED, LANDPROOF_LINES_FINE, 0);
}

static void t_a_check_on_trial_needs_no_line_and_takes_none(ctest_t *test) {
    begin(1);
    g_kit.answer.check_count = 2;
    g_kit.answer.checks[1] = (buildask_check_row){.name = landproof_kit_name(1), .said = BUILDASK_CHECK_RED, .why = BUILDASK_TRIAL};
    landproof_kit_line(&g_kit, 0, LANDPROOF_UNSTEADY);
    expect(test, LANDPROOF_RED_ALL_CLEARED, LANDPROOF_LINES_FINE, 0);
    landproof_kit_line(&g_kit, 1, LANDPROOF_UNSTEADY);
    expect(test, LANDPROOF_RED, LANDPROOF_NOT_RED, 1);
}

static void t_a_cleared_red_hides_no_gap(ctest_t *test) {
    begin(1);
    landproof_kit_line(&g_kit, 0, LANDPROOF_UNSTEADY);
    g_kit.answer.covered = LANDPROOF_KIT_PAIRS - 1;
    expect(test, LANDPROOF_NOT_PROVEN, LANDPROOF_LINES_FINE, 0);
    CHECK_EQ_U64(test, g_kit.view.reason, BUILDASK_NOT_COVERED);
    begin(1);
    landproof_kit_line(&g_kit, 0, LANDPROOF_UNSTEADY);
    g_kit.answer.verdict = BUILDASK_NOT_PROVEN;
    expect(test, LANDPROOF_NOT_PROVEN, LANDPROOF_LINES_FINE, 0);
    CHECK_EQ_U64(test, g_kit.view.reason, BUILDASK_NOT_CLAIMED);
    CHECK_EQ_U64(test, g_kit.answer.red, 1);
}

CTEST_SUITE("landproof_cleared", {"a_cleared_red_lands", t_a_cleared_red_lands},
            {"a_red_that_nobody_cleared_is_refused", t_a_red_that_nobody_cleared_is_refused},
            {"a_green_on_another_tree_clears_nothing", t_a_green_on_another_tree_clears_nothing},
            {"seventeen_reds_are_not_cleared_by_sixteen_lines", t_seventeen_reds_are_not_cleared_by_sixteen_lines},
            {"a_count_of_reds_that_wraps_round_clears_nothing", t_a_count_of_reds_that_wraps_round_clears_nothing},
            {"a_line_for_a_check_that_was_not_red_is_refused", t_a_line_for_a_check_that_was_not_red_is_refused},
            {"two_lines_for_one_red_are_one_too_many", t_two_lines_for_one_red_are_one_too_many},
            {"a_line_without_a_reason_is_refused", t_a_line_without_a_reason_is_refused},
            {"a_red_answer_does_not_clear_itself", t_a_red_answer_does_not_clear_itself},
            {"an_owed_red_moves_latest_and_not_good", t_an_owed_red_moves_latest_and_not_good},
            {"a_rule_of_the_house_that_is_red_needs_its_line_too", t_a_rule_of_the_house_that_is_red_needs_its_line_too},
            {"sixteen_reds_and_a_rule_are_cleared_by_seventeen_lines", t_sixteen_reds_and_a_rule_are_cleared_by_seventeen_lines},
            {"a_check_on_trial_needs_no_line_and_takes_none", t_a_check_on_trial_needs_no_line_and_takes_none},
            {"a_cleared_red_hides_no_gap", t_a_cleared_red_hides_no_gap})
