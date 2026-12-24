#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/fmt/buildask/tests/buildaskkit.h"

enum { NAMES = 2, BOTH = BUILDASK_RELEASE | BUILDASK_SANITIZER, ALL_MODES = BOTH | BUILDASK_FUZZ };

#define TWO_NAMES "//lib/a:a_test //lib/b:b_test"

static buildaskkit_text text;
static buildask_question question;
static buildask_answer answer;
static buildask_answer halves[2];

static buildask_rules rules_of_two(void) {
    buildask_rules rules = buildaskkit_rules;
    rules.required = core_str_from_cstr(TWO_NAMES);
    return rules;
}

static void ask(uint32_t modes, const char *targets) {
    buildaskkit_question(&question);
    question.required = buildaskkit_sum(TWO_NAMES);
    question.modes = modes;
    question.targets = core_str_from_cstr(targets);
}

static void answered(ctest_t *test, uint64_t required, uint64_t covered, uint64_t stored) {
    CHECK(test, buildaskkit_write_question(&text, &question).len > 0u);
    buildaskkit_answer(&answer, &question);
    answer.required = required;
    answer.covered = covered;
    answer.stored = stored;
    answer.ran = covered - stored;
}

static void expect(ctest_t *test, buildask_reason reason) {
    buildask_verdict verdict = reason == BUILDASK_NO_REASON ? BUILDASK_GREEN : BUILDASK_NOT_PROVEN;
    buildask_rules rules = rules_of_two();
    buildask_list list = {buildaskkit_sum(TWO_NAMES), NAMES * buildaskkit_modes(question.modes),
                          buildask_check(&question, &rules) == BUILDASK_NO_REASON};
    buildask_judged judged = buildask_judge(&answer, &question, &rules);
    rules.required.len = 0;
    buildask_judged again = buildask_judge_by_digest(&answer, &question, &rules, &list);
    CHECK_EQ_STR(test, buildask_reason_text(judged.reason), buildask_reason_text(reason));
    CHECK_EQ_STR(test, buildask_reason_text(again.reason), buildask_reason_text(reason));
    CHECK_EQ_I64(test, judged.verdict, verdict);
    CHECK_EQ_I64(test, again.verdict, verdict);
}

static void t_two_names_in_two_modes_with_one_pair_missing_are_not_green(ctest_t *test) {
    ask(BOTH, "");
    answered(test, 4, 4, 0);
    expect(test, BUILDASK_NO_REASON);
    answered(test, 4, 3, 0);
    expect(test, BUILDASK_NOT_COVERED);
    answered(test, 3, 3, 0);
    expect(test, BUILDASK_FEWER_TARGETS);
    answered(test, 2, 2, 0);
    expect(test, BUILDASK_FEWER_TARGETS);
}

static void t_ran_and_stored_count_pairs(ctest_t *test) {
    ask(BOTH, "");
    answered(test, 4, 4, 3);
    expect(test, BUILDASK_NO_REASON);
    answer.ran = 0;
    expect(test, BUILDASK_NOT_COVERED);
}

static void t_four_pairs_from_two_answers_are_green(ctest_t *test) {
    static const uint32_t modes[] = {BUILDASK_RELEASE, BUILDASK_SANITIZER};
    for (uint32_t half = 0; half < 2u; half++) {
        ask(modes[half], TWO_NAMES);
        question.parts = 2;
        question.part = half + 1u;
        answered(test, 2, 2, half);
        expect(test, BUILDASK_NO_REASON);
        halves[half] = answer;
    }
    ask(BOTH, "");
    answered(test, 4, halves[0].covered, halves[0].stored);
    expect(test, BUILDASK_NOT_COVERED);
    answer.required = halves[0].required + halves[1].required;
    answer.covered += halves[1].covered;
    answer.ran += halves[1].ran;
    answer.stored += halves[1].stored;
    expect(test, BUILDASK_NO_REASON);
}

static void t_each_set_of_modes_has_its_own_number(ctest_t *test) {
    for (uint32_t modes = BUILDASK_RELEASE; modes <= ALL_MODES; modes++) {
        uint64_t right = buildaskkit_modes(modes);
        for (uint64_t counted = 1; counted <= 8u; counted++) {
            ask(modes, "");
            answered(test, counted, counted, 0);
            expect(test, counted == NAMES * right ? BUILDASK_NO_REASON : BUILDASK_FEWER_TARGETS);
            ask(modes, "//lib/b:b_test");
            question.parts = 2;
            answered(test, counted, counted, 0);
            expect(test, counted == right ? BUILDASK_NO_REASON : BUILDASK_FEWER_TARGETS);
        }
    }
}

static void t_a_look_finds_at_least_its_own_pairs(ctest_t *test) {
    for (uint64_t counted = 5; counted <= 7u; counted++) {
        buildaskkit_look(&question, BUILDASK_FOLDER, TWO_NAMES);
        question.modes = ALL_MODES;
        answered(test, counted, counted, 0);
        expect(test, counted < 6u ? BUILDASK_FEWER_TARGETS : BUILDASK_NO_REASON);
    }
}

static void t_a_landing_that_is_built_itself_lists_no_targets(ctest_t *test) {
    static const char *const lists[] = {TWO_NAMES, TWO_NAMES " //lib/c:c_test"};
    for (uint32_t index = 0; index < 2u; index++) {
        uint64_t pairs = (NAMES + index) * 2u;
        ask(BOTH, lists[index]);
        answered(test, pairs, pairs, 0);
        expect(test, BUILDASK_FEWER_TARGETS);
        question.use = BUILDASK_LOOK;
        answered(test, pairs, pairs, 0);
        expect(test, BUILDASK_NO_REASON);
    }
    ask(BOTH, TWO_NAMES);
    question.parts = 2;
    answered(test, 4, 4, 0);
    expect(test, BUILDASK_NO_REASON);
}

CTEST_SUITE("buildask_pair", {"two_names_in_two_modes_with_one_pair_missing_are_not_green", t_two_names_in_two_modes_with_one_pair_missing_are_not_green},
            {"ran_and_stored_count_pairs", t_ran_and_stored_count_pairs},
            {"four_pairs_from_two_answers_are_green", t_four_pairs_from_two_answers_are_green},
            {"each_set_of_modes_has_its_own_number", t_each_set_of_modes_has_its_own_number},
            {"a_look_finds_at_least_its_own_pairs", t_a_look_finds_at_least_its_own_pairs},
            {"a_landing_that_is_built_itself_lists_no_targets", t_a_landing_that_is_built_itself_lists_no_targets})
