#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/stagetable/stagetable.h"
#include "lib/ds/stagetable/tests/stagetable_kit.h"

typedef void (*table_check)(ctest_t *test, const stagetable *table);

static uint32_t each_with(ctest_t *test, stagetable_step stage, table_check check) {
    uint32_t found = 0;
    for (uint32_t kind = STAGETABLE_FULL; kind < STAGETABLE_KINDS; kind++) {
        const stagetable *table = stagetable_of((stagetable_kind)kind);
        if (stagetable_row_of(table, stage) == NULL) continue;
        check(test, table);
        found++;
    }
    return found;
}

static void never_silent(ctest_t *test, const stagetable *table) {
    CHECK_EQ_U64(test, stagetable_silence(table, STAGETABLE_APPROVAL), STAGETABLE_WAITS);
    CHECK_EQ_U64(test, stagetable_kit_wait(table, STAGETABLE_APPROVAL, STAGETABLE_KIT_YEAR_MINUTES), STAGETABLE_APPROVAL);
    CHECK_EQ_U64(test, stagetable_row_of(table, STAGETABLE_APPROVAL)->worker, STAGETABLE_PERSON);
}

static void t_r3_approval_never_goes_on_by_silence(ctest_t *test) {
    CHECK_EQ_U64(test, each_with(test, STAGETABLE_APPROVAL, never_silent), 3);
}

static void only_after_the_approval(ctest_t *test, const stagetable *table) {
    CHECK(test, stagetable_kit_only_through(table, STAGETABLE_TO_MORE_PEOPLE, STAGETABLE_APPROVAL));
    CHECK_EQ_U64(test, stagetable_next(table, STAGETABLE_APPROVAL, STAGETABLE_DONE), STAGETABLE_TO_MORE_PEOPLE);
    CHECK(test, stagetable_undone(table, STAGETABLE_APPROVAL) != STAGETABLE_TO_MORE_PEOPLE);
    for (uint32_t answer = STAGETABLE_BACK; answer < STAGETABLE_ANSWERS; answer++) {
        stagetable_step next = stagetable_next(table, STAGETABLE_APPROVAL, (stagetable_answer)answer);
        CHECK_EQ_U64(test, next, answer == STAGETABLE_BACK ? STAGETABLE_OFF_AGAIN : STAGETABLE_ASKS);
    }
    for (uint32_t index = 0; index < stagetable_kit_count(table); index++) {
        stagetable_step open = stagetable_kit_row(table, index)->stage;
        for (uint32_t other = STAGETABLE_LANDED; other <= STAGETABLE_TO_MORE_PEOPLE; other++) {
            CHECK(test, !stagetable_may_run(table, open, (stagetable_step)other, STAGETABLE_NO));
        }
    }
}

static void t_r21_nothing_reaches_others_before_the_approval(ctest_t *test) {
    CHECK_EQ_U64(test, each_with(test, STAGETABLE_TO_MORE_PEOPLE, only_after_the_approval), 2);
}

static void only_its_word_ends_it(ctest_t *test, const stagetable *table, stagetable_step stage) {
    for (uint32_t answer = STAGETABLE_BACK; answer < STAGETABLE_NO_CHANGE; answer++) {
        stagetable_step next = stagetable_next(table, stage, (stagetable_answer)answer);
        CHECK(test, !stagetable_is_stage(next) || next == table->work);
    }
}

static void live_by_itself(ctest_t *test, const stagetable *table) {
    only_its_word_ends_it(test, table, STAGETABLE_LANDED);
    only_its_word_ends_it(test, table, STAGETABLE_LIVE_FOR_ONE);
    CHECK_EQ_U64(test, stagetable_next(table, STAGETABLE_READERS, STAGETABLE_DONE), STAGETABLE_LANDED);
    CHECK_EQ_U64(test, stagetable_next(table, STAGETABLE_LANDED, STAGETABLE_DONE), STAGETABLE_LIVE_FOR_ONE);
    CHECK_EQ_U64(test, stagetable_next(table, STAGETABLE_LANDED, STAGETABLE_NO_CHANGE), STAGETABLE_LIVE_FOR_ONE);
    CHECK_EQ_U64(test, stagetable_next(table, STAGETABLE_LIVE_FOR_ONE, STAGETABLE_DONE), STAGETABLE_EXAMPLE_RESULTS);
    CHECK_EQ_U64(test, stagetable_next(table, STAGETABLE_LIVE_FOR_ONE, STAGETABLE_NO_CHANGE), STAGETABLE_APPROVAL);
    CHECK_EQ_U64(test, stagetable_next(table, STAGETABLE_LIVE_FOR_ONE, STAGETABLE_WORK_FAULT), table->work);
    CHECK_EQ_U64(test, stagetable_next(table, STAGETABLE_EXAMPLE_RESULTS, STAGETABLE_DONE), STAGETABLE_APPROVAL);
    CHECK_EQ_U64(test, stagetable_row_of(table, STAGETABLE_LIVE_FOR_ONE)->worker, STAGETABLE_OTHER_SYSTEM);
    CHECK_EQ_U64(test, stagetable_row_of(table, STAGETABLE_APPROVAL)->asker, STAGETABLE_RELEASE_ASKS_WHEN_IT_RUNS);
}

static void t_it_goes_live_for_one_without_a_question(ctest_t *test) {
    CHECK_EQ_U64(test, each_with(test, STAGETABLE_LIVE_FOR_ONE, live_by_itself), 2);
}

static void off_first(ctest_t *test, const stagetable *table) {
    static const stagetable_step live[] = {STAGETABLE_EXAMPLE_RESULTS, STAGETABLE_APPROVAL, STAGETABLE_TO_MORE_PEOPLE};
    for (size_t index = 0; index < sizeof live / sizeof live[0]; index++) {
        CHECK_EQ_U64(test, stagetable_next(table, live[index], STAGETABLE_BACK), STAGETABLE_OFF_AGAIN);
        for (uint32_t answer = 0; answer < STAGETABLE_ANSWERS; answer++) {
            stagetable_step next = stagetable_next(table, live[index], (stagetable_answer)answer);
            CHECK(test, next >= STAGETABLE_APPROVAL && next != STAGETABLE_GOES_UP);
        }
    }
    CHECK_EQ_U64(test, stagetable_next(table, STAGETABLE_OFF_AGAIN, STAGETABLE_DONE), table->work);
    CHECK_EQ_U64(test, stagetable_next(table, STAGETABLE_OFF_AGAIN, STAGETABLE_NO_CHANGE), table->work);
    for (uint32_t answer = STAGETABLE_BACK; answer < STAGETABLE_NO_CHANGE; answer++) {
        CHECK(test, !stagetable_is_stage(stagetable_next(table, STAGETABLE_OFF_AGAIN, (stagetable_answer)answer)));
    }
}

static void t_send_back_switches_it_off_first(ctest_t *test) {
    CHECK_EQ_U64(test, each_with(test, STAGETABLE_OFF_AGAIN, off_first), 2);
}

static void closed_at_the_end(ctest_t *test, const stagetable *table) {
    for (uint32_t index = 0; index < stagetable_kit_count(table); index++) {
        stagetable_step stage = stagetable_kit_row(table, index)->stage;
        CHECK(test, stagetable_undone(table, stage) != STAGETABLE_CLOSED);
        for (uint32_t answer = 0; answer < STAGETABLE_ANSWERS; answer++) {
            bool all_have_it = answer == STAGETABLE_DONE || answer == STAGETABLE_NO_CHANGE;
            bool closes = stagetable_next(table, stage, (stagetable_answer)answer) == STAGETABLE_CLOSED;
            CHECK(test, closes == (stage == STAGETABLE_TO_MORE_PEOPLE && all_have_it));
        }
    }
}

static void t_it_is_closed_only_when_all_have_it(ctest_t *test) {
    CHECK_EQ_U64(test, each_with(test, STAGETABLE_TO_MORE_PEOPLE, closed_at_the_end), 2);
}

static void t_only_a_person_closes_a_goal(ctest_t *test) {
    const stagetable *goal = stagetable_of(STAGETABLE_GOAL);
    for (uint32_t index = 0; index < stagetable_kit_count(goal); index++) {
        stagetable_step stage = stagetable_kit_row(goal, index)->stage;
        CHECK(test, stagetable_undone(goal, stage) != STAGETABLE_CLOSED);
        for (uint32_t answer = 0; answer < STAGETABLE_ANSWERS; answer++) {
            bool closes = stagetable_next(goal, stage, (stagetable_answer)answer) == STAGETABLE_CLOSED;
            CHECK(test, closes == (stage == STAGETABLE_APPROVAL && answer == STAGETABLE_DONE));
        }
    }
}

static stagetable_step lost_goes_to(stagetable_kind kind, stagetable_step stage) {
    const stagetable *table = stagetable_of(kind);
    if (stagetable_row_of(table, stage) == NULL) return STAGETABLE_NOWHERE;
    if (kind == STAGETABLE_FULL && stage == STAGETABLE_READERS) return STAGETABLE_CHILDREN;
    if (kind == STAGETABLE_GOAL && stage == STAGETABLE_APPROVAL) return STAGETABLE_CHILDREN;
    bool landed = stage >= STAGETABLE_LANDED && stage <= STAGETABLE_TO_MORE_PEOPLE;
    return landed || stage == STAGETABLE_GUARD ? table->work : STAGETABLE_STAYS;
}

static void t_what_is_lost_again_goes_back_to_the_work(ctest_t *test) {
    for (uint32_t kind = STAGETABLE_FULL; kind < STAGETABLE_KINDS; kind++) {
        for (uint32_t index = STAGETABLE_ANALYSIS; index < STAGETABLE_STAGES; index++) {
            stagetable_step stage = (stagetable_step)index;
            stagetable_step lost = stagetable_undone(stagetable_of((stagetable_kind)kind), stage);
            CHECK_EQ_U64(test, lost, lost_goes_to((stagetable_kind)kind, stage));
        }
    }
    CHECK_EQ_U64(test, stagetable_of(STAGETABLE_FULL)->work, STAGETABLE_DESIGN);
    CHECK_EQ_U64(test, stagetable_of(STAGETABLE_SMALL)->work, STAGETABLE_REPAIR);
    CHECK_EQ_U64(test, stagetable_undone(stagetable_of(STAGETABLE_PART), STAGETABLE_LANDED), STAGETABLE_BUILD);
    CHECK_EQ_U64(test, stagetable_undone(stagetable_of(STAGETABLE_INCIDENT), STAGETABLE_GUARD), STAGETABLE_REPAIR_WITH_GUARD);
    CHECK_EQ_U64(test, stagetable_undone(stagetable_of(STAGETABLE_HELD_TEST), STAGETABLE_LANDED), STAGETABLE_REPAIR);
}

static void t_r23_an_incident_waits_for_its_guard(ctest_t *test) {
    const stagetable *table = stagetable_of(STAGETABLE_INCIDENT);
    CHECK_EQ_U64(test, stagetable_next(table, STAGETABLE_LANDED, STAGETABLE_DONE), STAGETABLE_GUARD);
    CHECK_EQ_U64(test, stagetable_kit_wait(table, STAGETABLE_GUARD, STAGETABLE_KIT_YEAR_MINUTES), STAGETABLE_GUARD);
    CHECK_EQ_U64(test, stagetable_row_of(table, STAGETABLE_GUARD)->worker, STAGETABLE_OTHER_SYSTEM);
    CHECK_EQ_U64(test, stagetable_next(table, STAGETABLE_GUARD, STAGETABLE_DONE), STAGETABLE_CLOSED);
    for (uint32_t index = 0; index < stagetable_kit_count(table); index++) {
        stagetable_step stage = stagetable_kit_row(table, index)->stage;
        for (uint32_t answer = 0; answer < STAGETABLE_ANSWERS; answer++) {
            bool closes = stagetable_next(table, stage, (stagetable_answer)answer) == STAGETABLE_CLOSED;
            bool guarded = answer == STAGETABLE_DONE || answer == STAGETABLE_NO_CHANGE;
            CHECK(test, closes == (stage == STAGETABLE_GUARD && guarded));
        }
    }
}

CTEST_SUITE("stagetable_last",
            {"r3_approval_never_goes_on_by_silence", t_r3_approval_never_goes_on_by_silence},
            {"r21_nothing_reaches_others_before_the_approval", t_r21_nothing_reaches_others_before_the_approval},
            {"it_goes_live_for_one_without_a_question", t_it_goes_live_for_one_without_a_question},
            {"send_back_switches_it_off_first", t_send_back_switches_it_off_first},
            {"it_is_closed_only_when_all_have_it", t_it_is_closed_only_when_all_have_it},
            {"only_a_person_closes_a_goal", t_only_a_person_closes_a_goal},
            {"what_is_lost_again_goes_back_to_the_work", t_what_is_lost_again_goes_back_to_the_work},
            {"r23_an_incident_waits_for_its_guard", t_r23_an_incident_waits_for_its_guard})
