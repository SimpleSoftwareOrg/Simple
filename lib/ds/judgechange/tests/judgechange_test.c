#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/judgechange/judgechange.h"
#include "lib/ds/judgechange/tests/judgechange_kit.h"

enum { ALL_PARTS = 15, MANY_FILES = 9, OTHER_TREE = 33, WANTED_DIGEST = 99, OTHER_DIGEST = 98 };

static judgechange_kit g_kit;

static void says(ctest_t *test, judgechange_state state, uint32_t changed, uint32_t missing) {
    judgechange_answer answer = judgechange_look(&g_kit.question);
    CHECK_EQ_U64(test, answer.state, state);
    CHECK_EQ_U64(test, answer.changed, changed);
    CHECK_EQ_U64(test, answer.missing, missing);
}

static void t_a_judge_alone_with_both_answers_lands(ctest_t *test) {
    CHECK(test, judgechange_kit_begin_both(&g_kit));
    says(test, JUDGECHANGE_LANDS, JUDGECHANGE_GATE, 0);
    judgechange_kit_begin(&g_kit);
    g_kit.question.merged_tree = g_kit.question.changed_tree;
    (void)judgechange_kit_old(&g_kit);
    (void)judgechange_kit_new(&g_kit);
    says(test, JUDGECHANGE_LANDS, JUDGECHANGE_GATE, 0);
}

static void t_a_judge_with_one_other_file_does_not_land(ctest_t *test) {
    CHECK(test, judgechange_kit_begin_both(&g_kit));
    g_kit.question.other_files = 1;
    says(test, JUDGECHANGE_MISSING, JUDGECHANGE_GATE, JUDGECHANGE_OTHER_FILES);
    g_kit.question.other_files = UINT32_MAX;
    says(test, JUDGECHANGE_MISSING, JUDGECHANGE_GATE, JUDGECHANGE_OTHER_FILES);
}

static void t_green_under_the_new_judge_alone_is_not_enough(ctest_t *test) {
    judgechange_kit_begin(&g_kit);
    (void)judgechange_kit_new(&g_kit);
    says(test, JUDGECHANGE_MISSING, JUDGECHANGE_GATE, JUDGECHANGE_ASK_OLD);
    judgechange_kit_begin(&g_kit);
    (void)judgechange_kit_old(&g_kit);
    says(test, JUDGECHANGE_MISSING, JUDGECHANGE_GATE, JUDGECHANGE_ASK_NEW);
}

static void t_each_judge_has_his_own_tree(ctest_t *test) {
    judgechange_kit_begin(&g_kit);
    judgechange_kit_old(&g_kit)->judge = g_kit.question.after;
    judgechange_kit_new(&g_kit)->judge = g_kit.question.before;
    says(test, JUDGECHANGE_MISSING, JUDGECHANGE_GATE, JUDGECHANGE_ASK_OLD | JUDGECHANGE_ASK_NEW);
}

static void t_main_moved_so_ask_again(ctest_t *test) {
    CHECK(test, judgechange_kit_begin_both(&g_kit));
    g_kit.question.merged_tree = judgechange_kit_digest(OTHER_TREE);
    says(test, JUDGECHANGE_MISSING, JUDGECHANGE_GATE, JUDGECHANGE_ASK_NEW);
    (void)judgechange_kit_new(&g_kit);
    says(test, JUDGECHANGE_LANDS, JUDGECHANGE_GATE, 0);
}

static void t_every_missing_part_is_named(ctest_t *test) {
    judgechange_kit_begin(&g_kit);
    g_kit.question.verdicts = NULL;
    g_kit.question.other_files = 1;
    says(test, JUDGECHANGE_MISSING, JUDGECHANGE_GATE, JUDGECHANGE_OTHER_FILES | JUDGECHANGE_ASK_OLD | JUDGECHANGE_ASK_NEW);
    judgechange_kit_begin(&g_kit);
    judgechange_kit_old(&g_kit)->said = JUDGECHANGE_RED;
    judgechange_kit_new(&g_kit)->said = JUDGECHANGE_RED;
    g_kit.question.other_files = 3;
    says(test, JUDGECHANGE_MISSING, JUDGECHANGE_GATE, JUDGECHANGE_OTHER_FILES | JUDGECHANGE_OLD_IS_RED | JUDGECHANGE_NEW_IS_RED);
}

static void another_judge(ctest_t *test, uint32_t part, judgechange_part bit) {
    judgechange_verdict *old;
    judgechange_kit_begin(&g_kit);
    g_kit.question.after = g_kit.question.before;
    *judgechange_kit_part(&g_kit.question.after, part) = judgechange_kit_digest(WANTED_DIGEST);
    old = judgechange_kit_old(&g_kit);
    (void)judgechange_kit_new(&g_kit);
    says(test, JUDGECHANGE_LANDS, bit, 0);
    *judgechange_kit_part(&old->judge, part) = judgechange_kit_digest(OTHER_DIGEST);
    says(test, JUDGECHANGE_MISSING, bit, JUDGECHANGE_ASK_OLD);
}

static void t_another_gate_is_another_judge(ctest_t *test) {
    another_judge(test, 0, JUDGECHANGE_GATE);
}

static void t_another_toolchain_is_another_judge(ctest_t *test) {
    another_judge(test, 1, JUDGECHANGE_TOOLCHAIN);
}

static void t_another_policy_is_another_judge(ctest_t *test) {
    another_judge(test, 2, JUDGECHANGE_POLICY);
}

static void t_another_image_is_another_judge(ctest_t *test) {
    another_judge(test, 3, JUDGECHANGE_IMAGE);
}

static void t_all_four_may_change_at_once(ctest_t *test) {
    judgechange_kit_begin(&g_kit);
    g_kit.question.after = judgechange_kit_judge(21, 22, 23, 24);
    (void)judgechange_kit_old(&g_kit);
    (void)judgechange_kit_new(&g_kit);
    says(test, JUDGECHANGE_LANDS, ALL_PARTS, 0);
}

static void t_an_ordinary_change_is_no_change_of_the_judge(ctest_t *test) {
    judgechange_kit_begin(&g_kit);
    g_kit.question.after = g_kit.question.before;
    g_kit.question.changed_tree = judgechange_kit_digest(0);
    g_kit.question.merged_tree = judgechange_kit_digest(0);
    g_kit.question.other_files = MANY_FILES;
    says(test, JUDGECHANGE_NO_CHANGE, 0, 0);
    for (uint32_t index = 0; index <= JUDGECHANGE_VERDICTS; index++) (void)judgechange_kit_old(&g_kit);
    says(test, JUDGECHANGE_NO_CHANGE, 0, 0);
}

static void t_a_digest_that_is_not_known_is_no_question(ctest_t *test) {
    for (uint32_t part = 0; part < JUDGECHANGE_KIT_PARTS; part++) {
        CHECK(test, judgechange_kit_begin_both(&g_kit));
        g_kit.question.after = g_kit.question.before;
        *judgechange_kit_part(&g_kit.question.after, part) = judgechange_kit_digest(0);
        says(test, JUDGECHANGE_NO_QUESTION, 1u << part, 0);
        *judgechange_kit_part(&g_kit.question.before, part) = judgechange_kit_digest(0);
        says(test, JUDGECHANGE_NO_QUESTION, 1u << part, 0);
        g_kit.question.after = judgechange_kit_judge(11, 12, 13, 14);
        says(test, JUDGECHANGE_NO_QUESTION, 1u << part, 0);
    }
}

static void t_a_tree_that_is_not_known_is_no_question(ctest_t *test) {
    CHECK(test, judgechange_kit_begin_both(&g_kit));
    g_kit.question.changed_tree = judgechange_kit_digest(0);
    says(test, JUDGECHANGE_NO_QUESTION, JUDGECHANGE_GATE, 0);
    CHECK(test, judgechange_kit_begin_both(&g_kit));
    g_kit.question.merged_tree = judgechange_kit_digest(0);
    says(test, JUDGECHANGE_NO_QUESTION, JUDGECHANGE_GATE, 0);
}

static void t_every_byte_of_a_digest_counts(ctest_t *test) {
    for (uint32_t index = 0; index < JUDGECHANGE_DIGEST_BYTES; index++) {
        judgechange_kit_begin(&g_kit);
        g_kit.question.after = g_kit.question.before;
        g_kit.question.after.gate.bytes[index]++;
        CHECK_EQ_U64(test, judgechange_changed(&g_kit.question.before, &g_kit.question.after), JUDGECHANGE_GATE);
        g_kit.question.before.gate = judgechange_kit_digest(0);
        g_kit.question.before.gate.bytes[index] = 1;
        g_kit.question.after = g_kit.question.before;
        CHECK_EQ_U64(test, judgechange_changed(&g_kit.question.before, &g_kit.question.after), 0);
    }
}

CTEST_SUITE("judgechange",
            {"a_judge_alone_with_both_answers_lands", t_a_judge_alone_with_both_answers_lands},
            {"a_judge_with_one_other_file_does_not_land", t_a_judge_with_one_other_file_does_not_land},
            {"green_under_the_new_judge_alone_is_not_enough", t_green_under_the_new_judge_alone_is_not_enough},
            {"each_judge_has_his_own_tree", t_each_judge_has_his_own_tree},
            {"main_moved_so_ask_again", t_main_moved_so_ask_again},
            {"every_missing_part_is_named", t_every_missing_part_is_named},
            {"another_gate_is_another_judge", t_another_gate_is_another_judge},
            {"another_toolchain_is_another_judge", t_another_toolchain_is_another_judge},
            {"another_policy_is_another_judge", t_another_policy_is_another_judge},
            {"another_image_is_another_judge", t_another_image_is_another_judge},
            {"all_four_may_change_at_once", t_all_four_may_change_at_once},
            {"an_ordinary_change_is_no_change_of_the_judge", t_an_ordinary_change_is_no_change_of_the_judge},
            {"a_digest_that_is_not_known_is_no_question", t_a_digest_that_is_not_known_is_no_question},
            {"a_tree_that_is_not_known_is_no_question", t_a_tree_that_is_not_known_is_no_question},
            {"every_byte_of_a_digest_counts", t_every_byte_of_a_digest_counts})
