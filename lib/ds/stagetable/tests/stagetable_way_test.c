#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/stagetable/stagetable.h"
#include "lib/ds/stagetable/tests/stagetable_kit.h"

enum { WAY_MOST = 20 };

typedef struct way {
    stagetable_kind kind;
    stagetable_step stages[WAY_MOST];
} way;

static const way ways[] = {
    {STAGETABLE_FULL,
     {STAGETABLE_ANALYSIS, STAGETABLE_EXAMPLES, STAGETABLE_SYSTEMS, STAGETABLE_DESIGN, STAGETABLE_DESIGN_CHECK,
      STAGETABLE_DRAW, STAGETABLE_DRAWING_CHECK, STAGETABLE_LOOK_AT_DRAWINGS, STAGETABLE_EMPTY_MODULES,
      STAGETABLE_CRITICS, STAGETABLE_SPLIT, STAGETABLE_CHILDREN, STAGETABLE_READERS, STAGETABLE_LANDED,
      STAGETABLE_LIVE_FOR_ONE, STAGETABLE_EXAMPLE_RESULTS, STAGETABLE_APPROVAL, STAGETABLE_TO_MORE_PEOPLE,
      STAGETABLE_CLOSED}},
    {STAGETABLE_SMALL,
     {STAGETABLE_ANALYSIS, STAGETABLE_EXAMPLES, STAGETABLE_REPAIR, STAGETABLE_RULE_CHECK, STAGETABLE_READERS,
      STAGETABLE_LANDED, STAGETABLE_LIVE_FOR_ONE, STAGETABLE_EXAMPLE_RESULTS, STAGETABLE_APPROVAL,
      STAGETABLE_TO_MORE_PEOPLE, STAGETABLE_CLOSED}},
    {STAGETABLE_PART,
     {STAGETABLE_DESIGN, STAGETABLE_DESIGN_CHECK, STAGETABLE_EMPTY_MODULES, STAGETABLE_CRITICS,
      STAGETABLE_SPLIT, STAGETABLE_CHILDREN, STAGETABLE_BUILD, STAGETABLE_RULE_CHECK, STAGETABLE_READERS,
      STAGETABLE_LANDED, STAGETABLE_CLOSED}},
    {STAGETABLE_INCIDENT,
     {STAGETABLE_INVESTIGATE, STAGETABLE_NAME_THE_KIND, STAGETABLE_REPAIR_WITH_GUARD, STAGETABLE_READERS,
      STAGETABLE_LANDED, STAGETABLE_GUARD, STAGETABLE_CLOSED}},
    {STAGETABLE_INVESTIGATION,
     {STAGETABLE_INVESTIGATE, STAGETABLE_READERS, STAGETABLE_CLOSED}},
    {STAGETABLE_GOAL,
     {STAGETABLE_ANALYSIS, STAGETABLE_EXAMPLES, STAGETABLE_CHILDREN, STAGETABLE_APPROVAL, STAGETABLE_CLOSED}},
    {STAGETABLE_HELD_TEST,
     {STAGETABLE_INVESTIGATE, STAGETABLE_REPAIR, STAGETABLE_RULE_CHECK, STAGETABLE_READERS, STAGETABLE_LANDED,
      STAGETABLE_CLOSED}},
};

static void t_when_all_goes_well(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof ways / sizeof ways[0], STAGETABLE_KINDS - 1);
    for (size_t index = 0; index < sizeof ways / sizeof ways[0]; index++) {
        const stagetable *table = stagetable_of(ways[index].kind);
        stagetable_step stage = stagetable_kit_row(table, 0)->stage;
        for (uint32_t step = 0; ways[index].stages[step] != STAGETABLE_NOWHERE; step++) {
            CHECK_EQ_U64(test, stage, ways[index].stages[step]);
            stage = stagetable_next(table, stage, STAGETABLE_DONE);
        }
        CHECK_EQ_U64(test, stage, STAGETABLE_NOWHERE);
    }
}

static void t_r22_no_reader_before_the_rule_check(ctest_t *test) {
    static const stagetable_kind kinds[] = {STAGETABLE_SMALL, STAGETABLE_PART};
    for (size_t index = 0; index < sizeof kinds / sizeof kinds[0]; index++) {
        const stagetable *table = stagetable_of(kinds[index]);
        CHECK(test, stagetable_kit_only_through(table, STAGETABLE_READERS, STAGETABLE_RULE_CHECK));
        CHECK_EQ_U64(test, stagetable_next(table, table->work, STAGETABLE_DONE), STAGETABLE_RULE_CHECK);
        CHECK_EQ_U64(test, stagetable_row_of(table, STAGETABLE_RULE_CHECK)->worker, STAGETABLE_PROGRAM);
        CHECK_EQ_U64(test, stagetable_next(table, STAGETABLE_RULE_CHECK, STAGETABLE_BACK), table->work);
        for (uint32_t answer = STAGETABLE_BACK; answer < STAGETABLE_ANSWERS; answer++) {
            stagetable_step next = stagetable_next(table, STAGETABLE_RULE_CHECK, (stagetable_answer)answer);
            CHECK(test, next != STAGETABLE_READERS);
        }
    }
}

static void t_a_program_that_checked_nothing_leads_nowhere(ctest_t *test) {
    static const stagetable_step checks[] = {STAGETABLE_DESIGN_CHECK, STAGETABLE_DRAWING_CHECK, STAGETABLE_EMPTY_MODULES};
    const stagetable *full = stagetable_of(STAGETABLE_FULL);
    const stagetable *part = stagetable_of(STAGETABLE_PART);
    for (size_t index = 0; index < sizeof checks / sizeof checks[0]; index++) {
        CHECK_EQ_U64(test, stagetable_next(full, checks[index], STAGETABLE_NO_CHANGE), STAGETABLE_AGAIN);
        CHECK_EQ_U64(test, stagetable_next(full, checks[index], STAGETABLE_OUTSIDE_FAULT), STAGETABLE_AGAIN);
    }
    CHECK_EQ_U64(test, stagetable_next(part, STAGETABLE_RULE_CHECK, STAGETABLE_NO_CHANGE), STAGETABLE_AGAIN);
}

static void a_person_decides(ctest_t *test, const stagetable *table, stagetable_step stage, stagetable_step back) {
    stagetable_step onward = stagetable_next(table, stage, STAGETABLE_DONE);
    CHECK_EQ_U64(test, stagetable_kit_wait(table, stage, 1439), stage);
    CHECK_EQ_U64(test, stagetable_kit_wait(table, stage, 1440), onward);
    for (uint32_t answer = STAGETABLE_BACK; answer < STAGETABLE_ANSWERS; answer++) {
        stagetable_step expected = STAGETABLE_ASKS;
        if (answer == STAGETABLE_NO_CHANGE) expected = onward;
        if (answer == STAGETABLE_BACK || answer == STAGETABLE_IMPOSSIBLE) expected = back;
        CHECK_EQ_U64(test, stagetable_next(table, stage, (stagetable_answer)answer), expected);
    }
}

static void no_answer_skips_the_look(ctest_t *test, const stagetable *full) {
    for (uint32_t answer = 0; answer < STAGETABLE_ANSWERS; answer++) {
        stagetable_step drawn = stagetable_next(full, STAGETABLE_DRAW, (stagetable_answer)answer);
        stagetable_step checked = stagetable_next(full, STAGETABLE_DRAWING_CHECK, (stagetable_answer)answer);
        CHECK(test, !stagetable_is_stage(checked) || checked <= STAGETABLE_LOOK_AT_DRAWINGS);
        if (answer == STAGETABLE_NO_CHANGE) {
            CHECK_EQ_U64(test, drawn, STAGETABLE_EMPTY_MODULES);
        } else {
            CHECK(test, !stagetable_is_stage(drawn) || drawn <= STAGETABLE_DRAWING_CHECK);
        }
    }
}

static void t_r9_screens_wait_one_day(ctest_t *test) {
    static const stagetable_step drawings[] = {STAGETABLE_DRAW, STAGETABLE_DRAWING_CHECK, STAGETABLE_LOOK_AT_DRAWINGS};
    const stagetable *full = stagetable_of(STAGETABLE_FULL);
    CHECK_EQ_U64(test, stagetable_next(full, STAGETABLE_LOOK_AT_DRAWINGS, STAGETABLE_DONE), STAGETABLE_EMPTY_MODULES);
    a_person_decides(test, full, STAGETABLE_LOOK_AT_DRAWINGS, STAGETABLE_DRAW);
    no_answer_skips_the_look(test, full);
    CHECK(test, stagetable_kit_only_through(full, STAGETABLE_EMPTY_MODULES, STAGETABLE_DRAW));
    for (size_t index = 0; index < sizeof drawings / sizeof drawings[0]; index++) {
        for (uint32_t other = STAGETABLE_SPLIT; other <= STAGETABLE_CHILDREN; other++) {
            CHECK(test, stagetable_may_run(full, drawings[index], (stagetable_step)other, STAGETABLE_NO));
            CHECK(test, !stagetable_may_run(full, drawings[index], (stagetable_step)other, STAGETABLE_YES));
            CHECK(test, !stagetable_may_run(full, drawings[index], (stagetable_step)other, STAGETABLE_UNKNOWN));
        }
    }
}

static bool goes_beside(stagetable_kind kind, stagetable_step open, stagetable_step other, stagetable_says screen) {
    if (kind != STAGETABLE_FULL) return false;
    if (open == STAGETABLE_EXAMPLES) return other >= STAGETABLE_SYSTEMS && other <= STAGETABLE_CRITICS;
    if (open < STAGETABLE_DRAW || open > STAGETABLE_LOOK_AT_DRAWINGS) return false;
    if (other == STAGETABLE_SPLIT || other == STAGETABLE_CHILDREN) return screen == STAGETABLE_NO;
    return other == STAGETABLE_EMPTY_MODULES || other == STAGETABLE_CRITICS;
}

static void beside_is_right(ctest_t *test, stagetable_kind kind, stagetable_step open) {
    const stagetable *table = stagetable_of(kind);
    for (uint32_t other = STAGETABLE_ANALYSIS; other < STAGETABLE_STAGES; other++) {
        for (uint32_t screen = STAGETABLE_UNKNOWN; screen <= STAGETABLE_YES; screen++) {
            bool expected = goes_beside(kind, open, (stagetable_step)other, (stagetable_says)screen);
            CHECK(test, stagetable_may_run(table, open, (stagetable_step)other, (stagetable_says)screen) == expected);
        }
    }
}

static void t_only_this_goes_side_by_side(ctest_t *test) {
    for (uint32_t kind = STAGETABLE_FULL; kind < STAGETABLE_KINDS; kind++) {
        for (uint32_t open = STAGETABLE_ANALYSIS; open < STAGETABLE_STAGES; open++) {
            beside_is_right(test, (stagetable_kind)kind, (stagetable_step)open);
        }
    }
}

static void t_examples_let_the_design_go_on_and_hold_the_building(ctest_t *test) {
    static const way after[] = {{STAGETABLE_FULL, {STAGETABLE_SYSTEMS, STAGETABLE_CHILDREN}},
                                {STAGETABLE_SMALL, {STAGETABLE_REPAIR, STAGETABLE_REPAIR}},
                                {STAGETABLE_GOAL, {STAGETABLE_CHILDREN, STAGETABLE_CHILDREN}}};
    for (size_t index = 0; index < sizeof after / sizeof after[0]; index++) {
        const stagetable *table = stagetable_of(after[index].kind);
        CHECK_EQ_U64(test, stagetable_next(table, STAGETABLE_EXAMPLES, STAGETABLE_DONE), after[index].stages[0]);
        a_person_decides(test, table, STAGETABLE_EXAMPLES, STAGETABLE_ANALYSIS);
        CHECK(test, stagetable_kit_only_through(table, after[index].stages[0], STAGETABLE_EXAMPLES));
        CHECK(test, stagetable_kit_only_through(table, after[index].stages[1], STAGETABLE_EXAMPLES));
    }
    for (uint32_t other = STAGETABLE_SYSTEMS; other <= STAGETABLE_CRITICS; other++) {
        CHECK(test, stagetable_may_run(stagetable_of(STAGETABLE_FULL), STAGETABLE_EXAMPLES, (stagetable_step)other,
                                       STAGETABLE_YES));
    }
    for (uint32_t other = STAGETABLE_SPLIT; other < STAGETABLE_STAGES; other++) {
        CHECK(test, !stagetable_may_run(stagetable_of(STAGETABLE_FULL), STAGETABLE_EXAMPLES, (stagetable_step)other,
                                        STAGETABLE_NO));
    }
}

static void t_already_so_is_asked_with_the_examples(ctest_t *test) {
    static const stagetable_kind kinds[] = {STAGETABLE_FULL, STAGETABLE_SMALL, STAGETABLE_GOAL};
    const stagetable *full = stagetable_of(STAGETABLE_FULL);
    for (size_t index = 0; index < sizeof kinds / sizeof kinds[0]; index++) {
        const stagetable *table = stagetable_of(kinds[index]);
        CHECK_EQ_U64(test, stagetable_next(table, STAGETABLE_ANALYSIS, STAGETABLE_NO_CHANGE), STAGETABLE_EXAMPLES);
        CHECK(test, stagetable_kit_only_through(table, STAGETABLE_APPROVAL, STAGETABLE_EXAMPLES));
    }
    CHECK(test, stagetable_kit_only_through(full, STAGETABLE_DESIGN, STAGETABLE_SYSTEMS));
}

static void t_a_program_looks_at_the_drawings_before_a_person_does(ctest_t *test) {
    uint32_t found = 0;
    for (uint32_t kind = STAGETABLE_FULL; kind < STAGETABLE_KINDS; kind++) {
        const stagetable *table = stagetable_of((stagetable_kind)kind);
        if (stagetable_row_of(table, STAGETABLE_LOOK_AT_DRAWINGS) == NULL) continue;
        CHECK(test, stagetable_kit_only_through(table, STAGETABLE_LOOK_AT_DRAWINGS, STAGETABLE_DRAWING_CHECK));
        CHECK_EQ_U64(test, stagetable_row_of(table, STAGETABLE_DRAWING_CHECK)->worker, STAGETABLE_PROGRAM);
        CHECK_EQ_U64(test, stagetable_next(table, STAGETABLE_DRAWING_CHECK, STAGETABLE_BACK), STAGETABLE_DRAW);
        for (uint32_t answer = STAGETABLE_BACK; answer < STAGETABLE_ANSWERS; answer++) {
            stagetable_step next = stagetable_next(table, STAGETABLE_DRAWING_CHECK, (stagetable_answer)answer);
            CHECK(test, next != STAGETABLE_LOOK_AT_DRAWINGS);
        }
        found++;
    }
    CHECK_EQ_U64(test, found, 1);
}

static const char *check_of(stagetable_step stage) {
    switch (stage) {
        case STAGETABLE_DESIGN_CHECK:
            return "design";
        case STAGETABLE_DRAWING_CHECK:
            return "drawing";
        case STAGETABLE_EMPTY_MODULES:
            return "empty";
        case STAGETABLE_RULE_CHECK:
            return "rules";
        case STAGETABLE_EXAMPLE_RESULTS:
            return "examples";
        default:
            return NULL;
    }
}

static void row_is_right(ctest_t *test, const stagetable_row *row) {
    const char *check = check_of(row->stage);
    bool goes_on = row->stage == STAGETABLE_EXAMPLES || row->stage == STAGETABLE_LOOK_AT_DRAWINGS;
    CHECK(test, (row->worker == STAGETABLE_PROGRAM) == (check != NULL));
    CHECK(test, check == NULL || strcmp(row->doer, check) == 0);
    CHECK(test, (row->worker == STAGETABLE_PERSON) == (row->asker != STAGETABLE_NOBODY_ASKS));
    CHECK_EQ_U64(test, row->silence_minutes, goes_on ? 1440 : 0);
    CHECK(test, strlen(row->name) > 0);
    CHECK(test, strlen(row->doer) > 0);
    CHECK(test, row->gets != STAGETABLE_NO_PAPER);
}

static void t_five_checks_and_silence_only_for_two_questions(ctest_t *test) {
    for (uint32_t kind = STAGETABLE_FULL; kind < STAGETABLE_KINDS; kind++) {
        const stagetable *table = stagetable_of((stagetable_kind)kind);
        for (uint32_t index = 0; index < stagetable_kit_count(table); index++) {
            row_is_right(test, stagetable_kit_row(table, index));
        }
    }
}

CTEST_SUITE("stagetable_way",
            {"when_all_goes_well_the_stages_stand_in_this_order", t_when_all_goes_well},
            {"r22_no_reader_before_the_rule_check", t_r22_no_reader_before_the_rule_check},
            {"a_program_that_checked_nothing_leads_nowhere", t_a_program_that_checked_nothing_leads_nowhere},
            {"r9_screens_wait_one_day", t_r9_screens_wait_one_day},
            {"examples_let_the_design_go_on_and_hold_the_building", t_examples_let_the_design_go_on_and_hold_the_building},
            {"only_this_goes_side_by_side", t_only_this_goes_side_by_side},
            {"already_so_is_asked_with_the_examples", t_already_so_is_asked_with_the_examples},
            {"a_program_looks_at_the_drawings_before_a_person_does", t_a_program_looks_at_the_drawings_before_a_person_does},
            {"five_checks_and_silence_only_for_two_questions", t_five_checks_and_silence_only_for_two_questions})
