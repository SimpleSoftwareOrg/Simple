#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/stagetable/stagetable.h"
#include "lib/ds/stagetable/tests/stagetable_kit.h"

enum { STEPS_MOST = 200, FAR = 64 };

static stagetable_kit_copy g_copy;

static void t_every_walk_ends(ctest_t *test) {
    for (uint32_t kind = STAGETABLE_FULL; kind < STAGETABLE_KINDS; kind++) {
        CHECK(test, stagetable_kit_walk_ends(stagetable_of((stagetable_kind)kind), STEPS_MOST));
        CHECK(test, !stagetable_kit_walk_ends(stagetable_of((stagetable_kind)kind), 2));
    }
}

static void t_a_ring_without_a_back_is_found(ctest_t *test) {
    stagetable_kit_take(&g_copy, STAGETABLE_PART);
    stagetable_kit_find(&g_copy, STAGETABLE_READERS)->follow[STAGETABLE_DONE] = STAGETABLE_BUILD;
    CHECK_EQ_U64(test, stagetable_sound(&g_copy.table).fault, STAGETABLE_SOUND);
    CHECK(test, !stagetable_kit_walk_ends(&g_copy.table, STEPS_MOST));
}

static void t_each_answer_leads_to_a_stage_or_a_reason(ctest_t *test) {
    for (uint32_t kind = STAGETABLE_FULL; kind < STAGETABLE_KINDS; kind++) {
        const stagetable *table = stagetable_of((stagetable_kind)kind);
        for (uint32_t index = 0; index < stagetable_kit_count(table); index++) {
            stagetable_step stage = stagetable_kit_row(table, index)->stage;
            for (uint32_t answer = 0; answer < STAGETABLE_ANSWERS; answer++) {
                stagetable_step next = stagetable_next(table, stage, (stagetable_answer)answer);
                bool reason = next >= STAGETABLE_CLOSED && next < STAGETABLE_STAYS;
                CHECK(test, stagetable_is_stage(next) ? stagetable_row_of(table, next) != NULL : reason);
            }
            CHECK_EQ_U64(test, stagetable_next(table, stage, STAGETABLE_QUESTION), STAGETABLE_ASKS);
        }
    }
}

static void t_the_same_answers_mean_the_same_for_every_agent(ctest_t *test) {
    for (uint32_t kind = STAGETABLE_FULL; kind < STAGETABLE_KINDS; kind++) {
        const stagetable *table = stagetable_of((stagetable_kind)kind);
        for (uint32_t index = 0; index < stagetable_kit_count(table); index++) {
            const stagetable_row *row = stagetable_kit_row(table, index);
            if (row->worker != STAGETABLE_AGENT) continue;
            CHECK_EQ_U64(test, row->follow[STAGETABLE_UP], STAGETABLE_GOES_UP);
            CHECK_EQ_U64(test, row->follow[STAGETABLE_WORK_FAULT], STAGETABLE_AGAIN);
            CHECK_EQ_U64(test, row->follow[STAGETABLE_OUTSIDE_FAULT], STAGETABLE_AGAIN);
            CHECK_EQ_U64(test, row->follow[STAGETABLE_LIMIT], STAGETABLE_RESTS);
        }
    }
}

static void t_what_is_not_in_the_table_leads_nowhere(ctest_t *test) {
    const stagetable *small = stagetable_of(STAGETABLE_SMALL);
    static const stagetable_step strangers[] = {STAGETABLE_NOWHERE, STAGETABLE_DESIGN, STAGETABLE_STAGES, STAGETABLE_CLOSED,
                                                STAGETABLE_THE_WORK};
    for (size_t index = 0; index < sizeof strangers / sizeof strangers[0]; index++) {
        CHECK(test, stagetable_row_of(small, strangers[index]) == NULL);
        CHECK_EQ_U64(test, stagetable_next(small, strangers[index], STAGETABLE_DONE), STAGETABLE_NOWHERE);
        CHECK_EQ_U64(test, stagetable_undone(small, strangers[index]), STAGETABLE_NOWHERE);
        CHECK_EQ_U64(test, stagetable_silence(small, strangers[index]), STAGETABLE_WAITS);
        CHECK(test, !stagetable_may_run(small, strangers[index], STAGETABLE_REPAIR, STAGETABLE_NO));
    }
    CHECK_EQ_U64(test, stagetable_next(small, STAGETABLE_REPAIR, STAGETABLE_ANSWERS), STAGETABLE_NOWHERE);
    CHECK_EQ_U64(test, stagetable_next(small, STAGETABLE_REPAIR, (stagetable_answer)FAR), STAGETABLE_NOWHERE);
    CHECK(test, !stagetable_may_run(small, STAGETABLE_EXAMPLES, STAGETABLE_NOWHERE, STAGETABLE_NO));
    CHECK(test, !stagetable_is_stage(STAGETABLE_NOWHERE) && !stagetable_is_stage(STAGETABLE_STAGES));
    CHECK(test, stagetable_is_stage(STAGETABLE_ANALYSIS) && stagetable_is_stage(STAGETABLE_GUARD));
}

CTEST_SUITE("stagetable_walk",
            {"every_walk_with_every_answer_ends_within_two_hundred_steps", t_every_walk_ends},
            {"a_ring_without_a_back_is_found", t_a_ring_without_a_back_is_found},
            {"each_answer_leads_to_a_stage_or_a_reason", t_each_answer_leads_to_a_stage_or_a_reason},
            {"the_same_answers_mean_the_same_for_every_agent", t_the_same_answers_mean_the_same_for_every_agent},
            {"what_is_not_in_the_table_leads_nowhere", t_what_is_not_in_the_table_leads_nowhere})
