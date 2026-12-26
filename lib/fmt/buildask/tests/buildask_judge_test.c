#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/buildask/tests/buildaskkit.h"

static buildaskkit_text text;
static buildask_question question;
static buildask_answer answer;
static bool by_digest;

static bool ask(uint32_t kind, uint32_t use, bool quick) {
    buildaskkit_question(&question);
    question.kind = kind;
    question.use = use;
    if (quick) {
        question.engine = buildaskkit_digest(BUILDASKKIT_QUICK);
    }
    if (kind == BUILDASK_REQUIRED) {
        question.required = buildaskkit_digest(0);
    }
    if (use == BUILDASK_LOOK && kind < BUILDASK_WHOLE) {
        question.targets = core_str_from_cstr(BUILDASKKIT_REQUIRED);
    }
    bool written = buildaskkit_write_question(&text, &question).len > 0u;
    buildaskkit_answer(&answer, &question);
    return written;
}

static void expect(ctest_t *test, buildask_verdict verdict, buildask_reason reason) {
    buildask_judged judged = by_digest ? buildaskkit_judge_by_digest(&answer, &question) : buildask_judge(&answer, &question, &buildaskkit_rules);
    CHECK_EQ_STR(test, buildask_reason_text(judged.reason), buildask_reason_text(reason));
    CHECK_EQ_I64(test, judged.verdict, verdict);
}

static void expect_quick_refused(ctest_t *test, uint32_t kind) {
    CHECK(test, ask(kind, BUILDASK_LAND, true));
    expect(test, BUILDASK_NOT_PROVEN, BUILDASK_QUICK_FOR_LANDING);
    answer.engine_class = BUILDASK_JUDGE;
    expect(test, BUILDASK_NOT_PROVEN, BUILDASK_OTHER_CLASS);
    CHECK(test, ask(kind, BUILDASK_LOOK, true));
    expect(test, BUILDASK_GREEN, BUILDASK_NO_REASON);
}

static void t_r7_a_quick_answer_is_never_green_for_landing(ctest_t *test) {
    expect_quick_refused(test, BUILDASK_FOLDER);
    expect_quick_refused(test, BUILDASK_WHOLE);
    expect_quick_refused(test, BUILDASK_REQUIRED);
}

static void t_r7_a_quick_parents_answer_is_never_green_for_landing(ctest_t *test) {
    expect_quick_refused(test, BUILDASK_PARENTS);
}

static void t_a_folder_never_lands(ctest_t *test) {
    CHECK(test, ask(BUILDASK_FOLDER, BUILDASK_LAND, false));
    expect(test, BUILDASK_NOT_PROVEN, BUILDASK_FOLDER_FOR_LANDING);
    for (uint32_t kind = BUILDASK_PARENTS; kind <= BUILDASK_REQUIRED; kind++) {
        CHECK(test, ask(kind, BUILDASK_LAND, false));
        expect(test, BUILDASK_GREEN, BUILDASK_NO_REASON);
    }
}

static void t_r11_a_machine_fault_is_neither_red_nor_green(ctest_t *test) {
    CHECK(test, ask(BUILDASK_WHOLE, BUILDASK_LAND, false));
    answer.verdict = BUILDASK_MACHINE_FAULT;
    expect(test, BUILDASK_MACHINE_FAULT, BUILDASK_NO_REASON);
    answer.red = 1;
    answer.checks[0].said = BUILDASK_CHECK_RED;
    expect(test, BUILDASK_MACHINE_FAULT, BUILDASK_NO_REASON);
}

static void expect_foreign(ctest_t *test, buildask_reason reason) {
    CHECK(test, buildaskkit_write_question(&text, &question).len > 0u);
    buildaskkit_answer(&answer, &question);
    CHECK_EQ_STR(test, buildask_reason_text(buildask_check(&question, &buildaskkit_rules)), buildask_reason_text(reason));
    expect(test, BUILDASK_NOT_PROVEN, reason);
}

static void t_r13_a_foreign_image_is_refused(ctest_t *test) {
    CHECK(test, ask(BUILDASK_WHOLE, BUILDASK_LAND, false));
    CHECK_EQ_I64(test, buildask_check(&question, &buildaskkit_rules), BUILDASK_NO_REASON);
    question.image = buildaskkit_digest(BUILDASKKIT_FOREIGN);
    expect_foreign(test, BUILDASK_OTHER_IMAGE);
}

static void t_r13_a_foreign_engine_is_refused(ctest_t *test) {
    CHECK(test, ask(BUILDASK_WHOLE, BUILDASK_LAND, false));
    question.engine = buildaskkit_digest(BUILDASKKIT_FOREIGN);
    expect_foreign(test, BUILDASK_OTHER_ENGINE);
}

static void t_r13_fewer_targets_are_refused(ctest_t *test) {
    CHECK(test, ask(BUILDASK_WHOLE, BUILDASK_LAND, false));
    question.required = buildaskkit_sum("//lib/a:a_test //lib/b:b_test");
    expect_foreign(test, BUILDASK_FEWER_TARGETS);
}

static void t_r13_a_list_with_a_target_left_out_is_refused(ctest_t *test) {
    static const char *const lists[] = {"//lib/a:a_test //lib/b:b_test", "//lib/b:b_test //lib/c:c_test", "//lib/a:a_test //lib/c:c_test",
                                        "//lib/a:a_test //lib/b:b_tes //lib/c:c_test"};
    for (size_t index = 0; index < sizeof lists / sizeof lists[0]; index++) {
        CHECK(test, ask(BUILDASK_WHOLE, BUILDASK_LOOK, false));
        question.targets = core_str_from_cstr(lists[index]);
        expect_foreign(test, BUILDASK_FEWER_TARGETS);
    }
    question.targets = core_str_from_cstr("//lib/a:a_test //lib/b:a_test //lib/b:b_test //lib/c:c_test");
    CHECK_EQ_I64(test, buildask_check(&question, &buildaskkit_rules), BUILDASK_NO_REASON);
    CHECK(test, buildaskkit_write_question(&text, &question).len > 0u);
    buildaskkit_answer(&answer, &question);
    expect(test, BUILDASK_NOT_PROVEN, BUILDASK_FEWER_TARGETS);
    answer.required = answer.covered = answer.ran = 8;
    expect(test, BUILDASK_GREEN, BUILDASK_NO_REASON);
}

static void t_a_part_holds_only_required_targets(ctest_t *test) {
    CHECK(test, ask(BUILDASK_WHOLE, BUILDASK_LAND, false));
    question.parts = 2;
    question.targets = core_str_from_cstr("//lib/b:b_test //lib/d:d_test");
    expect_foreign(test, BUILDASK_FEWER_TARGETS);
    question.targets = core_str_from_cstr("//lib/b:b_test");
    CHECK(test, buildaskkit_write_question(&text, &question).len > 0u);
    buildaskkit_answer(&answer, &question);
    answer.required = answer.covered = 2;
    expect(test, BUILDASK_GREEN, BUILDASK_NO_REASON);
    answer.check_count = 0;
    answer.not_covered = core_str_from_cstr("the checks of the gate");
    expect(test, BUILDASK_NOT_PROVEN, BUILDASK_CHECK_MISSING);
    question.part = 2;
    expect(test, BUILDASK_GREEN, BUILDASK_NO_REASON);
}

static void t_an_answer_to_another_question_counts_nothing(ctest_t *test) {
    CHECK(test, ask(BUILDASK_WHOLE, BUILDASK_LAND, false));
    answer.key.bytes[BUILDASK_DIGEST_BYTES - 1] ^= 1u;
    expect(test, BUILDASK_NOT_PROVEN, BUILDASK_OTHER_QUESTION);
    answer.key = question.key;
    answer.engine = buildaskkit_digest(BUILDASKKIT_QUICK);
    expect(test, BUILDASK_NOT_PROVEN, BUILDASK_OTHER_ENGINE);
    answer.engine = question.engine;
    answer.asker = buildaskkit_digest(BUILDASKKIT_FOREIGN);
    expect(test, BUILDASK_GREEN, BUILDASK_NO_REASON);
}

static void t_no_check_at_all_is_not_proven(ctest_t *test) {
    CHECK(test, ask(BUILDASK_WHOLE, BUILDASK_LAND, false));
    answer.required = answer.covered = answer.ran = answer.stored = 0;
    expect(test, BUILDASK_NOT_PROVEN, BUILDASK_NOTHING_REQUIRED);
    CHECK(test, ask(BUILDASK_WHOLE, BUILDASK_LAND, false));
    answer.check_count = 0;
    expect(test, BUILDASK_NOT_PROVEN, BUILDASK_CHECK_MISSING);
    answer.not_covered = core_str_from_cstr("the checks of the gate");
    expect(test, BUILDASK_NOT_PROVEN, BUILDASK_CHECK_MISSING);
    CHECK(test, ask(BUILDASK_FOLDER, BUILDASK_LOOK, true));
    answer.check_count = 0;
    expect(test, BUILDASK_NOT_PROVEN, BUILDASK_CHECK_MISSING);
    answer.not_covered = core_str_from_cstr("the checks of the gate");
    expect(test, BUILDASK_GREEN, BUILDASK_NO_REASON);
}

static void t_the_counts_must_cover_what_is_required(ctest_t *test) {
    CHECK(test, ask(BUILDASK_WHOLE, BUILDASK_LAND, false));
    answer.required = answer.covered = 5;
    expect(test, BUILDASK_NOT_PROVEN, BUILDASK_FEWER_TARGETS);
    answer.required = 6;
    expect(test, BUILDASK_NOT_PROVEN, BUILDASK_NOT_COVERED);
    answer.covered = answer.ran = 7;
    expect(test, BUILDASK_NOT_PROVEN, BUILDASK_NOT_COVERED);
    answer.covered = 6;
    answer.ran = 3;
    expect(test, BUILDASK_NOT_PROVEN, BUILDASK_NOT_COVERED);
    answer.stored = 3;
    expect(test, BUILDASK_GREEN, BUILDASK_NO_REASON);
    answer.verdict = BUILDASK_NOT_PROVEN;
    expect(test, BUILDASK_NOT_PROVEN, BUILDASK_NOT_CLAIMED);
    answer.verdict = BUILDASK_RED;
    expect(test, BUILDASK_NOT_PROVEN, BUILDASK_NOT_CLAIMED);
}

static void t_a_red_is_red_whatever_is_missing(ctest_t *test) {
    CHECK(test, ask(BUILDASK_WHOLE, BUILDASK_LAND, false));
    answer.red = 1;
    expect(test, BUILDASK_RED, BUILDASK_NO_REASON);
    answer.covered = 1;
    expect(test, BUILDASK_RED, BUILDASK_NO_REASON);
}

static void t_a_check_on_trial_decides_nothing(ctest_t *test) {
    static const uint32_t whys[] = {BUILDASK_ALWAYS, BUILDASK_DRAWN};
    CHECK(test, ask(BUILDASK_WHOLE, BUILDASK_LAND, false));
    answer.check_count = 2;
    answer.checks[1] = answer.checks[0];
    for (size_t index = 0; index < sizeof whys / sizeof whys[0]; index++) {
        answer.checks[1].why = whys[index];
        answer.checks[1].said = BUILDASK_CHECK_RED;
        expect(test, BUILDASK_RED, BUILDASK_NO_REASON);
        answer.checks[1].said = BUILDASK_CHECK_DID_NOT_RUN;
        expect(test, BUILDASK_NOT_PROVEN, BUILDASK_CHECK_MISSING);
        answer.checks[1].said = BUILDASK_CHECK_NOTHING;
        expect(test, BUILDASK_GREEN, BUILDASK_NO_REASON);
    }
    answer.checks[1].why = BUILDASK_TRIAL;
    answer.checks[1].said = BUILDASK_CHECK_RED;
    expect(test, BUILDASK_GREEN, BUILDASK_NO_REASON);
    answer.checks[1].said = BUILDASK_CHECK_DID_NOT_RUN;
    expect(test, BUILDASK_GREEN, BUILDASK_NO_REASON);
}

static void t_checks_on_trial_alone_are_no_check(ctest_t *test) {
    static const uint32_t uses[] = {BUILDASK_LAND, BUILDASK_LOOK};
    for (size_t index = 0; index < sizeof uses / sizeof uses[0]; index++) {
        for (uint32_t said = BUILDASK_CHECK_RED; said <= BUILDASK_CHECK_DID_NOT_RUN; said++) {
            CHECK(test, ask(BUILDASK_WHOLE, uses[index], false));
            answer.check_count = 2;
            answer.checks[0].why = BUILDASK_TRIAL;
            answer.checks[0].said = said;
            answer.checks[1] = answer.checks[0];
            expect(test, BUILDASK_NOT_PROVEN, BUILDASK_CHECK_MISSING);
            answer.not_covered = core_str_from_cstr("the checks of the gate");
            expect(test, uses[index] == BUILDASK_LAND ? BUILDASK_NOT_PROVEN : BUILDASK_GREEN,
                   uses[index] == BUILDASK_LAND ? BUILDASK_CHECK_MISSING : BUILDASK_NO_REASON);
            answer.not_covered.len = 0;
            answer.checks[1].why = BUILDASK_DRAWN;
            answer.checks[1].said = BUILDASK_CHECK_GREEN;
            expect(test, BUILDASK_GREEN, BUILDASK_NO_REASON);
        }
    }
}

static void t_nothing_touched_is_not_green(ctest_t *test) {
    for (uint32_t kind = BUILDASK_FOLDER; kind <= BUILDASK_WHOLE; kind++) {
        CHECK(test, ask(kind, BUILDASK_LOOK, false));
        answer.touched = 0;
        expect(test, BUILDASK_NOT_PROVEN, BUILDASK_NOTHING_TOUCHED);
        answer.covered = answer.ran = answer.stored = 0;
        expect(test, BUILDASK_NOT_PROVEN, BUILDASK_NOTHING_TOUCHED);
    }
    CHECK_EQ_STR(test, buildask_reason_text(BUILDASK_NOTHING_TOUCHED), "nothing touched");
    CHECK(test, ask(BUILDASK_REQUIRED, BUILDASK_LOOK, true));
    answer.touched = 0;
    expect(test, BUILDASK_GREEN, BUILDASK_NO_REASON);
}

static void t_a_change_of_a_text_can_land(ctest_t *test) {
    for (uint32_t kind = BUILDASK_PARENTS; kind <= BUILDASK_WHOLE; kind++) {
        CHECK(test, ask(kind, BUILDASK_LAND, false));
        answer.touched = 0;
        answer.ran = 0;
        answer.stored = BUILDASKKIT_PAIRS;
        answer.checks[0].said = BUILDASK_CHECK_NOTHING;
        expect(test, BUILDASK_GREEN, BUILDASK_NO_REASON);
    }
}

static void t_both_doors_of_the_judge_agree(ctest_t *test) {
    static void (*const cases[])(ctest_t *test) = {
        t_r7_a_quick_answer_is_never_green_for_landing,
        t_r7_a_quick_parents_answer_is_never_green_for_landing,
        t_a_folder_never_lands,
        t_r11_a_machine_fault_is_neither_red_nor_green,
        t_r13_a_foreign_image_is_refused,
        t_r13_a_foreign_engine_is_refused,
        t_r13_fewer_targets_are_refused,
        t_r13_a_list_with_a_target_left_out_is_refused,
        t_a_part_holds_only_required_targets,
        t_an_answer_to_another_question_counts_nothing,
        t_no_check_at_all_is_not_proven,
        t_the_counts_must_cover_what_is_required,
        t_a_red_is_red_whatever_is_missing,
        t_a_check_on_trial_decides_nothing,
        t_checks_on_trial_alone_are_no_check,
        t_nothing_touched_is_not_green,
        t_a_change_of_a_text_can_land,
    };
    by_digest = true;
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        cases[index](test);
    }
    by_digest = false;
}

CTEST_SUITE("buildask_judge", {"r7_a_quick_answer_is_never_green_for_landing", t_r7_a_quick_answer_is_never_green_for_landing},
            {"r7_a_quick_parents_answer_is_never_green_for_landing", t_r7_a_quick_parents_answer_is_never_green_for_landing},
            {"a_folder_never_lands", t_a_folder_never_lands},
            {"r11_a_machine_fault_is_neither_red_nor_green", t_r11_a_machine_fault_is_neither_red_nor_green},
            {"r13_a_foreign_image_is_refused", t_r13_a_foreign_image_is_refused},
            {"r13_a_foreign_engine_is_refused", t_r13_a_foreign_engine_is_refused},
            {"r13_fewer_targets_are_refused", t_r13_fewer_targets_are_refused},
            {"r13_a_list_with_a_target_left_out_is_refused", t_r13_a_list_with_a_target_left_out_is_refused},
            {"a_part_holds_only_required_targets", t_a_part_holds_only_required_targets},
            {"an_answer_to_another_question_counts_nothing", t_an_answer_to_another_question_counts_nothing},
            {"no_check_at_all_is_not_proven", t_no_check_at_all_is_not_proven},
            {"the_counts_must_cover_what_is_required", t_the_counts_must_cover_what_is_required},
            {"a_red_is_red_whatever_is_missing", t_a_red_is_red_whatever_is_missing},
            {"a_check_on_trial_decides_nothing", t_a_check_on_trial_decides_nothing},
            {"checks_on_trial_alone_are_no_check", t_checks_on_trial_alone_are_no_check},
            {"nothing_touched_is_not_green", t_nothing_touched_is_not_green},
            {"a_change_of_a_text_can_land", t_a_change_of_a_text_can_land},
            {"both_doors_of_the_judge_agree", t_both_doors_of_the_judge_agree})
