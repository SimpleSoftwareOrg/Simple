#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/itemup/itemup.h"
#include "lib/ds/itemup/tests/itemup_kit.h"

static itemup_trouble start(void) {
    itemup_trouble trouble = itemup_kit_trouble(2);
    trouble.level.seq = 1;
    itemup_kit_twelve();
    itemup_kit_other_event(2);
    itemup_kit_rests(itemup_kit_agree(ITEMUP_RULE, ITEMUP_KIT_PERSON, true), 3);
    return trouble;
}

static void refuses(ctest_t *test, const itemup_trouble *trouble, itemup_word word) {
    const itemup_answer *answer = itemup_kit_redesign(trouble);
    CHECK_EQ_U64(test, answer->word, word);
    CHECK_EQ_U64(test, answer->count, 0);
    CHECK_EQ_U64(test, answer->question_count, 0);
}

static void refuses_both(ctest_t *test, const itemup_trouble *trouble, itemup_word word) {
    refuses(test, trouble, word);
    CHECK_EQ_U64(test, itemup_kit_raise(trouble)->word, word);
    CHECK_EQ_U64(test, itemup_kit_raise(trouble)->count, 0);
}

static void t_an_item_that_is_not_there_or_closed_has_no_problem(ctest_t *test) {
    itemup_trouble trouble = start();
    trouble.item.epoch = 1;
    refuses_both(test, &trouble, ITEMUP_NO_SUCH_ITEM);
    trouble.item = (itembook_key){0};
    refuses_both(test, &trouble, ITEMUP_NO_SUCH_ITEM);
    trouble.item.seq = 12;
    itemup_kit_close(12, ITEMBOOK_DONE);
    refuses_both(test, &trouble, ITEMUP_ITEM_CLOSED);
}

static void t_an_unknown_problem_is_refused(ctest_t *test) {
    itemup_trouble trouble = start();
    trouble.problem = (itemup_problem)0;
    refuses_both(test, &trouble, ITEMUP_UNKNOWN_PROBLEM);
    trouble.problem = (itemup_problem)(ITEMUP_FOLDER_NOT_GIVEN + 1);
    refuses_both(test, &trouble, ITEMUP_UNKNOWN_PROBLEM);
}

static void t_without_proof_a_new_design_moves_nothing(ctest_t *test) {
    itemup_trouble trouble = start();
    trouble.proof.kind = ITEMUP_NO_PROOF;
    refuses(test, &trouble, ITEMUP_ORDINARY_FAULT);
}

static void t_only_a_level_above_can_have_designed(ctest_t *test) {
    itemup_trouble trouble = start();
    const uint32_t wrong[] = {0, 2, 3, 5, 99};
    for (uint32_t index = 0; index < sizeof wrong / sizeof wrong[0]; index++) {
        trouble.level.seq = wrong[index];
        refuses(test, &trouble, ITEMUP_NOT_ABOVE);
    }
}

static void t_lists_that_name_nothing_are_refused(ctest_t *test) {
    itemup_trouble trouble = start();
    itemup_redesign *given = itemup_kit_given();
    const itemup_redesign right = *given;
    given->agreed_count = 0;
    refuses(test, &trouble, ITEMUP_WRONG_DESIGN);
    *given = right;
    refuses(test, &(itemup_trouble){.item = trouble.item, .problem = trouble.problem}, ITEMUP_ORDINARY_FAULT);
    CHECK_EQ_U64(test, itemup_kit_redesign(&trouble)->word, ITEMUP_SETTLED);
}

static void t_a_list_at_its_limit_is_read_and_a_longer_one_refused(ctest_t *test) {
    static itemup_place places[ITEMUP_ITEMS_MOST + 1];
    static itemup_agreed agreed[ITEMUP_AGREED_MOST + 1];
    static itemup_rest rests[ITEMUP_RESTS_MOST + 1];
    itemup_trouble trouble = start();
    itemup_redesign *given = itemup_kit_given();
    uint32_t *counts[] = {&given->place_count, &given->agreed_count, &given->rest_count};
    for (uint32_t index = 0; index <= ITEMUP_ITEMS_MOST; index++) places[index] = (itemup_place){.item = {.seq = index + 1}, .name = index};
    for (uint32_t index = 0; index <= ITEMUP_AGREED_MOST; index++) agreed[index] = (itemup_agreed){.kind = ITEMUP_RULE, .person = 1, .after = {1}};
    given->places = places;
    given->agreed = agreed;
    given->rests = rests;
    given->other_change = true;
    given->place_count = ITEMUP_ITEMS_MOST;
    given->agreed_count = ITEMUP_AGREED_MOST;
    given->rest_count = ITEMUP_RESTS_MOST;
    CHECK_EQ_U64(test, itemup_kit_redesign(&trouble)->word, ITEMUP_SETTLED);
    CHECK_EQ_U64(test, itemup_kit_redesign(&trouble)->question_count, ITEMUP_AGREED_MOST);
    for (uint32_t index = 0; index < sizeof counts / sizeof counts[0]; index++) {
        ++*counts[index];
        refuses(test, &trouble, ITEMUP_WRONG_DESIGN);
        --*counts[index];
    }
}

static void t_a_list_without_a_place_is_refused(ctest_t *test) {
    itemup_trouble trouble = start();
    itemup_redesign *given = itemup_kit_given();
    const itemup_redesign right = *given;
    given->places = NULL;
    refuses(test, &trouble, ITEMUP_WRONG_DESIGN);
    *given = right;
    given->agreed = NULL;
    refuses(test, &trouble, ITEMUP_WRONG_DESIGN);
    *given = right;
    given->rests = NULL;
    refuses(test, &trouble, ITEMUP_WRONG_DESIGN);
}

static void t_one_item_has_one_place(ctest_t *test) {
    itemup_trouble trouble = start();
    itemup_place twice[2] = {{.item = {.seq = 2}, .name = 1}, {.item = {.seq = 2}, .name = 2}};
    itemup_kit_given()->places = twice;
    itemup_kit_given()->place_count = 2;
    refuses(test, &trouble, ITEMUP_WRONG_DESIGN);
}

static void t_an_agreed_thing_of_an_unknown_kind_is_refused(ctest_t *test) {
    itemup_trouble trouble = start();
    (void)itemup_kit_agree((itemup_agreed_kind)(ITEMUP_MOCKUP + 1), 0, false);
    refuses(test, &trouble, ITEMUP_WRONG_DESIGN);
    trouble = start();
    (void)itemup_kit_agree((itemup_agreed_kind)0, 0, false);
    refuses(test, &trouble, ITEMUP_WRONG_DESIGN);
}

static void t_a_tree_of_designs_that_names_nothing_is_refused(ctest_t *test) {
    itemup_trouble trouble = start();
    itemup_kit_given()->after = NULL;
    refuses(test, &trouble, ITEMUP_WRONG_DESIGN);
}

static void t_a_level_cannot_take_itself_out(ctest_t *test) {
    itemup_trouble trouble = start();
    itemup_kit_leaves(1);
    refuses(test, &trouble, ITEMUP_WRONG_DESIGN);
    trouble = start();
    trouble.item.seq = 5;
    trouble.level.seq = 2;
    itemup_kit_leaves(1);
    refuses(test, &trouble, ITEMUP_WRONG_DESIGN);
}

static void t_nothing_is_written_into_the_book(ctest_t *test) {
    static itembook_state state;
    static itembook_row rows[12];
    itemup_trouble trouble = start();
    memcpy(&state, itemup_kit_book()->state, sizeof state);
    memcpy(rows, itemup_kit_book()->rows, sizeof rows);
    (void)itemup_kit_raise(&trouble);
    (void)itemup_kit_redesign(&trouble);
    CHECK(test, memcmp(&state, itemup_kit_book()->state, sizeof state) == 0);
    CHECK(test, memcmp(rows, itemup_kit_book()->rows, sizeof rows) == 0);
}

CTEST_SUITE("itemup_refuse",
            {"an_item_that_is_not_there_or_closed_has_no_problem", t_an_item_that_is_not_there_or_closed_has_no_problem},
            {"an_unknown_problem_is_refused", t_an_unknown_problem_is_refused},
            {"without_proof_a_new_design_moves_nothing", t_without_proof_a_new_design_moves_nothing},
            {"only_a_level_above_can_have_designed", t_only_a_level_above_can_have_designed},
            {"lists_that_name_nothing_are_refused", t_lists_that_name_nothing_are_refused},
            {"a_list_at_its_limit_is_read_and_a_longer_one_refused", t_a_list_at_its_limit_is_read_and_a_longer_one_refused},
            {"a_list_without_a_place_is_refused", t_a_list_without_a_place_is_refused},
            {"one_item_has_one_place", t_one_item_has_one_place},
            {"an_agreed_thing_of_an_unknown_kind_is_refused", t_an_agreed_thing_of_an_unknown_kind_is_refused},
            {"a_tree_of_designs_that_names_nothing_is_refused", t_a_tree_of_designs_that_names_nothing_is_refused},
            {"a_level_cannot_take_itself_out", t_a_level_cannot_take_itself_out},
            {"nothing_is_written_into_the_book", t_nothing_is_written_into_the_book})
