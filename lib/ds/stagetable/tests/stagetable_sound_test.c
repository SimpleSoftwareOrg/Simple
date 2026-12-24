#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/stagetable/stagetable.h"
#include "lib/ds/stagetable/tests/stagetable_kit.h"

static stagetable_kit_copy g_copy;

static void refused(ctest_t *test, stagetable_fault fault, stagetable_step stage) {
    stagetable_finding finding = stagetable_sound(&g_copy.table);
    CHECK_EQ_U64(test, finding.fault, fault);
    CHECK_EQ_U64(test, finding.stage, stage);
}

static void t_every_table_is_sound(ctest_t *test) {
    for (uint32_t kind = STAGETABLE_FULL; kind < STAGETABLE_KINDS; kind++) {
        CHECK_EQ_U64(test, stagetable_sound(stagetable_of((stagetable_kind)kind)).fault, STAGETABLE_SOUND);
        stagetable_kit_take(&g_copy, (stagetable_kind)kind);
        refused(test, STAGETABLE_SOUND, STAGETABLE_NOWHERE);
    }
}

static void t_an_answer_without_a_row(ctest_t *test) {
    for (uint32_t answer = 0; answer < STAGETABLE_ANSWERS; answer++) {
        stagetable_kit_take(&g_copy, STAGETABLE_SMALL);
        stagetable_kit_find(&g_copy, STAGETABLE_REPAIR)->follow[answer] = STAGETABLE_NOWHERE;
        refused(test, STAGETABLE_ANSWER_WITHOUT_ROW, STAGETABLE_REPAIR);
    }
    stagetable_kit_take(&g_copy, STAGETABLE_SMALL);
    stagetable_kit_find(&g_copy, STAGETABLE_REPAIR)->undone = STAGETABLE_NOWHERE;
    refused(test, STAGETABLE_ANSWER_WITHOUT_ROW, STAGETABLE_REPAIR);
}

static void t_a_stage_nobody_reaches(ctest_t *test) {
    stagetable_kit_take(&g_copy, STAGETABLE_INCIDENT);
    stagetable_kit_find(&g_copy, STAGETABLE_INVESTIGATE)->follow[STAGETABLE_DONE] = STAGETABLE_REPAIR_WITH_GUARD;
    refused(test, STAGETABLE_NOT_REACHED, STAGETABLE_NAME_THE_KIND);
}

static void t_a_stage_without_an_end(ctest_t *test) {
    stagetable_kit_take(&g_copy, STAGETABLE_INCIDENT);
    for (uint32_t answer = 0; answer < STAGETABLE_ANSWERS; answer++) {
        stagetable_kit_find(&g_copy, STAGETABLE_GUARD)->follow[answer] = STAGETABLE_STAYS;
    }
    refused(test, STAGETABLE_WITHOUT_END, STAGETABLE_INVESTIGATE);
    stagetable_kit_find(&g_copy, STAGETABLE_READERS)->follow[STAGETABLE_DONE] = STAGETABLE_CLOSED;
    refused(test, STAGETABLE_WITHOUT_END, STAGETABLE_GUARD);
}

static void t_a_person_asked_twice(ctest_t *test) {
    stagetable_kit_take(&g_copy, STAGETABLE_GOAL);
    stagetable_kit_find(&g_copy, STAGETABLE_EXAMPLES)->follow[STAGETABLE_NO_CHANGE] = STAGETABLE_APPROVAL;
    refused(test, STAGETABLE_ASKED_TWICE, STAGETABLE_EXAMPLES);
    stagetable_kit_find(&g_copy, STAGETABLE_APPROVAL)->gets = STAGETABLE_FINDINGS;
    refused(test, STAGETABLE_SOUND, STAGETABLE_NOWHERE);
    stagetable_kit_find(&g_copy, STAGETABLE_APPROVAL)->follow[STAGETABLE_OUTSIDE_FAULT] = STAGETABLE_AGAIN;
    refused(test, STAGETABLE_ASKED_TWICE, STAGETABLE_APPROVAL);
}

static void t_a_check_without_a_name(ctest_t *test) {
    stagetable_kit_take(&g_copy, STAGETABLE_PART);
    stagetable_kit_find(&g_copy, STAGETABLE_EMPTY_MODULES)->doer = "";
    refused(test, STAGETABLE_CHECK_WITHOUT_NAME, STAGETABLE_EMPTY_MODULES);
}

static void t_an_approval_by_silence(ctest_t *test) {
    stagetable_kit_take(&g_copy, STAGETABLE_FULL);
    stagetable_kit_find(&g_copy, STAGETABLE_APPROVAL)->silence_minutes = STAGETABLE_DAY_MINUTES;
    refused(test, STAGETABLE_SILENT_YES, STAGETABLE_APPROVAL);
}

static void t_another_system_that_is_silent(ctest_t *test) {
    stagetable_kit_take(&g_copy, STAGETABLE_INCIDENT);
    stagetable_kit_find(&g_copy, STAGETABLE_GUARD)->silence_minutes = 1;
    refused(test, STAGETABLE_SILENT_YES, STAGETABLE_GUARD);
}

static void t_a_row_that_leads_out_of_the_table(ctest_t *test) {
    static const stagetable_step wrong[] = {STAGETABLE_GUARD, STAGETABLE_STAGES, (stagetable_step)(STAGETABLE_THE_WORK + 1)};
    for (size_t index = 0; index < sizeof wrong / sizeof wrong[0]; index++) {
        stagetable_kit_take(&g_copy, STAGETABLE_FULL);
        stagetable_kit_find(&g_copy, STAGETABLE_DRAW)->follow[STAGETABLE_BACK] = wrong[index];
        refused(test, STAGETABLE_WRONG_SHAPE, STAGETABLE_DRAW);
        stagetable_kit_take(&g_copy, STAGETABLE_FULL);
        stagetable_kit_find(&g_copy, STAGETABLE_DRAW)->undone = wrong[index];
        refused(test, STAGETABLE_WRONG_SHAPE, STAGETABLE_DRAW);
        stagetable_kit_take(&g_copy, STAGETABLE_FULL);
        stagetable_kit_find(&g_copy, STAGETABLE_DRAW)->beside[STAGETABLE_BESIDE_MOST - 1] = wrong[index];
        refused(test, STAGETABLE_WRONG_SHAPE, STAGETABLE_DRAW);
        stagetable_kit_take(&g_copy, STAGETABLE_FULL);
        stagetable_kit_find(&g_copy, STAGETABLE_DRAW)->beside_without_screen[0] = wrong[index];
        refused(test, STAGETABLE_WRONG_SHAPE, STAGETABLE_DRAW);
    }
}

static void t_a_row_that_is_no_row(ctest_t *test) {
    stagetable_kit_take(&g_copy, STAGETABLE_FULL);
    g_copy.rows[1].stage = STAGETABLE_READERS;
    refused(test, STAGETABLE_WRONG_SHAPE, STAGETABLE_ANALYSIS);
    stagetable_kit_take(&g_copy, STAGETABLE_FULL);
    stagetable_kit_find(&g_copy, STAGETABLE_READERS)->worker = STAGETABLE_NO_WORKER;
    refused(test, STAGETABLE_WRONG_SHAPE, STAGETABLE_READERS);
    stagetable_kit_take(&g_copy, STAGETABLE_INVESTIGATION);
    g_copy.rows[2] = g_copy.rows[1];
    g_copy.table.own.count = 3;
    refused(test, STAGETABLE_WRONG_SHAPE, STAGETABLE_READERS);
}

static void t_the_work_must_be_a_stage_of_the_table(ctest_t *test) {
    static const stagetable_step wrong[] = {STAGETABLE_NOWHERE, STAGETABLE_BUILD, STAGETABLE_CLOSED, STAGETABLE_THE_WORK};
    for (size_t index = 0; index < sizeof wrong / sizeof wrong[0]; index++) {
        stagetable_kit_take(&g_copy, STAGETABLE_FULL);
        g_copy.table.work = wrong[index];
        refused(test, STAGETABLE_WRONG_SHAPE, STAGETABLE_NOWHERE);
    }
}

static void chain(uint32_t count) {
    stagetable_kit_take(&g_copy, STAGETABLE_INVESTIGATION);
    for (uint32_t index = count; index-- > 0;) {
        g_copy.rows[index] = g_copy.rows[0];
        g_copy.rows[index].stage = (stagetable_step)(index + 1);
        for (uint32_t answer = 0; answer < STAGETABLE_ANSWERS; answer++) {
            g_copy.rows[index].follow[answer] = index + 1 < count ? (stagetable_step)(index + 2) : STAGETABLE_CLOSED;
        }
    }
    g_copy.table.own.count = count;
    g_copy.table.work = STAGETABLE_ANALYSIS;
}

static void t_a_table_has_one_to_twenty_four_rows(ctest_t *test) {
    chain(1);
    refused(test, STAGETABLE_SOUND, STAGETABLE_NOWHERE);
    chain(STAGETABLE_ROWS_MOST);
    refused(test, STAGETABLE_SOUND, STAGETABLE_NOWHERE);
    chain(STAGETABLE_KIT_ROOM);
    refused(test, STAGETABLE_WRONG_SHAPE, STAGETABLE_NOWHERE);
    g_copy.table.own.count = STAGETABLE_ROWS_MOST;
    g_copy.table.last.count = 1;
    refused(test, STAGETABLE_WRONG_SHAPE, STAGETABLE_NOWHERE);
    g_copy.table.last.count = UINT32_MAX;
    refused(test, STAGETABLE_WRONG_SHAPE, STAGETABLE_NOWHERE);
    g_copy.table.last.count = 1;
    g_copy.table.own.count = 0;
    refused(test, STAGETABLE_WRONG_SHAPE, STAGETABLE_NOWHERE);
}

CTEST_SUITE("stagetable_sound",
            {"every_table_is_sound", t_every_table_is_sound},
            {"an_answer_without_a_row_is_refused", t_an_answer_without_a_row},
            {"a_stage_nobody_reaches_is_refused", t_a_stage_nobody_reaches},
            {"a_stage_without_an_end_is_refused", t_a_stage_without_an_end},
            {"a_person_asked_twice_is_refused", t_a_person_asked_twice},
            {"a_check_without_a_name_is_refused", t_a_check_without_a_name},
            {"an_approval_by_silence_is_refused", t_an_approval_by_silence},
            {"another_system_never_ends_by_silence", t_another_system_that_is_silent},
            {"a_row_that_leads_out_of_the_table_is_refused", t_a_row_that_leads_out_of_the_table},
            {"a_row_that_is_no_row_is_refused", t_a_row_that_is_no_row},
            {"the_work_must_be_a_stage_of_the_table", t_the_work_must_be_a_stage_of_the_table},
            {"a_table_has_one_to_twenty_four_rows", t_a_table_has_one_to_twenty_four_rows})
