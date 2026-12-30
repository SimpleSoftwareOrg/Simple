#include <stdio.h>
#include <string.h>

#include "apps/club/app/tests/club_hand_matrix.h"
#include "ctest/ctest.h"

static hand_matrix_world judged_world;

static void judged_open(int64_t due_in_s) {
    memset(&judged_world, 0, sizeof judged_world);
    memset(&club_life_telegram, 0, sizeof club_life_telegram);
    judged_world.due_utc = club_life_wall() + due_in_s;
}

static void judged_send(club_life_side answer) {
    club_life_asked *asked = &club_life_telegram.asked[club_life_telegram.sends];
    asked->answer = answer;
    (void)snprintf(asked->body, sizeof asked->body, "%s", "{\"text\":\"Cobalt Night first line\"}");
    club_life_telegram.sends += 1u;
}

static hand_matrix_cell judged_cell(hand_matrix_wait wait_kind, hand_matrix_way way) {
    return (hand_matrix_cell){.wait_kind = wait_kind, .first_way = way};
}

static void judged_nothing_left(ctest_t *test) {
    const hand_matrix_cell cell = judged_cell(HAND_WAIT_DUE_OFF, HAND_WAY_MANUAL);
    judged_open(0);
    judged_send(CLUB_LIFE_SIDE_429_WAIT);
    hand_matrix_left_mark_held();
    CHECK_EQ_U64(test, hand_matrix_left_judge_held(&cell), 0u);
    hand_matrix_left_mark_back(&cell, &judged_world);
    CHECK_EQ_U64(test, hand_matrix_left_judge(&judged_world), 0u);
}

static void judged_left_while_held(ctest_t *test) {
    for (uint32_t way = 0u; way < HAND_WAYS_COUNT; way++) {
        const hand_matrix_cell cell = judged_cell(HAND_WAIT_PLANNED, (hand_matrix_way)way);
        judged_open(600);
        hand_matrix_left_mark_held();
        judged_send(CLUB_LIFE_SIDE_429_WAIT);
        CHECK_EQ_U64(test, hand_matrix_left_judge_held(&cell), way == HAND_WAY_PAUSE_429 ? 0u : (uint32_t)HAND_FAULT_LEFT_WHILE_HELD);
    }
}

static void judged_change_while_held(ctest_t *test) {
    const hand_matrix_cell cell = judged_cell(HAND_WAIT_EDIT_OFF, HAND_WAY_SWITCH_OFF);
    judged_open(0);
    hand_matrix_left_mark_held();
    club_life_telegram.edits += 1u;
    CHECK_EQ_U64(test, hand_matrix_left_judge_held(&cell), HAND_FAULT_LEFT_WHILE_HELD);
    hand_matrix_left_mark_held();
    CHECK_EQ_U64(test, hand_matrix_left_judge_held(&cell), 0u);
    club_life_telegram.deletes += 1u;
    CHECK_EQ_U64(test, hand_matrix_left_judge_held(&cell), HAND_FAULT_LEFT_WHILE_HELD);
}

static void judged_second_way_holds(ctest_t *test) {
    hand_matrix_cell cell = judged_cell(HAND_WAIT_DUE_429, HAND_WAY_PAUSE_429);
    cell.second_way = HAND_WAY_KEY_GONE;
    judged_open(0);
    hand_matrix_left_mark_held();
    judged_send(CLUB_LIFE_SIDE_WELL);
    cell.pair_mode = 1u;
    CHECK_EQ_U64(test, hand_matrix_left_judge_held(&cell), HAND_FAULT_LEFT_WHILE_HELD);
    cell.pair_mode = 2u;
    CHECK_EQ_U64(test, hand_matrix_left_judge_held(&cell), 0u);
}

static void judged_left_after_hand(ctest_t *test) {
    const hand_matrix_cell due = judged_cell(HAND_WAIT_DUE_429, HAND_WAY_DESK);
    const hand_matrix_cell planned = judged_cell(HAND_WAIT_PLANNED, HAND_WAY_MANUAL);
    judged_open(600);
    hand_matrix_left_mark_back(&due, &judged_world);
    judged_send(CLUB_LIFE_SIDE_WELL);
    CHECK_EQ_U64(test, hand_matrix_left_judge(&judged_world), HAND_FAULT_LEFT_AFTER_HAND);
    judged_open(600);
    hand_matrix_left_mark_back(&planned, &judged_world);
    judged_send(CLUB_LIFE_SIDE_WELL);
    CHECK_EQ_U64(test, hand_matrix_left_judge(&judged_world), 0u);
    judged_open(0);
    hand_matrix_left_mark_back(&planned, &judged_world);
    judged_send(CLUB_LIFE_SIDE_WELL);
    CHECK_EQ_U64(test, hand_matrix_left_judge(&judged_world), HAND_FAULT_LEFT_AFTER_HAND);
}

static void judged_left_after_withdraw(ctest_t *test) {
    const hand_matrix_cell cell = judged_cell(HAND_WAIT_WITHDRAWN_NEW, HAND_WAY_SWITCH_OFF);
    judged_open(600);
    judged_world.is_withdrawn = 1u;
    hand_matrix_left_mark_held();
    hand_matrix_left_mark_back(&cell, &judged_world);
    CHECK_EQ_U64(test, hand_matrix_left_judge(&judged_world), 0u);
    judged_send(CLUB_LIFE_SIDE_LOST);
    CHECK_EQ_U64(test, hand_matrix_left_judge(&judged_world), HAND_FAULT_LEFT_AFTER_WITHDRAW);
}

static void judged_sent_twice(ctest_t *test) {
    const hand_matrix_cell cell = judged_cell(HAND_WAIT_DUE_OFF, HAND_WAY_SWITCH_OFF);
    judged_open(0);
    hand_matrix_left_mark_back(&cell, &judged_world);
    judged_send(CLUB_LIFE_SIDE_WELL);
    judged_send(CLUB_LIFE_SIDE_429);
    CHECK_EQ_U64(test, hand_matrix_left_judge(&judged_world), 0u);
    judged_send(CLUB_LIFE_SIDE_LOST);
    CHECK_EQ_U64(test, hand_matrix_left_judge(&judged_world), HAND_FAULT_SENT_TWICE);
}

CTEST_SUITE("club_hand_matrix_judge",
            {"nothing_left", judged_nothing_left},
            {"left_while_held", judged_left_while_held},
            {"change_while_held", judged_change_while_held},
            {"second_way_holds", judged_second_way_holds},
            {"left_after_hand", judged_left_after_hand},
            {"left_after_withdraw", judged_left_after_withdraw},
            {"sent_twice", judged_sent_twice})
