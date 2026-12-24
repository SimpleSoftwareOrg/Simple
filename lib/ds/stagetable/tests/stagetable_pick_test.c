#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/stagetable/stagetable.h"

enum { QUESTIONS = 5 };

static const stagetable_facts nothing = {STAGETABLE_NO, STAGETABLE_NO, STAGETABLE_NO, STAGETABLE_NO, STAGETABLE_NO};

static stagetable_facts one_says(uint32_t question, stagetable_says answer) {
    stagetable_says says[QUESTIONS] = {STAGETABLE_NO, STAGETABLE_NO, STAGETABLE_NO, STAGETABLE_NO, STAGETABLE_NO};
    says[question] = answer;
    return (stagetable_facts){says[0], says[1], says[2], says[3], says[4]};
}

static void t_unknown_is_a_yes(ctest_t *test) {
    static const stagetable_facts empty = {.event = STAGETABLE_UNKNOWN};
    for (uint32_t question = 0; question < QUESTIONS; question++) {
        stagetable_facts unknown = one_says(question, STAGETABLE_UNKNOWN);
        stagetable_facts yes = one_says(question, STAGETABLE_YES);
        CHECK_EQ_U64(test, stagetable_pick(&unknown), STAGETABLE_FULL);
        CHECK_EQ_U64(test, stagetable_pick(&yes), STAGETABLE_FULL);
    }
    CHECK_EQ_U64(test, stagetable_pick(&empty), STAGETABLE_FULL);
}

static void t_nothing_changes_means_small(ctest_t *test) {
    CHECK_EQ_U64(test, stagetable_pick(&nothing), STAGETABLE_SMALL);
}

static void moves(ctest_t *test, stagetable_place from, const stagetable_facts *facts, stagetable_place expected) {
    stagetable_place place = stagetable_grown(from, facts);
    CHECK_EQ_U64(test, place.kind, expected.kind);
    CHECK_EQ_U64(test, place.stage, expected.stage);
    CHECK(test, stagetable_row_of(stagetable_of(place.kind), place.stage) != NULL);
}

static void t_a_small_piece_that_changes_an_event_moves_to_full(ctest_t *test) {
    static const stagetable_step building[] = {STAGETABLE_REPAIR, STAGETABLE_RULE_CHECK, STAGETABLE_READERS};
    static const stagetable_step before[] = {STAGETABLE_ANALYSIS, STAGETABLE_EXAMPLES};
    stagetable_facts event = one_says(0, STAGETABLE_YES);
    for (size_t index = 0; index < sizeof building / sizeof building[0]; index++) {
        stagetable_place from = {STAGETABLE_SMALL, building[index]};
        moves(test, from, &event, (stagetable_place){STAGETABLE_FULL, STAGETABLE_SYSTEMS});
        moves(test, from, &nothing, from);
    }
    for (size_t index = 0; index < sizeof before / sizeof before[0]; index++) {
        stagetable_place from = {STAGETABLE_SMALL, before[index]};
        moves(test, from, &event, (stagetable_place){STAGETABLE_FULL, before[index]});
    }
}

static void t_what_has_landed_or_is_not_small_stays(ctest_t *test) {
    static const stagetable_place stays[] = {{STAGETABLE_SMALL, STAGETABLE_LANDED},
                                             {STAGETABLE_SMALL, STAGETABLE_TO_MORE_PEOPLE},
                                             {STAGETABLE_FULL, STAGETABLE_READERS},
                                             {STAGETABLE_PART, STAGETABLE_BUILD},
                                             {STAGETABLE_HELD_TEST, STAGETABLE_REPAIR}};
    stagetable_facts event = one_says(0, STAGETABLE_YES);
    for (size_t index = 0; index < sizeof stays / sizeof stays[0]; index++) {
        moves(test, stays[index], &event, stays[index]);
        moves(test, stays[index], &nothing, stays[index]);
    }
}

static void t_an_unknown_kind_has_no_table(ctest_t *test) {
    stagetable_place nowhere = {STAGETABLE_KINDS, STAGETABLE_REPAIR};
    stagetable_facts event = one_says(0, STAGETABLE_YES);
    CHECK(test, stagetable_of(STAGETABLE_NO_KIND) == NULL);
    CHECK(test, stagetable_of(STAGETABLE_KINDS) == NULL);
    CHECK_EQ_U64(test, stagetable_grown(nowhere, &event).kind, STAGETABLE_KINDS);
}

CTEST_SUITE("stagetable_pick",
            {"unknown_is_a_yes", t_unknown_is_a_yes},
            {"nothing_changes_means_small", t_nothing_changes_means_small},
            {"a_small_piece_that_changes_an_event_moves_to_full", t_a_small_piece_that_changes_an_event_moves_to_full},
            {"what_has_landed_or_is_not_small_stays", t_what_has_landed_or_is_not_small_stays},
            {"an_unknown_kind_has_no_table", t_an_unknown_kind_has_no_table})
