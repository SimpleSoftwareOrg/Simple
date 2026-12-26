#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/proofrule/proofrule.h"
#include "lib/ds/proofrule/tests/proofrule_kit.h"

enum { RED_RUN = 200, RED_TREE = 1179, OLD_KEY = 5, FIRST_FAILED = 100, AFTER_FAILED = 105, FIRST_GOOD = 1001 };

typedef struct small_row {
    uint32_t versions;
    uint32_t quiet;
    uint32_t needed;
} small_row;

static proofrule_kit g_kit;

static void not_quiet(ctest_t *test, uint64_t tree) {
    proofrule_answer wanted = {.reason = PROOFRULE_NOT_GREEN, .part = PROOFRULE_PART_QUIET, .tree = tree};
    proofrule_kit_says(test, &g_kit, wanted);
}

static void too_few(ctest_t *test, uint32_t seen, uint32_t needed) {
    proofrule_answer wanted = {.reason = PROOFRULE_TOO_FEW, .part = PROOFRULE_PART_QUIET, .seen = seen, .needed = needed};
    proofrule_kit_says(test, &g_kit, wanted);
}

static void proof_with_a_red_version(uint32_t versions) {
    proofrule_kit_proof(&g_kit);
    g_kit.question.versions = versions;
    proofrule_kit_change(&g_kit, RED_RUN, PROOFRULE_RED, OLD_KEY);
}

static void proof_with_five(proofrule_said said) {
    proofrule_kit_proof(&g_kit);
    for (uint32_t index = FIRST_FAILED; index < AFTER_FAILED; index++) proofrule_kit_change(&g_kit, index, said, 0);
}

static void small_project(uint32_t versions, uint32_t quiet) {
    proofrule_kit_start(&g_kit);
    proofrule_kit_good(&g_kit, FIRST_GOOD, quiet);
    g_kit.question.versions = versions;
}

static void t_one_red_in_300_good_versions_is_no_proof(ctest_t *test) {
    proof_with_a_red_version(300);
    not_quiet(test, RED_TREE);
    proofrule_kit_find(&g_kit, RED_TREE);
    proofrule_kit_proven(test, &g_kit, 299, 20);
    proofrule_kit_change(&g_kit, RED_RUN + 1, PROOFRULE_RED, OLD_KEY);
    not_quiet(test, RED_TREE + 1);
}

static void t_another_version_takes_the_place_of_a_real_find(ctest_t *test) {
    proof_with_a_red_version(4000);
    proofrule_kit_find(&g_kit, RED_TREE);
    too_few(test, 299, 300);
    proofrule_kit_good(&g_kit, 1301, 1);
    proofrule_kit_proven(test, &g_kit, 300, 20);
}

static void t_a_real_find_run_twice_is_one_version_less(ctest_t *test) {
    proof_with_a_red_version(300);
    proofrule_kit_find(&g_kit, RED_TREE);
    g_kit.question.count--;
    proofrule_kit_add(&g_kit, 2, g_kit.runs[RED_RUN]);
    too_few(test, 298, 299);
}

static void t_machine_failures_are_not_counted(ctest_t *test) {
    proof_with_five(PROOFRULE_MACHINE_FAILED);
    too_few(test, 295, 300);
    g_kit.question.versions = 300;
    too_few(test, 295, 300);
    proof_with_five(PROOFRULE_MACHINE_FAILED);
    proofrule_kit_good(&g_kit, 2001, 5);
    proofrule_kit_proven(test, &g_kit, 300, 20);
}

static void t_a_version_whose_machine_failed_can_run_again(ctest_t *test) {
    proof_with_five(PROOFRULE_MACHINE_FAILED);
    proofrule_kit_good(&g_kit, g_kit.runs[FIRST_FAILED].tree, 5);
    proofrule_kit_proven(test, &g_kit, 300, 20);
}

static void t_a_find_whose_machine_failed_was_not_run(ctest_t *test) {
    small_project(100, 99);
    proofrule_kit_add(&g_kit, 1, (proofrule_run){5000, 0, PROOFRULE_GOOD, PROOFRULE_MACHINE_FAILED});
    proofrule_kit_find(&g_kit, 5000);
    too_few(test, 99, 100);
}

static void t_a_version_that_does_not_build_is_not_quiet(ctest_t *test) {
    proof_with_five(PROOFRULE_DID_NOT_BUILD);
    too_few(test, 295, 300);
}

static void t_the_same_version_twice_is_one(ctest_t *test) {
    proofrule_kit_proof(&g_kit);
    g_kit.question.count--;
    too_few(test, 299, 300);
    proofrule_kit_add(&g_kit, 1, g_kit.runs[320]);
    too_few(test, 299, 300);
}

static void t_a_good_version_can_be_the_repaired_tree(ctest_t *test) {
    small_project(30, 29);
    proofrule_kit_good(&g_kit, 2, 1);
    proofrule_kit_proven(test, &g_kit, 30, 21);
}

static void t_a_small_project_needs_all_it_has_and_never_under_30(ctest_t *test) {
    static const small_row missing[] = {{100, 99, 100}, {30, 29, 30}, {29, 29, 30}, {1, 29, 30}, {300, 299, 300}, {301, 299, 300}};
    static const small_row enough[] = {{100, 100, 0}, {30, 30, 0}, {1, 30, 0}, {299, 299, 0}, {301, 300, 0}, {UINT32_MAX, 300, 0}};
    for (uint32_t row = 0; row < sizeof missing / sizeof missing[0]; row++) {
        small_project(missing[row].versions, missing[row].quiet);
        too_few(test, missing[row].quiet, missing[row].needed);
    }
    for (uint32_t row = 0; row < sizeof enough / sizeof enough[0]; row++) {
        small_project(enough[row].versions, enough[row].quiet);
        proofrule_kit_proven(test, &g_kit, enough[row].quiet, 20);
    }
}

static void t_a_find_never_lowers_the_need_under_30(ctest_t *test) {
    static const proofrule_run old_fault = {5000, OLD_KEY, PROOFRULE_GOOD, PROOFRULE_RED};
    small_project(31, 30);
    proofrule_kit_add(&g_kit, 1, old_fault);
    proofrule_kit_find(&g_kit, 5000);
    proofrule_kit_proven(test, &g_kit, 30, 20);
    small_project(30, 29);
    proofrule_kit_add(&g_kit, 1, old_fault);
    proofrule_kit_find(&g_kit, 5000);
    too_few(test, 29, 30);
}

static void t_more_finds_than_versions_still_need_30(ctest_t *test) {
    small_project(1, 30);
    proofrule_kit_add(&g_kit, 1, (proofrule_run){5000, OLD_KEY, PROOFRULE_GOOD, PROOFRULE_RED});
    proofrule_kit_add(&g_kit, 1, (proofrule_run){5001, OLD_KEY, PROOFRULE_GOOD, PROOFRULE_RED});
    proofrule_kit_find(&g_kit, 5000);
    proofrule_kit_find(&g_kit, 5001);
    proofrule_kit_proven(test, &g_kit, 30, 20);
}

static void t_a_find_that_was_not_run_changes_nothing(ctest_t *test) {
    proofrule_kit_proof(&g_kit);
    g_kit.question.versions = 300;
    proofrule_kit_find(&g_kit, 9999);
    proofrule_kit_proven(test, &g_kit, 300, 20);
    g_kit.question.count--;
    too_few(test, 299, 300);
    proofrule_kit_proof(&g_kit);
    g_kit.question.versions = 300;
    proofrule_kit_find(&g_kit, 1);
    proofrule_kit_proven(test, &g_kit, 300, 20);
    g_kit.question.count--;
    too_few(test, 299, 300);
}

CTEST_SUITE("proofrule_quiet",
            {"one_red_in_300_good_versions_is_no_proof", t_one_red_in_300_good_versions_is_no_proof},
            {"another_version_takes_the_place_of_a_real_find", t_another_version_takes_the_place_of_a_real_find},
            {"a_real_find_run_twice_is_one_version_less", t_a_real_find_run_twice_is_one_version_less},
            {"machine_failures_are_not_counted", t_machine_failures_are_not_counted},
            {"a_version_whose_machine_failed_can_run_again", t_a_version_whose_machine_failed_can_run_again},
            {"a_find_whose_machine_failed_was_not_run", t_a_find_whose_machine_failed_was_not_run},
            {"a_version_that_does_not_build_is_not_quiet", t_a_version_that_does_not_build_is_not_quiet},
            {"the_same_version_twice_is_one", t_the_same_version_twice_is_one},
            {"a_good_version_can_be_the_repaired_tree", t_a_good_version_can_be_the_repaired_tree},
            {"a_small_project_needs_all_it_has_and_never_under_30", t_a_small_project_needs_all_it_has_and_never_under_30},
            {"a_find_never_lowers_the_need_under_30", t_a_find_never_lowers_the_need_under_30},
            {"more_finds_than_versions_still_need_30", t_more_finds_than_versions_still_need_30},
            {"a_find_that_was_not_run_changes_nothing", t_a_find_that_was_not_run_changes_nothing})
