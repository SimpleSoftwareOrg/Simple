#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/pickrule/pickrule.h"
#include "lib/ds/pickrule/tests/pickrule_kit.h"

static pickrule_kit g_kit;

static void takes_north(ctest_t *test) {
    pickrule_kit_choose(&g_kit);
    CHECK_EQ_U64(test, g_kit.answer.account, KIT_ANA_OLDEST);
    CHECK_EQ_U64(test, g_kit.answer.model, KIT_NORTH_MODEL);
    CHECK_EQ_U64(test, g_kit.answer.program, KIT_NORTH_PROGRAM);
    CHECK_EQ_U64(test, g_kit.answer.rung_row, 0);
}

static void takes_south(ctest_t *test) {
    pickrule_kit_choose(&g_kit);
    CHECK_EQ_U64(test, g_kit.answer.account, KIT_ANA_SOUTH);
    CHECK_EQ_U64(test, g_kit.answer.model, KIT_SOUTH_MODEL);
    CHECK_EQ_U64(test, g_kit.answer.program, KIT_SOUTH_PROGRAM);
    CHECK_EQ_U64(test, g_kit.answer.rung_row, 1);
}

static void waits(ctest_t *test, int64_t minutes) {
    pickrule_kit_choose(&g_kit);
    CHECK_EQ_U64(test, g_kit.answer.account, 0);
    CHECK_EQ_U64(test, g_kit.answer.reason, PICKRULE_WAITS);
    CHECK_EQ_U64(test, g_kit.answer.again_known, minutes != 0);
    CHECK_EQ_I64(test, g_kit.answer.again_us, minutes == 0 ? 0 : KIT_NOW_US + minutes * KIT_MINUTE_US);
}

static void the_first_row_that_may_start_is_taken(ctest_t *test) {
    pickrule_kit_fill(&g_kit);
    takes_north(test);
    CHECK_EQ_U64(test, g_kit.answer.refused_count, 0);
}

static void another_vendor_takes_over_when_the_first_is_empty(ctest_t *test) {
    pickrule_kit_fill(&g_kit);
    pickrule_kit_empty(&g_kit, KIT_AT_OLDEST, 5);
    takes_south(test);
    CHECK_EQ_U64(test, g_kit.answer.reason, PICKRULE_TOOK_OLDEST);
    CHECK_EQ_U64(test, g_kit.answer.refused_count, 1);
    CHECK_EQ_U64(test, g_kit.answer.refused[0].account, KIT_ANA_OLDEST);
    CHECK_EQ_U64(test, g_kit.answer.refused[0].reason, PICKRULE_NO_ROOM);
    CHECK(test, !g_kit.answer.again_known);
    CHECK_EQ_I64(test, g_kit.answer.again_us, 0);
}

static void the_wait_names_the_earliest_reset(ctest_t *test) {
    pickrule_kit_fill(&g_kit);
    pickrule_kit_empty(&g_kit, KIT_AT_NEWER, 1);
    pickrule_kit_empty(&g_kit, KIT_AT_OLDEST, 5);
    pickrule_kit_empty(&g_kit, KIT_AT_SOUTH, 3);
    waits(test, 3);
    CHECK_EQ_U64(test, g_kit.answer.refused_count, 2);
    CHECK_EQ_U64(test, g_kit.answer.refused[1].rung_row, 1);
    pickrule_kit_empty(&g_kit, KIT_AT_OLDEST, 2);
    waits(test, 2);
}

static void a_wait_without_a_reset_has_no_time(ctest_t *test) {
    pickrule_kit_fill(&g_kit);
    pickrule_kit_empty(&g_kit, KIT_AT_OLDEST, 0);
    pickrule_kit_empty(&g_kit, KIT_AT_SOUTH, 3);
    waits(test, 3);
    g_kit.accounts[KIT_AT_SOUTH].reset_known = false;
    waits(test, 0);
}

static void a_refusal_by_a_rule_has_no_time(ctest_t *test) {
    pickrule_kit_fill(&g_kit);
    pickrule_kit_empty(&g_kit, KIT_AT_OLDEST, 5);
    pickrule_kit_empty(&g_kit, KIT_AT_SOUTH, 3);
    g_kit.rungs[1].program = KIT_NORTH_PROGRAM;
    waits(test, 5);
    g_kit.rungs[0].program = KIT_SOUTH_PROGRAM;
    pickrule_kit_choose(&g_kit);
    CHECK_EQ_U64(test, g_kit.answer.reason, PICKRULE_NOTHING_FITS);
    CHECK(test, !g_kit.answer.again_known);
}

static void a_free_lower_rung_is_not_taken(ctest_t *test) {
    static const pickrule_work works[] = {PICKRULE_PLAIN, PICKRULE_HARD};
    pickrule_kit_fill(&g_kit);
    pickrule_kit_empty(&g_kit, KIT_AT_OLDEST, 5);
    for (uint32_t index = 0; index < sizeof works / sizeof works[0]; index++) {
        g_kit.question.work = works[index];
        g_kit.rungs[0].work = works[index];
        g_kit.rungs[1].work = works[index];
        g_kit.rungs[1].rung = KIT_RUNG - 1;
        waits(test, 5);
        CHECK_EQ_U64(test, g_kit.answer.refused_count, 1);
        g_kit.rungs[1].rung = KIT_RUNG + 1;
        waits(test, 5);
    }
}

static void only_rows_of_the_job_and_the_class_count(ctest_t *test) {
    pickrule_kit_fill(&g_kit);
    g_kit.rungs[0].job = KIT_JOB + 1;
    takes_south(test);
    g_kit.rungs[1].work = PICKRULE_PLAIN;
    pickrule_kit_choose(&g_kit);
    CHECK_EQ_U64(test, g_kit.answer.account, 0);
    CHECK_EQ_U64(test, g_kit.answer.reason, PICKRULE_NO_RUNG);
    CHECK_EQ_U64(test, g_kit.answer.refused_count, 0);
    g_kit.question.work = PICKRULE_PLAIN;
    takes_south(test);
}

static void an_unknown_class_is_hard(ctest_t *test) {
    pickrule_kit_fill(&g_kit);
    g_kit.rungs[0].work = PICKRULE_PLAIN;
    g_kit.question.work = (pickrule_work)0;
    takes_south(test);
}

static void sixteen_refusals_are_named_and_the_rest_counted(ctest_t *test) {
    pickrule_kit_fill(&g_kit);
    pickrule_kit_empty(&g_kit, KIT_AT_OLDEST, 9);
    pickrule_kit_empty(&g_kit, KIT_AT_SOUTH, 4);
    for (uint32_t row = 1; row < KIT_ROWS_MOST; row++) g_kit.rungs[row] = g_kit.rungs[0];
    g_kit.rungs[KIT_ROWS_MOST - 1].vendor = KIT_SOUTH;
    g_kit.rungs[KIT_ROWS_MOST - 1].program = KIT_SOUTH_PROGRAM;
    g_kit.rows.rung_count = PICKRULE_REFUSED_MOST;
    waits(test, 9);
    CHECK_EQ_U64(test, g_kit.answer.refused_count, PICKRULE_REFUSED_MOST);
    CHECK_EQ_U64(test, g_kit.answer.refused_more, 0);
    CHECK_EQ_U64(test, g_kit.answer.refused[PICKRULE_REFUSED_MOST - 1].rung_row, PICKRULE_REFUSED_MOST - 1);
    g_kit.rows.rung_count = KIT_ROWS_MOST;
    waits(test, 4);
    CHECK_EQ_U64(test, g_kit.answer.refused_count, PICKRULE_REFUSED_MOST);
    CHECK_EQ_U64(test, g_kit.answer.refused_more, KIT_ROWS_MOST - PICKRULE_REFUSED_MOST);
}

CTEST_SUITE("pickrule_order",
            {"the_first_row_that_may_start_is_taken", the_first_row_that_may_start_is_taken},
            {"another_vendor_takes_over_when_the_first_is_empty", another_vendor_takes_over_when_the_first_is_empty},
            {"the_wait_names_the_earliest_reset", the_wait_names_the_earliest_reset},
            {"a_wait_without_a_reset_has_no_time", a_wait_without_a_reset_has_no_time},
            {"a_refusal_by_a_rule_has_no_time", a_refusal_by_a_rule_has_no_time},
            {"a_free_lower_rung_is_not_taken", a_free_lower_rung_is_not_taken},
            {"only_rows_of_the_job_and_the_class_count", only_rows_of_the_job_and_the_class_count},
            {"an_unknown_class_is_hard", an_unknown_class_is_hard},
            {"sixteen_refusals_are_named_and_the_rest_counted", sixteen_refusals_are_named_and_the_rest_counted})
