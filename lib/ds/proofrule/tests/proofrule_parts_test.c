#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/proofrule/proofrule.h"
#include "lib/ds/proofrule/tests/proofrule_kit.h"

enum { ONLY_STEADY = 8, WITHOUT_STEADY = 23, KEY = 77, OTHER_KEY = 78, TAKEN_OUT_RUN = 21 };

static const proofrule_run g_broken = {1, KEY, PROOFRULE_BROKEN, PROOFRULE_RED};
static const proofrule_run g_repaired = {2, 0, PROOFRULE_REPAIRED, PROOFRULE_GREEN};
static const proofrule_run g_taken_out = {3, KEY, PROOFRULE_TAKEN_OUT, PROOFRULE_RED};

static proofrule_kit g_kit;

static void refused(ctest_t *test, proofrule_reason reason, proofrule_part part, uint64_t tree) {
    proofrule_answer wanted = {.reason = reason, .part = part, .tree = tree, .left_out = 31 - g_kit.question.asked};
    proofrule_kit_says(test, &g_kit, wanted);
}

static void too_few(ctest_t *test, proofrule_part part, uint32_t seen, uint32_t needed) {
    proofrule_answer wanted = {.reason = PROOFRULE_TOO_FEW, .part = part, .seen = seen, .needed = needed};
    wanted.left_out = 31 - g_kit.question.asked;
    proofrule_kit_says(test, &g_kit, wanted);
}

static void proof_with(uint32_t index, proofrule_said said, uint64_t key) {
    proofrule_kit_proof(&g_kit);
    proofrule_kit_change(&g_kit, index, said, key);
}

static void proof_with_repairs(proofrule_said said, uint64_t key) {
    proofrule_kit_proof(&g_kit);
    for (uint32_t index = 1; index < TAKEN_OUT_RUN; index++) proofrule_kit_change(&g_kit, index, said, key);
}

static void only_steady(uint32_t times, proofrule_run run) {
    proofrule_kit_empty(&g_kit, ONLY_STEADY);
    proofrule_kit_add(&g_kit, times, run);
}

static void t_the_whole_proof_is_proven(ctest_t *test) {
    proofrule_kit_proof(&g_kit);
    proofrule_kit_proven(test, &g_kit, 300, 20);
}

static void t_a_proven_answer_carries_its_counts(ctest_t *test) {
    proofrule_kit_proof(&g_kit);
    proofrule_kit_add(&g_kit, 2, g_repaired);
    proofrule_kit_proven(test, &g_kit, 300, 22);
    proofrule_kit_proof(&g_kit);
    proofrule_kit_add(&g_kit, 20, (proofrule_run){2, 0, PROOFRULE_REPAIRED, PROOFRULE_MACHINE_FAILED});
    proofrule_kit_proven(test, &g_kit, 300, 20);
    proofrule_kit_proof(&g_kit);
    proofrule_kit_good(&g_kit, 1301, 5);
    proofrule_kit_good(&g_kit, 1300, 1);
    proofrule_kit_proven(test, &g_kit, 305, 20);
    only_steady(21, g_broken);
    proofrule_kit_proven(test, &g_kit, 0, 21);
}

static void t_a_tree_that_does_not_build_is_not_red(ctest_t *test) {
    proof_with(0, PROOFRULE_DID_NOT_BUILD, KEY);
    refused(test, PROOFRULE_NOT_BUILT, PROOFRULE_PART_BROKEN, 1);
    proof_with(TAKEN_OUT_RUN, PROOFRULE_DID_NOT_BUILD, KEY);
    refused(test, PROOFRULE_NOT_BUILT, PROOFRULE_PART_TAKEN_OUT, 3);
    proof_with_repairs(PROOFRULE_DID_NOT_BUILD, 0);
    refused(test, PROOFRULE_NOT_BUILT, PROOFRULE_PART_REPAIRED, 2);
}

static void t_red_for_another_reason_is_no_proof(ctest_t *test) {
    proof_with(0, PROOFRULE_RED, OTHER_KEY);
    refused(test, PROOFRULE_OTHER_FINDING, PROOFRULE_PART_BROKEN, 1);
    proof_with(TAKEN_OUT_RUN, PROOFRULE_RED, OTHER_KEY);
    refused(test, PROOFRULE_OTHER_FINDING, PROOFRULE_PART_TAKEN_OUT, 3);
    proof_with(0, PROOFRULE_RED, 0);
    refused(test, PROOFRULE_OTHER_FINDING, PROOFRULE_PART_BROKEN, 1);
    proofrule_kit_proof(&g_kit);
    proofrule_kit_add(&g_kit, 1, (proofrule_run){4, OTHER_KEY, PROOFRULE_BROKEN, PROOFRULE_RED});
    refused(test, PROOFRULE_OTHER_FINDING, PROOFRULE_PART_BROKEN, 4);
}

static void t_green_on_the_broken_code_is_no_proof(ctest_t *test) {
    proof_with(0, PROOFRULE_GREEN, 0);
    refused(test, PROOFRULE_NOT_RED, PROOFRULE_PART_BROKEN, 1);
    proof_with(TAKEN_OUT_RUN, PROOFRULE_GREEN, 0);
    refused(test, PROOFRULE_NOT_RED, PROOFRULE_PART_TAKEN_OUT, 3);
}

static void t_red_on_the_repair_is_no_proof(ctest_t *test) {
    proof_with_repairs(PROOFRULE_RED, KEY);
    refused(test, PROOFRULE_NOT_GREEN, PROOFRULE_PART_REPAIRED, 2);
}

static void t_twenty_runs_with_one_other_answer_is_unsteady(ctest_t *test) {
    proof_with(20, PROOFRULE_RED, KEY);
    refused(test, PROOFRULE_UNSTEADY, PROOFRULE_PART_STEADY, 2);
    g_kit.question.asked = WITHOUT_STEADY;
    refused(test, PROOFRULE_NOT_GREEN, PROOFRULE_PART_REPAIRED, 2);
    proof_with(20, PROOFRULE_DID_NOT_BUILD, 0);
    refused(test, PROOFRULE_UNSTEADY, PROOFRULE_PART_STEADY, 2);
    only_steady(20, g_broken);
    proofrule_kit_change(&g_kit, 19, PROOFRULE_RED, OTHER_KEY);
    refused(test, PROOFRULE_UNSTEADY, PROOFRULE_PART_STEADY, 1);
}

static void t_a_green_with_another_key_is_the_same_answer(ctest_t *test) {
    proof_with(20, PROOFRULE_GREEN, KEY);
    proofrule_kit_proven(test, &g_kit, 300, 20);
}

static void t_twenty_runs_on_one_tree_are_needed(ctest_t *test) {
    only_steady(19, g_broken);
    too_few(test, PROOFRULE_PART_STEADY, 19, 20);
    proofrule_kit_add(&g_kit, 1, g_broken);
    proofrule_kit_proven(test, &g_kit, 0, 20);
    only_steady(10, g_broken);
    proofrule_kit_add(&g_kit, 10, g_repaired);
    too_few(test, PROOFRULE_PART_STEADY, 10, 20);
    only_steady(10, g_broken);
    proofrule_kit_add(&g_kit, 10, (proofrule_run){1, KEY, PROOFRULE_TAKEN_OUT, PROOFRULE_RED});
    proofrule_kit_proven(test, &g_kit, 0, 20);
    proof_with(20, PROOFRULE_MACHINE_FAILED, 0);
    too_few(test, PROOFRULE_PART_STEADY, 19, 20);
}

static void t_a_failed_build_is_no_repeat(ctest_t *test) {
    only_steady(20, (proofrule_run){1, 0, PROOFRULE_BROKEN, PROOFRULE_DID_NOT_BUILD});
    too_few(test, PROOFRULE_PART_STEADY, 0, 20);
    only_steady(1, (proofrule_run){9, 5, PROOFRULE_GOOD, PROOFRULE_RED});
    proofrule_kit_add(&g_kit, 20, (proofrule_run){9, 0, PROOFRULE_REPAIRED, PROOFRULE_DID_NOT_BUILD});
    proofrule_kit_find(&g_kit, 9);
    too_few(test, PROOFRULE_PART_STEADY, 0, 20);
}

static void t_a_part_without_runs_is_missing(ctest_t *test) {
    proofrule_kit_empty(&g_kit, 31);
    g_kit.question.runs = NULL;
    g_kit.question.finds = NULL;
    too_few(test, PROOFRULE_PART_BROKEN, 0, 1);
    g_kit.question.asked = 1;
    too_few(test, PROOFRULE_PART_BROKEN, 0, 1);
    g_kit.question.asked = 2;
    too_few(test, PROOFRULE_PART_REPAIRED, 0, 1);
    g_kit.question.asked = 4;
    too_few(test, PROOFRULE_PART_TAKEN_OUT, 0, 1);
    g_kit.question.asked = 8;
    too_few(test, PROOFRULE_PART_STEADY, 0, 20);
    g_kit.question.asked = 16;
    too_few(test, PROOFRULE_PART_QUIET, 0, 300);
}

static void t_parts_nobody_asked_for_are_named(ctest_t *test) {
    proofrule_kit_empty(&g_kit, 7);
    proofrule_kit_add(&g_kit, 1, g_broken);
    proofrule_kit_add(&g_kit, 1, g_repaired);
    proofrule_kit_add(&g_kit, 1, g_taken_out);
    proofrule_kit_says(test, &g_kit, (proofrule_answer){.reason = PROOFRULE_PROVEN, .left_out = 24});
    proofrule_kit_start(&g_kit);
    g_kit.question.asked = 15;
    proofrule_kit_says(test, &g_kit, (proofrule_answer){.reason = PROOFRULE_PROVEN, .left_out = 16, .repeats = 20});
    proofrule_kit_add(&g_kit, 1, (proofrule_run){9, 5, PROOFRULE_GOOD, PROOFRULE_RED});
    proofrule_kit_says(test, &g_kit, (proofrule_answer){.reason = PROOFRULE_PROVEN, .left_out = 16, .repeats = 20});
    proofrule_kit_empty(&g_kit, 16);
    g_kit.question.expected = 0;
    proofrule_kit_good(&g_kit, 1001, 300);
    proofrule_kit_says(test, &g_kit, (proofrule_answer){.reason = PROOFRULE_PROVEN, .left_out = 15, .quiet_versions = 300});
}

static void no_question(ctest_t *test) {
    proofrule_kit_says(test, &g_kit, (proofrule_answer){.reason = PROOFRULE_NO_QUESTION});
    proofrule_kit_proof(&g_kit);
}

static void t_what_is_no_question_proves_nothing(ctest_t *test) {
    proofrule_kit_proof(&g_kit);
    g_kit.question.asked = 0;
    no_question(test);
    g_kit.question.asked = 32;
    no_question(test);
    g_kit.question.asked = 63;
    no_question(test);
    g_kit.question.versions = 0;
    no_question(test);
    g_kit.question.expected = 0;
    no_question(test);
    g_kit.question.expected = 0;
    g_kit.question.asked = 1;
    no_question(test);
    g_kit.question.expected = 0;
    g_kit.question.asked = 4;
    no_question(test);
}

static void t_an_unknown_run_is_no_question(ctest_t *test) {
    proofrule_kit_proof(&g_kit);
    g_kit.runs[5].where = PROOFRULE_NO_TREE;
    no_question(test);
    g_kit.runs[5].where = (proofrule_where)5;
    no_question(test);
    g_kit.runs[5].said = PROOFRULE_NO_WORD;
    no_question(test);
    g_kit.runs[5].said = (proofrule_said)5;
    no_question(test);
    g_kit.runs[5].tree = 0;
    no_question(test);
    g_kit.runs[321].tree = 0;
    no_question(test);
}

static void t_1024_runs_and_32_finds_are_the_most(ctest_t *test) {
    proofrule_kit_proof(&g_kit);
    proofrule_kit_good(&g_kit, 3000, 702);
    proofrule_kit_proven(test, &g_kit, 1002, 20);
    proofrule_kit_good(&g_kit, 3702, 1);
    no_question(test);
    for (uint64_t tree = 7000; tree < 7032; tree++) proofrule_kit_find(&g_kit, tree);
    proofrule_kit_proven(test, &g_kit, 300, 20);
    proofrule_kit_find(&g_kit, 7032);
    no_question(test);
}

CTEST_SUITE("proofrule_parts",
            {"the_whole_proof_is_proven", t_the_whole_proof_is_proven},
            {"a_proven_answer_carries_its_counts", t_a_proven_answer_carries_its_counts},
            {"a_tree_that_does_not_build_is_not_red", t_a_tree_that_does_not_build_is_not_red},
            {"red_for_another_reason_is_no_proof", t_red_for_another_reason_is_no_proof},
            {"green_on_the_broken_code_is_no_proof", t_green_on_the_broken_code_is_no_proof},
            {"red_on_the_repair_is_no_proof", t_red_on_the_repair_is_no_proof},
            {"twenty_runs_with_one_other_answer_is_unsteady", t_twenty_runs_with_one_other_answer_is_unsteady},
            {"a_green_with_another_key_is_the_same_answer", t_a_green_with_another_key_is_the_same_answer},
            {"twenty_runs_on_one_tree_are_needed", t_twenty_runs_on_one_tree_are_needed},
            {"a_failed_build_is_no_repeat", t_a_failed_build_is_no_repeat},
            {"a_part_without_runs_is_missing", t_a_part_without_runs_is_missing},
            {"parts_nobody_asked_for_are_named", t_parts_nobody_asked_for_are_named},
            {"what_is_no_question_proves_nothing", t_what_is_no_question_proves_nothing},
            {"an_unknown_run_is_no_question", t_an_unknown_run_is_no_question},
            {"1024_runs_and_32_finds_are_the_most", t_1024_runs_and_32_finds_are_the_most})
