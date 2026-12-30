#include "apps/club/app/tests/club_hand_matrix.h"
#include "ctest/ctest.h"

static void hand_matrix_hand_run_wait(ctest_t *test, hand_matrix_wait wait_kind, hand_matrix_way way) {
    hand_matrix_tally local = {0};
    for (uint32_t back = 0u; back < HAND_BACKS_COUNT; back++) {
        hand_matrix_cell cell = {
            .wait_kind = wait_kind,
            .first_way = way,
            .back_when = (hand_matrix_back)back,
            .verbose = 0u
        };
        CHECK_EQ_U64(test, hand_matrix_run_cell(&cell, &local, NULL, 0u), 0u);
    }
    hand_matrix_print_summary(hand_matrix_wait_name(wait_kind), &local);
}

static void hand_matrix_hand_planned_manual(ctest_t *test) {
    hand_matrix_hand_run_wait(test, HAND_WAIT_PLANNED_HAND, HAND_WAY_MANUAL);
}

static void hand_matrix_hand_withdrawn_new_manual(ctest_t *test) {
    hand_matrix_hand_run_wait(test, HAND_WAIT_WITHDRAWN_NEW, HAND_WAY_MANUAL);
}

static void hand_matrix_hand_withdrawn_new_desk(ctest_t *test) {
    hand_matrix_hand_run_wait(test, HAND_WAIT_WITHDRAWN_NEW, HAND_WAY_DESK);
}

static void hand_matrix_hand_withdrawn_new_disabled(ctest_t *test) {
    hand_matrix_hand_run_wait(test, HAND_WAIT_WITHDRAWN_NEW, HAND_WAY_DISABLED);
}

static void hand_matrix_hand_withdrawn_new_switch_off(ctest_t *test) {
    hand_matrix_hand_run_wait(test, HAND_WAIT_WITHDRAWN_NEW, HAND_WAY_SWITCH_OFF);
}

static void hand_matrix_hand_withdrawn_new_pause(ctest_t *test) {
    hand_matrix_hand_run_wait(test, HAND_WAIT_WITHDRAWN_NEW, HAND_WAY_PAUSE_429);
}

static void hand_matrix_hand_withdrawn_old_manual(ctest_t *test) {
    hand_matrix_hand_run_wait(test, HAND_WAIT_WITHDRAWN_OLD, HAND_WAY_MANUAL);
}

static void hand_matrix_hand_withdrawn_old_desk(ctest_t *test) {
    hand_matrix_hand_run_wait(test, HAND_WAIT_WITHDRAWN_OLD, HAND_WAY_DESK);
}

static void hand_matrix_hand_withdrawn_old_disabled(ctest_t *test) {
    hand_matrix_hand_run_wait(test, HAND_WAIT_WITHDRAWN_OLD, HAND_WAY_DISABLED);
}

static void hand_matrix_hand_withdrawn_old_switch_off(ctest_t *test) {
    hand_matrix_hand_run_wait(test, HAND_WAIT_WITHDRAWN_OLD, HAND_WAY_SWITCH_OFF);
}

static void hand_matrix_hand_withdrawn_old_pause(ctest_t *test) {
    hand_matrix_hand_run_wait(test, HAND_WAIT_WITHDRAWN_OLD, HAND_WAY_PAUSE_429);
}

CTEST_SUITE("club_hand_matrix_hand",
            {"planned_hand_manual", hand_matrix_hand_planned_manual},
            {"withdrawn_new_manual", hand_matrix_hand_withdrawn_new_manual},
            {"withdrawn_new_desk", hand_matrix_hand_withdrawn_new_desk},
            {"withdrawn_new_disabled", hand_matrix_hand_withdrawn_new_disabled},
            {"withdrawn_new_switch_off", hand_matrix_hand_withdrawn_new_switch_off},
            {"withdrawn_new_pause", hand_matrix_hand_withdrawn_new_pause},
            {"withdrawn_old_manual", hand_matrix_hand_withdrawn_old_manual},
            {"withdrawn_old_desk", hand_matrix_hand_withdrawn_old_desk},
            {"withdrawn_old_disabled", hand_matrix_hand_withdrawn_old_disabled},
            {"withdrawn_old_switch_off", hand_matrix_hand_withdrawn_old_switch_off},
            {"withdrawn_old_pause", hand_matrix_hand_withdrawn_old_pause})
