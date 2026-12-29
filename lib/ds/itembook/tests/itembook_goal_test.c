#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/itembook/itembook.h"
#include "lib/ds/itembook/tests/itembook_kit.h"

enum { STEP = 101, UNKNOWN = 99 };

static itembook_item g_item;

static void refused(ctest_t *test, itembook_rc answer, itembook_rc wanted) {
    CHECK_EQ_U64(test, answer, wanted);
    CHECK(test, itembook_kit_unchanged());
}

static void open_four(void) {
    (void)itembook_kit_begin(KIT_FEW);
    for (uint64_t seq = 1; seq <= ITEMBOOK_GOALS_USUAL; seq++) (void)itembook_kit_goal(seq, 0);
}

static void t_r20_a_fifth_goal_names_the_one_that_is_parked(ctest_t *test) {
    open_four();
    itembook_kit_remember();
    refused(test, itembook_kit_goal(5, 0), ITEMBOOK_GOALS_FULL);
    CHECK_EQ_U64(test, itembook_kit_goal(5, 2), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_row(2)->parked, 1);
    CHECK_EQ_U64(test, itembook_kit_state_goals(), ITEMBOOK_GOALS_USUAL);
    CHECK_EQ_U64(test, itembook_kit_start(2, STEP), ITEMBOOK_GOAL_PARKED);
    CHECK_EQ_U64(test, itembook_kit_start(5, STEP), ITEMBOOK_APPLIED);
    itembook_kit_remember();
    refused(test, itembook_kit_goal(6, 0), ITEMBOOK_GOALS_FULL);
}

static void t_only_an_open_goal_can_be_parked(ctest_t *test) {
    const itembook *book = itembook_kit_begin(KIT_FEW);
    itembook_key parks = itembook_kit_key(1);
    (void)itembook_kit_goal(1, 0);
    (void)itembook_kit_goal(2, 0);
    (void)itembook_kit_goal(3, 0);
    (void)itembook_kit_open(4, 0);
    (void)itembook_kit_close(2);
    (void)itembook_kit_park(3);
    itembook_kit_remember();
    refused(test, itembook_kit_goal(5, UNKNOWN), ITEMBOOK_NO_SUCH_GOAL);
    refused(test, itembook_kit_goal(5, 2), ITEMBOOK_NO_SUCH_GOAL);
    refused(test, itembook_kit_goal(5, 4), ITEMBOOK_NO_SUCH_GOAL);
    refused(test, itembook_kit_goal(5, 3), ITEMBOOK_NO_SUCH_GOAL);
    g_item = itembook_kit_item(5, 0);
    refused(test, itembook_goal_opened(book, &g_item, &parks).rc, ITEMBOOK_NO_SUCH_GOAL);
    refused(test, itembook_kit_park(UNKNOWN), ITEMBOOK_NO_SUCH_ITEM);
    refused(test, itembook_kit_park(2), ITEMBOOK_ITEM_CLOSED);
    refused(test, itembook_kit_park(4), ITEMBOOK_NO_SUCH_GOAL);
    refused(test, itembook_kit_park(3), ITEMBOOK_NO_SUCH_GOAL);
}

static void t_a_parked_goal_holds_its_branch(ctest_t *test) {
    (void)itembook_kit_begin(KIT_FEW);
    CHECK_EQ_U64(test, itembook_kit_goal(1, 0), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_open(2, 1), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_open(3, 2), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_start(3, STEP), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_limit(3, 0, UINT32_MAX), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_park(1), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_start(2, STEP + 1), ITEMBOOK_GOAL_PARKED);
    CHECK_EQ_U64(test, itembook_kit_start(3, STEP + 2), ITEMBOOK_GOAL_PARKED);
    CHECK_EQ_U64(test, itembook_kit_asks(3), ITEMBOOK_ASKS_NOTHING);
    CHECK_EQ_U64(test, itembook_kit_end(3, STEP, ITEMBOOK_FAULT_OF_THE_WORK), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_row(3)->tries.work, 1);
    CHECK_EQ_U64(test, itembook_kit_resume(1, 0), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_asks(3), ITEMBOOK_ASKS_TOKENS);
    CHECK_EQ_U64(test, itembook_kit_start(2, STEP + 1), ITEMBOOK_APPLIED);
}

static void t_a_parked_goal_comes_back_into_a_free_place(ctest_t *test) {
    open_four();
    CHECK_EQ_U64(test, itembook_kit_goal(5, 1), ITEMBOOK_APPLIED);
    itembook_kit_remember();
    refused(test, itembook_kit_resume(1, 0), ITEMBOOK_GOALS_FULL);
    CHECK_EQ_U64(test, itembook_kit_resume(1, 3), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_row(3)->parked, 1);
    CHECK_EQ_U64(test, itembook_kit_state_goals(), ITEMBOOK_GOALS_USUAL);
    itembook_kit_remember();
    refused(test, itembook_kit_resume(2, 0), ITEMBOOK_NO_SUCH_GOAL);
}

static void t_a_closed_goal_frees_its_place(ctest_t *test) {
    open_four();
    CHECK_EQ_U64(test, itembook_kit_close(1), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_goal(5, 0), ITEMBOOK_APPLIED);
    itembook_kit_remember();
    refused(test, itembook_kit_goal(6, 0), ITEMBOOK_GOALS_FULL);
    CHECK_EQ_U64(test, itembook_kit_park(2), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_goal(6, 0), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_state_goals(), ITEMBOOK_GOALS_USUAL);
    CHECK_EQ_U64(test, itembook_kit_close(2), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_state_goals(), ITEMBOOK_GOALS_USUAL);
    itembook_kit_remember();
    refused(test, itembook_kit_goal(7, 0), ITEMBOOK_GOALS_FULL);
}

static void t_the_number_of_goals_is_a_setting(ctest_t *test) {
    (void)itembook_kit_begin(KIT_FEW);
    itembook_kit_goals_most(2);
    CHECK_EQ_U64(test, itembook_kit_goal(1, 0), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_goal(2, 0), ITEMBOOK_APPLIED);
    itembook_kit_remember();
    refused(test, itembook_kit_goal(3, 0), ITEMBOOK_GOALS_FULL);
    itembook_kit_goals_most(3);
    CHECK_EQ_U64(test, itembook_kit_goal(3, 0), ITEMBOOK_APPLIED);
    itembook_kit_goals_most(2);
    itembook_kit_remember();
    refused(test, itembook_kit_goal(4, 1), ITEMBOOK_GOALS_FULL);
}

static void t_a_note_is_never_ready(ctest_t *test) {
    (void)itembook_kit_begin(KIT_FEW);
    g_item = itembook_kit_item(1, 0);
    g_item.kind = ITEMBOOK_NOTE;
    g_item.title_length = 4;
    memcpy(g_item.title, "note", 4);
    CHECK_EQ_U64(test, itembook_kit_enter(&g_item).rc, ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, memcmp(itembook_kit_row(1)->item.title, "note", 4), 0);
    itembook_kit_remember();
    refused(test, itembook_kit_limit(1, 0, UINT32_MAX), ITEMBOOK_NEVER_READY);
    refused(test, itembook_kit_start(1, STEP), ITEMBOOK_NEVER_READY);
    CHECK_EQ_U64(test, itembook_kit_asks(1), ITEMBOOK_ASKS_NOTHING);
    CHECK_EQ_U64(test, itembook_kit_open(2, 1), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_start(2, STEP), ITEMBOOK_APPLIED);
}

CTEST_SUITE("itembook_goal",
            {"r20_a_fifth_goal_names_the_one_that_is_parked", t_r20_a_fifth_goal_names_the_one_that_is_parked},
            {"only_an_open_goal_can_be_parked", t_only_an_open_goal_can_be_parked},
            {"a_parked_goal_holds_its_branch", t_a_parked_goal_holds_its_branch},
            {"a_parked_goal_comes_back_into_a_free_place", t_a_parked_goal_comes_back_into_a_free_place},
            {"a_closed_goal_frees_its_place", t_a_closed_goal_frees_its_place},
            {"the_number_of_goals_is_a_setting", t_the_number_of_goals_is_a_setting},
            {"a_note_is_never_ready", t_a_note_is_never_ready})

