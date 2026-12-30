#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/faultbook/faultbook.h"
#include "lib/ds/faultbook/tests/faultbook_kit.h"

enum { FIRST = 1, SECOND = 2, THIRD = 3, FOURTH = 4, FIFTH = 5, WRITERS = FAULTBOOK_KIT_WRITERS };
enum { KIND = FAULTBOOK_KIT_KIND, OTHER_KIND = FAULTBOOK_KIT_OTHER_KIND, HERE = FAULTBOOK_KIT_PROJECT, THERE = FAULTBOOK_KIT_OTHER_PROJECT };

static const uint64_t NOW = FAULTBOOK_KIT_NOW;
static const uint64_t DAY = FAULTBOOK_DAY_US;
static faultbook g_book;

static uint32_t fault_in(uint64_t fault, uint64_t kind, uint32_t project) {
    faultbook_fact fact = faultbook_kit_opening(fault, 0);
    fact.project = project;
    (void)faultbook_kit_try(&g_book, &fact);
    return faultbook_kit_kind(&g_book, fault, kind);
}

static uint32_t fault_of(uint64_t fault, uint64_t kind) {
    return fault_in(fault, kind, HERE);
}

static uint32_t asked(uint32_t project, uint64_t now_us) {
    return faultbook_kit_sweep(&g_book, FAULTBOOK_SWEEP_ASKED, project, now_us);
}

static uint32_t finished(uint32_t project) {
    return faultbook_kit_sweep(&g_book, FAULTBOOK_SWEEP_FINISHED, project, NOW);
}

static uint32_t lost(uint32_t project) {
    return faultbook_kit_sweep(&g_book, FAULTBOOK_SWEEP_NOT_TAKEN, project, NOW);
}

static uint32_t state_in(uint32_t project) {
    return faultbook_find_sweep(&g_book, KIND, project)->state;
}

static void next_is(ctest_t *test, uint32_t project, uint64_t first, uint64_t second) {
    faultbook_ask ask = {0};
    CHECK(test, faultbook_next_to_sweep(&g_book, NOW, &ask));
    CHECK_EQ_U64(test, ask.kind, KIND);
    CHECK_EQ_U64(test, ask.project, project);
    CHECK_EQ_U64(test, ask.pair[0].fault, first);
    CHECK_EQ_U64(test, ask.pair[1].fault, second);
    CHECK_EQ_U64(test, ask.pair[0].writer, WRITERS + first);
    CHECK_EQ_U64(test, ask.pair[1].writer, WRITERS + second);
    CHECK_EQ_U64(test, ask.pair[1].item.seq, second);
}

static bool asks_for_nothing(uint64_t now_us) {
    faultbook_ask ask;
    return !faultbook_next_to_sweep(&g_book, now_us, &ask);
}

static void t_the_second_of_a_kind_asks_for_one_sweep(ctest_t *test) {
    memset(&g_book, 0, sizeof g_book);
    CHECK(test, faultbook_find_kind(&g_book, KIND) == NULL);
    CHECK_EQ_U64(test, fault_of(FIRST, KIND), FAULTBOOK_YES);
    CHECK(test, faultbook_find_sweep(&g_book, KIND, HERE) == NULL);
    CHECK_EQ_U64(test, asked(HERE, NOW), FAULTBOOK_NO_SWEEP_WANTED);
    CHECK_EQ_U64(test, finished(HERE), FAULTBOOK_NO_SWEEP_OUT);
    CHECK_EQ_U64(test, fault_of(SECOND, OTHER_KIND), FAULTBOOK_YES);
    CHECK_EQ_U64(test, fault_of(THIRD, KIND), FAULTBOOK_ASKS_FOR_A_SWEEP);
    CHECK_EQ_U64(test, fault_of(FOURTH, KIND), FAULTBOOK_YES);
    next_is(test, HERE, FIRST, THIRD);
    CHECK_EQ_U64(test, finished(HERE), FAULTBOOK_NO_SWEEP_OUT);
    CHECK_EQ_U64(test, asked(HERE, NOW), FAULTBOOK_YES);
    CHECK_EQ_U64(test, state_in(HERE), FAULTBOOK_SWEEP_OUT);
    CHECK_EQ_U64(test, asked(HERE, NOW + DAY), FAULTBOOK_NO_SWEEP_WANTED);
    CHECK_EQ_U64(test, fault_of(FIFTH, KIND), FAULTBOOK_YES);
    CHECK(test, asks_for_nothing(NOW + DAY));
    CHECK_EQ_U64(test, g_book.sweep_count, 1);
}

static void t_a_fault_after_a_finished_sweep_asks_again(ctest_t *test) {
    memset(&g_book, 0, sizeof g_book);
    fault_of(FIRST, KIND);
    fault_of(SECOND, KIND);
    asked(HERE, NOW);
    CHECK_EQ_U64(test, finished(HERE), FAULTBOOK_YES);
    CHECK_EQ_U64(test, state_in(HERE), FAULTBOOK_SWEEP_OVER);
    CHECK_EQ_U64(test, finished(HERE), FAULTBOOK_NO_SWEEP_OUT);
    CHECK(test, asks_for_nothing(NOW + DAY));
    CHECK_EQ_U64(test, fault_of(THIRD, KIND), FAULTBOOK_ASKS_FOR_A_SWEEP);
    next_is(test, HERE, FIRST, THIRD);
    asked(HERE, NOW);
    CHECK_EQ_U64(test, faultbook_find_sweep(&g_book, KIND, HERE)->round, 2);
    CHECK_EQ_U64(test, fault_of(FOURTH, KIND), FAULTBOOK_YES);
}

static void t_two_projects_two_sweeps(ctest_t *test) {
    memset(&g_book, 0, sizeof g_book);
    fault_in(FIRST, KIND, HERE);
    CHECK_EQ_U64(test, fault_in(SECOND, KIND, THERE), FAULTBOOK_ASKS_FOR_A_SWEEP);
    CHECK_EQ_U64(test, g_book.sweep_count, 2);
    next_is(test, THERE, FIRST, SECOND);
    asked(THERE, NOW);
    next_is(test, HERE, FIRST, SECOND);
    asked(HERE, NOW);
    CHECK_EQ_U64(test, finished(THERE), FAULTBOOK_YES);
    CHECK_EQ_U64(test, state_in(HERE), FAULTBOOK_SWEEP_OUT);
    CHECK_EQ_U64(test, fault_in(THIRD, KIND, HERE), FAULTBOOK_YES);
    CHECK_EQ_U64(test, finished(HERE), FAULTBOOK_YES);
    CHECK_EQ_U64(test, fault_in(FOURTH, KIND, THERE), FAULTBOOK_ASKS_FOR_A_SWEEP);
    next_is(test, THERE, FIRST, FOURTH);
    CHECK_EQ_U64(test, state_in(HERE), FAULTBOOK_SWEEP_OVER);
}

static void t_a_lost_sweep_is_asked_again_after_a_day(ctest_t *test) {
    memset(&g_book, 0, sizeof g_book);
    fault_of(FIRST, KIND);
    fault_of(SECOND, KIND);
    CHECK_EQ_U64(test, lost(HERE), FAULTBOOK_NO_SWEEP_OUT);
    asked(HERE, NOW);
    CHECK_EQ_U64(test, lost(HERE), FAULTBOOK_YES);
    CHECK_EQ_U64(test, state_in(HERE), FAULTBOOK_SWEEP_LOST);
    CHECK_EQ_U64(test, fault_of(THIRD, KIND), FAULTBOOK_YES);
    CHECK(test, asks_for_nothing(NOW + DAY - 1));
    CHECK(test, asks_for_nothing(NOW - 1));
    CHECK_EQ_U64(test, asked(HERE, NOW + DAY - 1), FAULTBOOK_NO_SWEEP_WANTED);
    CHECK(test, !asks_for_nothing(NOW + DAY));
    CHECK_EQ_U64(test, asked(HERE, NOW + DAY), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_find_sweep(&g_book, KIND, HERE)->second, THIRD);
    CHECK_EQ_U64(test, faultbook_find_sweep(&g_book, KIND, HERE)->round, 2);
    CHECK_EQ_U64(test, state_in(HERE), FAULTBOOK_SWEEP_OUT);
}

static void t_a_lost_sweep_rests_while_no_fault_lies_in_its_project(ctest_t *test) {
    faultbook_ask ask = {0};
    memset(&g_book, 0, sizeof g_book);
    fault_in(FIRST, KIND, THERE);
    fault_in(SECOND, KIND, HERE);
    asked(HERE, NOW);
    asked(THERE, NOW);
    lost(THERE);
    (void)faultbook_kit_kind(&g_book, FIRST, OTHER_KIND);
    CHECK(test, asks_for_nothing(NOW + DAY));
    CHECK_EQ_U64(test, fault_in(THIRD, KIND, HERE), FAULTBOOK_YES);
    CHECK(test, asks_for_nothing(NOW + DAY));
    CHECK_EQ_U64(test, fault_in(FOURTH, KIND, THERE), FAULTBOOK_YES);
    fault_in(FIFTH, KIND, HERE);
    CHECK(test, faultbook_next_to_sweep(&g_book, NOW + DAY, &ask));
    CHECK_EQ_U64(test, ask.project, THERE);
    CHECK_EQ_U64(test, ask.pair[0].fault, SECOND);
    CHECK_EQ_U64(test, ask.pair[1].fault, FOURTH);
}

static void t_a_pair_is_made_of_the_faults_that_still_have_the_kind(ctest_t *test) {
    memset(&g_book, 0, sizeof g_book);
    for (uint64_t fault = FIRST; fault <= FOURTH; fault++) fault_of(fault, KIND);
    (void)faultbook_kit_kind(&g_book, SECOND, OTHER_KIND);
    next_is(test, HERE, FIRST, FOURTH);
    (void)faultbook_kit_kind(&g_book, FIRST, OTHER_KIND + 1);
    next_is(test, HERE, THIRD, FOURTH);
    (void)faultbook_kit_double(&g_book, FOURTH, THIRD);
    CHECK(test, asks_for_nothing(NOW));
    CHECK_EQ_U64(test, asked(HERE, NOW), FAULTBOOK_NO_SWEEP_WANTED);
}

CTEST_SUITE("faultbook_r11",
            {"the_second_of_a_kind_asks_for_one_sweep", t_the_second_of_a_kind_asks_for_one_sweep},
            {"a_fault_after_a_finished_sweep_asks_again", t_a_fault_after_a_finished_sweep_asks_again},
            {"two_projects_two_sweeps", t_two_projects_two_sweeps},
            {"a_lost_sweep_is_asked_again_after_a_day", t_a_lost_sweep_is_asked_again_after_a_day},
            {"a_lost_sweep_rests_while_no_fault_lies_in_its_project", t_a_lost_sweep_rests_while_no_fault_lies_in_its_project},
            {"a_pair_is_made_of_the_faults_that_still_have_the_kind", t_a_pair_is_made_of_the_faults_that_still_have_the_kind})
