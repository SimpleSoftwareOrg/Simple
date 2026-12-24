#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/faultbook/faultbook.h"
#include "lib/ds/faultbook/tests/faultbook_kit.h"

enum { FIRST = 1, SECOND = 2, THIRD = 3, FOURTH = 4, FIFTH = 5, WRITERS = FAULTBOOK_KIT_WRITERS };
enum { KIND = FAULTBOOK_KIT_KIND, OTHER_KIND = FAULTBOOK_KIT_OTHER_KIND, FINDER = 77 };

static faultbook g_book;

static uint32_t fault_of(uint64_t fault, uint64_t kind) {
    faultbook_kit_open(&g_book, fault, 0);
    return faultbook_kit_kind(&g_book, fault, kind);
}

static void sweep_names(ctest_t *test, uint64_t first, uint64_t second) {
    const faultbook_kind *kind = faultbook_find_kind(&g_book, KIND);
    CHECK_EQ_U64(test, kind->sweep.faults[0], first);
    CHECK_EQ_U64(test, kind->sweep.faults[1], second);
    CHECK_EQ_U64(test, kind->sweep.writers[0], WRITERS + first);
    CHECK_EQ_U64(test, kind->sweep.writers[1], WRITERS + second);
}

static void t_the_second_of_a_kind_asks_for_one_sweep(ctest_t *test) {
    memset(&g_book, 0, sizeof g_book);
    CHECK(test, faultbook_find_kind(&g_book, KIND) == NULL);
    CHECK_EQ_U64(test, fault_of(FIRST, KIND), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_find_kind(&g_book, KIND)->state, FAULTBOOK_NEVER_SWEPT);
    CHECK_EQ_U64(test, faultbook_kit_swept(&g_book, KIND), FAULTBOOK_NO_SWEEP_WANTED);
    CHECK_EQ_U64(test, fault_of(SECOND, OTHER_KIND), FAULTBOOK_YES);
    CHECK_EQ_U64(test, fault_of(THIRD, KIND), FAULTBOOK_ASKS_FOR_A_SWEEP);
    CHECK_EQ_U64(test, faultbook_find_kind(&g_book, KIND)->state, FAULTBOOK_SWEEP_WANTED);
    sweep_names(test, FIRST, THIRD);
    CHECK_EQ_U64(test, fault_of(FOURTH, KIND), FAULTBOOK_YES);
    sweep_names(test, FIRST, THIRD);
    CHECK_EQ_U64(test, faultbook_find_kind(&g_book, KIND)->faults, THIRD);
    CHECK_EQ_U64(test, faultbook_find_kind(&g_book, OTHER_KIND)->state, FAULTBOOK_NEVER_SWEPT);
}

static void t_a_fault_after_a_finished_sweep_asks_again(ctest_t *test) {
    memset(&g_book, 0, sizeof g_book);
    fault_of(FIRST, KIND);
    fault_of(SECOND, KIND);
    CHECK_EQ_U64(test, faultbook_kit_swept(&g_book, KIND), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_find_kind(&g_book, KIND)->state, FAULTBOOK_SWEPT);
    CHECK_EQ_U64(test, faultbook_kit_swept(&g_book, KIND), FAULTBOOK_NO_SWEEP_WANTED);
    CHECK_EQ_U64(test, fault_of(THIRD, KIND), FAULTBOOK_ASKS_FOR_A_SWEEP);
    sweep_names(test, SECOND, THIRD);
    CHECK_EQ_U64(test, fault_of(FOURTH, KIND), FAULTBOOK_YES);
    faultbook_kit_swept(&g_book, KIND);
    CHECK_EQ_U64(test, fault_of(FIFTH, KIND), FAULTBOOK_ASKS_FOR_A_SWEEP);
    sweep_names(test, FOURTH, FIFTH);
    CHECK_EQ_U64(test, faultbook_kit_swept(&g_book, OTHER_KIND), FAULTBOOK_NO_SWEEP_WANTED);
}

static void t_a_kind_is_named_once(ctest_t *test) {
    memset(&g_book, 0, sizeof g_book);
    faultbook_kit_open(&g_book, FIRST, 0);
    CHECK_EQ_U64(test, faultbook_kit_kind(&g_book, FIRST, 0), FAULTBOOK_INCOMPLETE);
    CHECK_EQ_U64(test, faultbook_kit_kind(&g_book, FIRST, KIND), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_kit_kind(&g_book, FIRST, KIND), FAULTBOOK_KIND_KNOWN);
    CHECK_EQ_U64(test, faultbook_kit_kind(&g_book, FIRST, OTHER_KIND), FAULTBOOK_KIND_KNOWN);
    CHECK_EQ_U64(test, faultbook_find(&g_book, FIRST)->kind, KIND);
}

static void t_the_writer_and_the_tree_may_come_with_the_kind(ctest_t *test) {
    faultbook_fact fact = {.what = FAULTBOOK_KIND_NAMED, .fault = SECOND, .kind = KIND, .writer = FINDER};
    memset(&g_book, 0, sizeof g_book);
    fact.tree[FAULTBOOK_TREE_BYTES - 1] = FINDER;
    fault_of(FIRST, KIND);
    CHECK_EQ_U64(test, faultbook_find(&g_book, FIRST)->writer, WRITERS + FIRST);
    CHECK_EQ_U64(test, faultbook_find(&g_book, FIRST)->tree[0], 1);
    faultbook_kit_open(&g_book, SECOND, 0);
    CHECK_EQ_U64(test, faultbook_kit_try(&g_book, &fact), FAULTBOOK_ASKS_FOR_A_SWEEP);
    CHECK_EQ_U64(test, faultbook_find(&g_book, SECOND)->writer, FINDER);
    CHECK_EQ_MEM(test, faultbook_find(&g_book, SECOND)->tree, FAULTBOOK_TREE_BYTES, fact.tree, sizeof fact.tree);
    CHECK_EQ_U64(test, faultbook_find_kind(&g_book, KIND)->sweep.writers[1], FINDER);
}

CTEST_SUITE("faultbook_r11",
            {"the_second_of_a_kind_asks_for_one_sweep", t_the_second_of_a_kind_asks_for_one_sweep},
            {"a_fault_after_a_finished_sweep_asks_again", t_a_fault_after_a_finished_sweep_asks_again},
            {"a_kind_is_named_once", t_a_kind_is_named_once},
            {"the_writer_and_the_tree_may_come_with_the_kind", t_the_writer_and_the_tree_may_come_with_the_kind})
