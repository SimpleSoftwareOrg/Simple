#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/fmt/buildask/tests/buildaskkit.h"

enum { MODES = 2, FOUND = 33 * MODES, ALL = 3 * MODES };

#define ONE_NAME "//lib/a:a_test"
#define MORE_NAMES BUILDASKKIT_REQUIRED " //lib/d:d_test"

static buildaskkit_text text;
static buildask_question question;
static buildask_answer answer;

static void answered(ctest_t *test, uint64_t required) {
    CHECK(test, buildaskkit_write_question(&text, &question).len > 0u);
    buildaskkit_answer(&answer, &question);
    answer.required = answer.covered = answer.ran = required;
    answer.stored = 0;
}

static void expect(ctest_t *test, buildask_verdict verdict, buildask_reason reason) {
    buildask_judged judged = buildask_judge(&answer, &question, &buildaskkit_rules);
    buildask_judged again = buildaskkit_judge_by_digest(&answer, &question);
    CHECK_EQ_STR(test, buildask_reason_text(judged.reason), buildask_reason_text(reason));
    CHECK_EQ_STR(test, buildask_reason_text(again.reason), buildask_reason_text(reason));
    CHECK_EQ_I64(test, judged.verdict, verdict);
    CHECK_EQ_I64(test, again.verdict, verdict);
}

static void expect_refused(ctest_t *test, buildask_reason reason) {
    CHECK_EQ_STR(test, buildask_reason_text(buildask_check(&question, &buildaskkit_rules)), buildask_reason_text(reason));
    answered(test, ALL);
    expect(test, BUILDASK_NOT_PROVEN, reason);
}

static void t_a_look_at_one_name_can_find_33_targets(ctest_t *test) {
    for (uint32_t kind = BUILDASK_FOLDER; kind <= BUILDASK_PARENTS; kind++) {
        buildaskkit_look(&question, kind, ONE_NAME);
        CHECK_EQ_I64(test, buildask_check(&question, &buildaskkit_rules), BUILDASK_NO_REASON);
        answered(test, FOUND);
        expect(test, BUILDASK_GREEN, BUILDASK_NO_REASON);
        answer.covered--;
        expect(test, BUILDASK_NOT_PROVEN, BUILDASK_NOT_COVERED);
        answered(test, MODES);
        expect(test, BUILDASK_GREEN, BUILDASK_NO_REASON);
    }
}

static void t_a_look_finds_at_least_what_it_names(ctest_t *test) {
    buildaskkit_look(&question, BUILDASK_FOLDER, MORE_NAMES);
    answered(test, 4 * MODES - 1);
    expect(test, BUILDASK_NOT_PROVEN, BUILDASK_FEWER_TARGETS);
    answered(test, 4 * MODES);
    expect(test, BUILDASK_GREEN, BUILDASK_NO_REASON);
    answered(test, 0);
    expect(test, BUILDASK_NOT_PROVEN, BUILDASK_NOTHING_REQUIRED);
}

static void t_a_look_with_the_digest_of_other_names_is_refused(ctest_t *test) {
    for (uint32_t kind = BUILDASK_FOLDER; kind <= BUILDASK_PARENTS; kind++) {
        buildaskkit_look(&question, kind, ONE_NAME);
        question.targets = core_str_from_cstr("//lib/b:b_test");
        expect_refused(test, BUILDASK_FEWER_TARGETS);
        buildaskkit_look(&question, kind, MORE_NAMES);
        question.required = buildaskkit_sum(BUILDASKKIT_REQUIRED);
        expect_refused(test, BUILDASK_FEWER_TARGETS);
        buildaskkit_look(&question, kind, ONE_NAME);
        question.parts = 2;
        expect_refused(test, BUILDASK_FEWER_TARGETS);
        buildaskkit_look(&question, kind, "");
        expect_refused(test, BUILDASK_NOTHING_REQUIRED);
    }
}

static void t_a_whole_build_at_night_knows_no_list(ctest_t *test) {
    buildaskkit_look(&question, BUILDASK_WHOLE, "");
    question.store = BUILDASK_STORE_NONE;
    CHECK_EQ_I64(test, buildask_check(&question, &buildaskkit_rules), BUILDASK_NO_REASON);
    answered(test, FOUND);
    expect(test, BUILDASK_GREEN, BUILDASK_NO_REASON);
    question.required = buildaskkit_sum(BUILDASKKIT_REQUIRED);
    answered(test, FOUND);
    expect(test, BUILDASK_NOT_PROVEN, BUILDASK_FEWER_TARGETS);
    answered(test, ALL);
    expect(test, BUILDASK_GREEN, BUILDASK_NO_REASON);
}

static void t_a_landing_without_the_real_list_is_refused(ctest_t *test) {
    static const char *const names[] = {"", ONE_NAME, MORE_NAMES};
    for (uint32_t kind = BUILDASK_PARENTS; kind <= BUILDASK_WHOLE; kind++) {
        for (size_t index = 0; index < sizeof names / sizeof names[0]; index++) {
            buildaskkit_look(&question, kind, names[index]);
            question.use = BUILDASK_LAND;
            expect_refused(test, BUILDASK_FEWER_TARGETS);
        }
        buildaskkit_question(&question);
        question.kind = kind;
        answered(test, ALL);
        expect(test, BUILDASK_GREEN, BUILDASK_NO_REASON);
    }
}

static void t_a_landing_without_any_list_is_refused(ctest_t *test) {
    static const buildask_list unknown = {.pairs = ALL};
    buildask_rules rules = buildaskkit_rules;
    buildaskkit_question(&question);
    answered(test, ALL);
    question.required = buildaskkit_digest(0);
    CHECK_EQ_I64(test, buildask_judge_by_digest(&answer, &question, &rules, &unknown).reason, BUILDASK_FEWER_TARGETS);
    rules.required.len = 0;
    question.required = buildaskkit_sum("");
    answered(test, ALL);
    CHECK_EQ_I64(test, buildask_judge(&answer, &question, &rules).reason, BUILDASK_FEWER_TARGETS);
    answered(test, 0);
    CHECK_EQ_I64(test, buildask_judge(&answer, &question, &rules).reason, BUILDASK_NOTHING_REQUIRED);
}

static void t_names_that_nobody_held_against_the_list_are_refused(ctest_t *test) {
    buildask_list list = {buildaskkit_sum(BUILDASKKIT_REQUIRED), ALL, false};
    buildaskkit_question(&question);
    answered(test, ALL);
    CHECK_EQ_I64(test, buildask_judge_by_digest(&answer, &question, &buildaskkit_rules, &list).verdict, BUILDASK_GREEN);
    question.targets = core_str_from_cstr("//lib/d:d_test");
    question.parts = 2;
    answered(test, MODES);
    CHECK_EQ_I64(test, buildask_judge_by_digest(&answer, &question, &buildaskkit_rules, &list).reason, BUILDASK_FEWER_TARGETS);
    expect(test, BUILDASK_NOT_PROVEN, BUILDASK_FEWER_TARGETS);
}

static void t_a_look_with_its_own_digest_needs_no_held_names(ctest_t *test) {
    buildask_list list = {buildaskkit_sum(BUILDASKKIT_REQUIRED), ALL, false};
    for (uint32_t kind = BUILDASK_FOLDER; kind <= BUILDASK_WHOLE; kind++) {
        buildaskkit_look(&question, kind, ONE_NAME);
        answered(test, FOUND);
        CHECK_EQ_I64(test, buildask_judge_by_digest(&answer, &question, &buildaskkit_rules, &list).verdict, BUILDASK_GREEN);
        question.required = list.digest;
        answered(test, MODES);
        CHECK_EQ_I64(test, buildask_judge_by_digest(&answer, &question, &buildaskkit_rules, &list).reason, BUILDASK_FEWER_TARGETS);
        expect(test, BUILDASK_NOT_PROVEN, BUILDASK_FEWER_TARGETS);
    }
}

static void t_the_engine_counts_for_the_kind_required(ctest_t *test) {
    static const uint32_t uses[] = {BUILDASK_LAND, BUILDASK_LOOK};
    for (size_t index = 0; index < sizeof uses / sizeof uses[0]; index++) {
        buildaskkit_question(&question);
        question.kind = BUILDASK_REQUIRED;
        question.use = uses[index];
        question.required = buildaskkit_digest(0);
        answered(test, FOUND);
        expect(test, BUILDASK_GREEN, BUILDASK_NO_REASON);
        answer.covered--;
        expect(test, BUILDASK_NOT_PROVEN, BUILDASK_NOT_COVERED);
        answered(test, 0);
        expect(test, BUILDASK_NOT_PROVEN, BUILDASK_NOTHING_REQUIRED);
    }
}

static void t_a_stored_result_does_not_answer_a_fresh_question(ctest_t *test) {
    static const uint32_t uses[] = {BUILDASK_LAND, BUILDASK_LOOK};
    for (size_t index = 0; index < sizeof uses / sizeof uses[0]; index++) {
        buildaskkit_question(&question);
        question.use = uses[index];
        question.store = BUILDASK_STORE_NONE;
        answered(test, ALL);
        expect(test, BUILDASK_GREEN, BUILDASK_NO_REASON);
        answer.stored = 1;
        expect(test, BUILDASK_NOT_PROVEN, BUILDASK_NOT_FRESH);
        answer.red = 1;
        expect(test, BUILDASK_NOT_PROVEN, BUILDASK_NOT_FRESH);
        CHECK(test, buildask_reason_text(BUILDASK_NOT_FRESH)[0] != '\0');
    }
}

CTEST_SUITE("buildask_look", {"a_look_at_one_name_can_find_33_targets", t_a_look_at_one_name_can_find_33_targets},
            {"a_look_finds_at_least_what_it_names", t_a_look_finds_at_least_what_it_names},
            {"a_look_with_the_digest_of_other_names_is_refused", t_a_look_with_the_digest_of_other_names_is_refused},
            {"a_whole_build_at_night_knows_no_list", t_a_whole_build_at_night_knows_no_list},
            {"a_landing_without_the_real_list_is_refused", t_a_landing_without_the_real_list_is_refused},
            {"a_landing_without_any_list_is_refused", t_a_landing_without_any_list_is_refused},
            {"names_that_nobody_held_against_the_list_are_refused", t_names_that_nobody_held_against_the_list_are_refused},
            {"a_look_with_its_own_digest_needs_no_held_names", t_a_look_with_its_own_digest_needs_no_held_names},
            {"the_engine_counts_for_the_kind_required", t_the_engine_counts_for_the_kind_required},
            {"a_stored_result_does_not_answer_a_fresh_question", t_a_stored_result_does_not_answer_a_fresh_question})
