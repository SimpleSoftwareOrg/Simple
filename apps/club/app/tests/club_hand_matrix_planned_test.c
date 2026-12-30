#include "apps/club/app/tests/club_hand_matrix.h"
#include "ctest/ctest.h"

static hand_matrix_tally planned_tally;

static void hand_matrix_planned_run_way(ctest_t *test, hand_matrix_way way) {
    hand_matrix_tally local = {0};
    for (uint32_t back = 0u; back < HAND_BACKS_COUNT; back++) {
        hand_matrix_cell cell = {
            .wait_kind = HAND_WAIT_PLANNED,
            .first_way = way,
            .back_when = (hand_matrix_back)back,
            .verbose = 0u
        };
        CHECK_EQ_U64(test, hand_matrix_run_cell(&cell, &local, NULL, 0u), 0u);
    }
    hand_matrix_print_summary(hand_matrix_way_name(way), &local);
    planned_tally.played += local.played;
}

static void hand_matrix_planned_manual(ctest_t *test) {
    hand_matrix_planned_run_way(test, HAND_WAY_MANUAL);
}

static void hand_matrix_planned_desk(ctest_t *test) {
    hand_matrix_planned_run_way(test, HAND_WAY_DESK);
}

static void hand_matrix_planned_disabled(ctest_t *test) {
    hand_matrix_planned_run_way(test, HAND_WAY_DISABLED);
}

static void hand_matrix_planned_switch_off(ctest_t *test) {
    hand_matrix_planned_run_way(test, HAND_WAY_SWITCH_OFF);
}

static void hand_matrix_planned_pause(ctest_t *test) {
    hand_matrix_planned_run_way(test, HAND_WAY_PAUSE_429);
}

static void hand_matrix_planned_key_gone(ctest_t *test) {
    hand_matrix_planned_run_way(test, HAND_WAY_KEY_GONE);
}

CTEST_SUITE("club_hand_matrix_planned",
            {"manual", hand_matrix_planned_manual},
            {"desk", hand_matrix_planned_desk},
            {"disabled", hand_matrix_planned_disabled},
            {"switch_off", hand_matrix_planned_switch_off},
            {"pause_429", hand_matrix_planned_pause},
            {"key_gone", hand_matrix_planned_key_gone})
