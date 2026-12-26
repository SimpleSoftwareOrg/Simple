#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/landproof/tests/landproof_kit.h"

static landproof_kit g_kit;

static void expect(ctest_t *test, landproof_result result) {
    bool lands = result == LANDPROOF_GREEN || result == LANDPROOF_RED_ALL_CLEARED;
    bool builds = result == LANDPROOF_MISSING || result == LANDPROOF_NOT_PROVEN || result == LANDPROOF_MACHINE_FAULT;
    CHECK(test, g_kit.ready);
    CHECK_EQ_U64(test, landproof_kit_judge(&g_kit), result);
    CHECK_EQ_U64(test, landproof_kit_lands(&g_kit), lands);
    CHECK_EQ_U64(test, landproof_build_it(g_kit.view.result), builds);
}

static void nothing_remembered(ctest_t *test) {
    CHECK_EQ_U64(test, g_kit.proof.count, 0);
    CHECK_EQ_U64(test, g_kit.view.stands, 0);
}

static void t_a_full_answer_is_green(ctest_t *test) {
    landproof_kit_begin(&g_kit);
    expect(test, LANDPROOF_GREEN);
    CHECK_EQ_U64(test, g_kit.view.stands, LANDPROOF_KIT_NUMBER);
    CHECK_EQ_U64(test, g_kit.view.reason, BUILDASK_NO_REASON);
}

static void t_a_red_without_a_line_is_red(ctest_t *test) {
    landproof_kit_begin(&g_kit);
    landproof_kit_red(&g_kit, 1);
    expect(test, LANDPROOF_RED);
    CHECK_EQ_U64(test, g_kit.view.stands, LANDPROOF_KIT_NUMBER);
}

static void t_a_red_with_its_line_is_all_cleared(ctest_t *test) {
    landproof_kit_begin(&g_kit);
    landproof_kit_red(&g_kit, 1);
    landproof_kit_line(&g_kit, 0, LANDPROOF_UNSTEADY);
    expect(test, LANDPROOF_RED_ALL_CLEARED);
}

static void t_no_answer_is_missing(ctest_t *test) {
    landproof_kit_begin(&g_kit);
    g_kit.ask.answer = NULL;
    expect(test, LANDPROOF_MISSING);
    nothing_remembered(test);
}

static void t_an_answer_without_a_number_is_missing(ctest_t *test) {
    landproof_kit_begin(&g_kit);
    g_kit.ask.number = 0;
    expect(test, LANDPROOF_MISSING);
    nothing_remembered(test);
}

static void t_a_machine_fault_is_no_red(ctest_t *test) {
    landproof_kit_begin(&g_kit);
    landproof_kit_red(&g_kit, 1);
    g_kit.answer.verdict = BUILDASK_MACHINE_FAULT;
    expect(test, LANDPROOF_MACHINE_FAULT);
    nothing_remembered(test);
}

static void t_a_green_of_a_lower_level_is_not_enough(ctest_t *test) {
    for (uint32_t asked = 0; asked <= BUILDASK_CLEAN_MACHINE + 1u; asked++) {
        for (uint32_t made = 0; made <= BUILDASK_CLEAN_MACHINE + 1u; made++) {
            bool enough = asked != 0 && made >= asked && made <= BUILDASK_CLEAN_MACHINE;
            landproof_kit_begin(&g_kit);
            g_kit.ask.level = asked;
            g_kit.answer.level = made;
            expect(test, enough ? LANDPROOF_GREEN : LANDPROOF_LOWER_LEVEL);
            CHECK_EQ_U64(test, g_kit.proof.count, enough ? 1 : 0);
        }
    }
}

static void t_a_red_of_a_lower_level_is_red(ctest_t *test) {
    landproof_kit_begin(&g_kit);
    landproof_kit_red(&g_kit, 1);
    g_kit.answer.level = BUILDASK_REHEARSAL;
    expect(test, LANDPROOF_RED);
    landproof_kit_line(&g_kit, 0, LANDPROOF_UNSTEADY);
    expect(test, LANDPROOF_LOWER_LEVEL);
}

static void t_an_answer_for_the_tree_before_does_not_count(ctest_t *test) {
    static buildask_answer old;
    landproof_kit_begin(&g_kit);
    old = g_kit.answer;
    g_kit.question.tree = core_str_from_cstr("git:1123456789abcdef0123456789abcdef01234567");
    CHECK_EQ_U64(test, landproof_same(&g_kit.order, &g_kit.question), false);
    memset(&g_kit.question.digest, 1, sizeof g_kit.question.digest);
    landproof_kit_order(&g_kit);
    g_kit.answer = old;
    expect(test, LANDPROOF_OTHER_QUESTION);
    g_kit.answer.asker = g_kit.order.question.asker;
    expect(test, LANDPROOF_OTHER_QUESTION);
    g_kit.answer.key = g_kit.order.question.key;
    g_kit.answer.asker = old.asker;
    expect(test, LANDPROOF_OTHER_QUESTION);
    nothing_remembered(test);
    g_kit.answer.asker = g_kit.order.question.asker;
    expect(test, LANDPROOF_GREEN);
}

static void t_three_checks_too_few_is_not_green(ctest_t *test) {
    landproof_kit_begin(&g_kit);
    g_kit.answer.covered = LANDPROOF_KIT_PAIRS - 3;
    expect(test, LANDPROOF_NOT_PROVEN);
    CHECK_EQ_U64(test, g_kit.view.reason, BUILDASK_NOT_COVERED);
    g_kit.answer.required = LANDPROOF_KIT_PAIRS - 3;
    expect(test, LANDPROOF_NOT_PROVEN);
    CHECK_EQ_U64(test, g_kit.view.reason, BUILDASK_FEWER_TARGETS);
    nothing_remembered(test);
}

static void t_a_count_of_targets_that_wraps_round_is_not_green(ctest_t *test) {
    landproof_kit_begin(&g_kit);
    g_kit.question.target_count += UINT64_MAX / LANDPROOF_MODE_COUNT + 1u;
    expect(test, LANDPROOF_NOT_PROVEN);
    CHECK_EQ_U64(test, g_kit.view.reason, BUILDASK_FEWER_TARGETS);
    g_kit.question.target_count = UINT64_MAX / LANDPROOF_MODE_COUNT;
    g_kit.answer.required = UINT64_MAX - 1u;
    g_kit.answer.covered = UINT64_MAX - 1u;
    g_kit.answer.ran = UINT64_MAX - 1u;
    expect(test, LANDPROOF_GREEN);
}

static void t_no_check_at_all_is_not_green(ctest_t *test) {
    landproof_kit_begin(&g_kit);
    g_kit.answer.check_count = 0;
    expect(test, LANDPROOF_NOT_PROVEN);
    CHECK_EQ_U64(test, g_kit.view.reason, BUILDASK_CHECK_MISSING);
    landproof_kit_begin(&g_kit);
    g_kit.answer.required = 0;
    g_kit.answer.covered = 0;
    expect(test, LANDPROOF_NOT_PROVEN);
    CHECK_EQ_U64(test, g_kit.view.reason, BUILDASK_NOTHING_REQUIRED);
}

static void t_a_green_for_one_thing_lands_nothing(ctest_t *test) {
    landproof_kit_begin(&g_kit);
    g_kit.question.use = LANDQUESTION_ONE;
    landproof_kit_order(&g_kit);
    landproof_kit_answer(&g_kit, LANDPROOF_KIT_NUMBER);
    CHECK_EQ_U64(test, landproof_kit_judge(&g_kit), LANDPROOF_GREEN);
    CHECK_EQ_U64(test, landproof_kit_lands(&g_kit), false);
    g_kit.question.use = LANDQUESTION_GOOD;
    landproof_kit_order(&g_kit);
    landproof_kit_answer(&g_kit, LANDPROOF_KIT_NUMBER);
    expect(test, LANDPROOF_GREEN);
}

CTEST_SUITE("landproof_result", {"a_full_answer_is_green", t_a_full_answer_is_green},
            {"a_red_without_a_line_is_red", t_a_red_without_a_line_is_red},
            {"a_red_with_its_line_is_all_cleared", t_a_red_with_its_line_is_all_cleared}, {"no_answer_is_missing", t_no_answer_is_missing},
            {"an_answer_without_a_number_is_missing", t_an_answer_without_a_number_is_missing},
            {"a_machine_fault_is_no_red", t_a_machine_fault_is_no_red},
            {"a_green_of_a_lower_level_is_not_enough", t_a_green_of_a_lower_level_is_not_enough},
            {"a_red_of_a_lower_level_is_red", t_a_red_of_a_lower_level_is_red},
            {"an_answer_for_the_tree_before_does_not_count", t_an_answer_for_the_tree_before_does_not_count},
            {"three_checks_too_few_is_not_green", t_three_checks_too_few_is_not_green},
            {"a_count_of_targets_that_wraps_round_is_not_green", t_a_count_of_targets_that_wraps_round_is_not_green},
            {"no_check_at_all_is_not_green", t_no_check_at_all_is_not_green},
            {"a_green_for_one_thing_lands_nothing", t_a_green_for_one_thing_lands_nothing})
