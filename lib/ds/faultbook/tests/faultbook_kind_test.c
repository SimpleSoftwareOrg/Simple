#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/faultbook/faultbook.h"
#include "lib/ds/faultbook/tests/faultbook_kit.h"

enum { FIRST = 1, SECOND = 2, THIRD = 3, FOURTH = 4, WRITERS = FAULTBOOK_KIT_WRITERS, FINDER = 77, YES = FAULTBOOK_KIT_ANSWER_YES };
enum { KIND = FAULTBOOK_KIT_KIND, OTHER_KIND = FAULTBOOK_KIT_OTHER_KIND, CHECK = FAULTBOOK_KIT_CHECK, UNKNOWN = 99 };

static const uint64_t NOW = FAULTBOOK_KIT_NOW;
static faultbook g_book;

static uint32_t fault_of(uint64_t fault, uint64_t kind) {
    (void)faultbook_kit_open(&g_book, fault, 0);
    return faultbook_kit_kind(&g_book, fault, kind);
}

static uint64_t faults_of(uint64_t kind) {
    return faultbook_find_kind(&g_book, kind)->faults;
}

static void t_another_name_leaves_the_old_kind(ctest_t *test) {
    faultbook_ask ask;
    memset(&g_book, 0, sizeof g_book);
    CHECK_EQ_U64(test, fault_of(FIRST, KIND), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_kit_kind(&g_book, FIRST, OTHER_KIND), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_find(&g_book, FIRST)->kind, OTHER_KIND);
    CHECK_EQ_U64(test, faults_of(KIND), 0);
    CHECK_EQ_U64(test, faults_of(OTHER_KIND), 1);
    CHECK_EQ_U64(test, fault_of(SECOND, KIND), FAULTBOOK_YES);
    CHECK(test, !faultbook_next_to_sweep(&g_book, NOW, &ask));
    CHECK_EQ_U64(test, fault_of(THIRD, OTHER_KIND), FAULTBOOK_ASKS_FOR_A_SWEEP);
    CHECK_EQ_U64(test, faultbook_kit_kind(&g_book, SECOND, OTHER_KIND), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faults_of(OTHER_KIND), THIRD);
    CHECK_EQ_U64(test, g_book.kind_count, 2);
}

static void t_the_same_name_again_is_no_second_of_a_kind(ctest_t *test) {
    memset(&g_book, 0, sizeof g_book);
    (void)faultbook_kit_open(&g_book, FIRST, 0);
    CHECK_EQ_U64(test, faultbook_kit_kind(&g_book, FIRST, 0), FAULTBOOK_INCOMPLETE);
    CHECK_EQ_U64(test, faultbook_kit_kind(&g_book, FIRST, KIND), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_kit_kind(&g_book, FIRST, KIND), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faults_of(KIND), 1);
    CHECK_EQ_U64(test, g_book.sweep_count, 0);
    CHECK_EQ_U64(test, fault_of(SECOND, KIND), FAULTBOOK_ASKS_FOR_A_SWEEP);
    (void)faultbook_kit_sweep(&g_book, FAULTBOOK_SWEEP_ASKED, FAULTBOOK_KIT_PROJECT, NOW);
    (void)faultbook_kit_sweep(&g_book, FAULTBOOK_SWEEP_FINISHED, FAULTBOOK_KIT_PROJECT, NOW);
    CHECK_EQ_U64(test, faultbook_kit_kind(&g_book, FIRST, KIND), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faults_of(KIND), 2);
}

static void t_a_new_name_keeps_the_answer(ctest_t *test) {
    memset(&g_book, 0, sizeof g_book);
    (void)faultbook_kit_repair(&g_book, FIRST, KIND, CHECK);
    (void)faultbook_kit_prove(&g_book, FIRST, CHECK);
    (void)faultbook_kit_land(&g_book, FIRST);
    (void)faultbook_kit_kind(&g_book, FIRST, OTHER_KIND);
    CHECK_EQ_U64(test, faultbook_may_close(&g_book, FIRST, NOW), FAULTBOOK_YES);
}

static void t_a_double_is_no_second_of_a_kind(ctest_t *test) {
    memset(&g_book, 0, sizeof g_book);
    fault_of(FIRST, KIND);
    (void)faultbook_kit_open(&g_book, SECOND, 0);
    CHECK_EQ_U64(test, faultbook_kit_double(&g_book, SECOND, FIRST), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_find(&g_book, SECOND)->how, FAULTBOOK_AS_DOUBLE);
    CHECK_EQ_U64(test, faultbook_find(&g_book, SECOND)->other, FIRST);
    CHECK_EQ_U64(test, faultbook_kit_kind(&g_book, SECOND, KIND), FAULTBOOK_ALREADY_CLOSED);
    CHECK_EQ_U64(test, faults_of(KIND), 1);
    CHECK_EQ_U64(test, g_book.held, 1);
    fault_of(THIRD, OTHER_KIND);
    (void)faultbook_kit_double(&g_book, THIRD, FIRST);
    CHECK_EQ_U64(test, faults_of(OTHER_KIND), 0);
    CHECK_EQ_U64(test, fault_of(FOURTH, OTHER_KIND), FAULTBOOK_YES);
}

static void t_a_double_names_a_fault_that_goes_on(ctest_t *test) {
    memset(&g_book, 0, sizeof g_book);
    for (uint64_t fault = FIRST; fault <= THIRD; fault++) (void)faultbook_kit_open(&g_book, fault, 0);
    CHECK_EQ_U64(test, faultbook_kit_double(&g_book, SECOND, 0), FAULTBOOK_NO_OTHER_FAULT);
    CHECK_EQ_U64(test, faultbook_kit_double(&g_book, SECOND, SECOND), FAULTBOOK_NO_OTHER_FAULT);
    CHECK_EQ_U64(test, faultbook_kit_double(&g_book, SECOND, UNKNOWN), FAULTBOOK_NO_OTHER_FAULT);
    CHECK_EQ_U64(test, faultbook_kit_double(&g_book, SECOND, FIRST), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_kit_double(&g_book, FIRST, SECOND), FAULTBOOK_NO_OTHER_FAULT);
    CHECK_EQ_U64(test, faultbook_kit_double(&g_book, THIRD, SECOND), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_find(&g_book, THIRD)->other, FIRST);
}

static void t_a_fault_that_was_none_is_no_second_of_a_kind(ctest_t *test) {
    memset(&g_book, 0, sizeof g_book);
    fault_of(FIRST, KIND);
    CHECK_EQ_U64(test, faultbook_kit_none(&g_book, FIRST, 0), FAULTBOOK_NO_YES);
    CHECK_EQ_U64(test, faultbook_kit_none(&g_book, FIRST, YES), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_find(&g_book, FIRST)->yes, YES);
    CHECK_EQ_U64(test, faultbook_find(&g_book, FIRST)->closed_us, NOW);
    CHECK_EQ_U64(test, g_book.held, 0);
    CHECK_EQ_U64(test, faults_of(KIND), 0);
    CHECK_EQ_U64(test, fault_of(SECOND, KIND), FAULTBOOK_YES);
}

static void t_the_writer_and_the_tree_may_come_with_the_kind(ctest_t *test) {
    faultbook_fact fact = {.what = FAULTBOOK_KIND_NAMED, .fault = SECOND, .kind = KIND, .writer = FINDER};
    faultbook_ask ask = {0};
    memset(&g_book, 0, sizeof g_book);
    fact.tree[FAULTBOOK_TREE_BYTES - 1] = FINDER;
    fault_of(FIRST, KIND);
    CHECK_EQ_U64(test, faultbook_find(&g_book, FIRST)->writer, WRITERS + FIRST);
    CHECK_EQ_U64(test, faultbook_find(&g_book, FIRST)->tree[0], 1);
    (void)faultbook_kit_open(&g_book, SECOND, 0);
    CHECK_EQ_U64(test, faultbook_kit_try(&g_book, &fact), FAULTBOOK_ASKS_FOR_A_SWEEP);
    CHECK_EQ_U64(test, faultbook_find(&g_book, SECOND)->writer, FINDER);
    CHECK_EQ_MEM(test, faultbook_find(&g_book, SECOND)->tree, FAULTBOOK_TREE_BYTES, fact.tree, sizeof fact.tree);
    CHECK(test, faultbook_next_to_sweep(&g_book, NOW, &ask));
    CHECK_EQ_U64(test, ask.pair[0].writer, WRITERS + FIRST);
    CHECK_EQ_U64(test, ask.pair[1].writer, FINDER);
    fact.writer++;
    CHECK_EQ_U64(test, faultbook_kit_try(&g_book, &fact), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_find(&g_book, SECOND)->writer, FINDER + 1);
}

CTEST_SUITE("faultbook_kind",
            {"another_name_leaves_the_old_kind", t_another_name_leaves_the_old_kind},
            {"the_same_name_again_is_no_second_of_a_kind", t_the_same_name_again_is_no_second_of_a_kind},
            {"a_new_name_keeps_the_answer", t_a_new_name_keeps_the_answer},
            {"a_double_is_no_second_of_a_kind", t_a_double_is_no_second_of_a_kind},
            {"a_double_names_a_fault_that_goes_on", t_a_double_names_a_fault_that_goes_on},
            {"a_fault_that_was_none_is_no_second_of_a_kind", t_a_fault_that_was_none_is_no_second_of_a_kind},
            {"the_writer_and_the_tree_may_come_with_the_kind", t_the_writer_and_the_tree_may_come_with_the_kind})
