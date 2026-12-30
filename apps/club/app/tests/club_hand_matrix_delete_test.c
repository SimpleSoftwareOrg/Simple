#include "apps/club/app/tests/club_hand_matrix.h"
#include "ctest/ctest.h"

static void hand_matrix_delete_run(ctest_t *test, hand_matrix_wait wait_kind, hand_matrix_way way) {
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
    hand_matrix_print_summary(hand_matrix_way_name(way), &local);
}

static void hand_matrix_delete_429_manual(ctest_t *test) {
    hand_matrix_delete_run(test, HAND_WAIT_DELETE_429, HAND_WAY_MANUAL);
}

static void hand_matrix_delete_429_desk(ctest_t *test) {
    hand_matrix_delete_run(test, HAND_WAIT_DELETE_429, HAND_WAY_DESK);
}

static void hand_matrix_delete_429_disabled(ctest_t *test) {
    hand_matrix_delete_run(test, HAND_WAIT_DELETE_429, HAND_WAY_DISABLED);
}

static void hand_matrix_delete_429_switch_off(ctest_t *test) {
    hand_matrix_delete_run(test, HAND_WAIT_DELETE_429, HAND_WAY_SWITCH_OFF);
}

static void hand_matrix_delete_429_pause(ctest_t *test) {
    hand_matrix_delete_run(test, HAND_WAIT_DELETE_429, HAND_WAY_PAUSE_429);
}

static void hand_matrix_delete_429_key_gone(ctest_t *test) {
    hand_matrix_delete_run(test, HAND_WAIT_DELETE_429, HAND_WAY_KEY_GONE);
}

static void hand_matrix_delete_off_manual(ctest_t *test) {
    hand_matrix_delete_run(test, HAND_WAIT_DELETE_OFF, HAND_WAY_MANUAL);
}

static void hand_matrix_delete_off_desk(ctest_t *test) {
    hand_matrix_delete_run(test, HAND_WAIT_DELETE_OFF, HAND_WAY_DESK);
}

static void hand_matrix_delete_off_disabled(ctest_t *test) {
    hand_matrix_delete_run(test, HAND_WAIT_DELETE_OFF, HAND_WAY_DISABLED);
}

static void hand_matrix_delete_off_switch_off(ctest_t *test) {
    hand_matrix_delete_run(test, HAND_WAIT_DELETE_OFF, HAND_WAY_SWITCH_OFF);
}

static void hand_matrix_delete_off_pause(ctest_t *test) {
    hand_matrix_delete_run(test, HAND_WAIT_DELETE_OFF, HAND_WAY_PAUSE_429);
}

static void hand_matrix_delete_off_key_gone(ctest_t *test) {
    hand_matrix_delete_run(test, HAND_WAIT_DELETE_OFF, HAND_WAY_KEY_GONE);
}

CTEST_SUITE("club_hand_matrix_delete",
            {"delete_429_manual", hand_matrix_delete_429_manual},
            {"delete_429_desk", hand_matrix_delete_429_desk},
            {"delete_429_disabled", hand_matrix_delete_429_disabled},
            {"delete_429_switch_off", hand_matrix_delete_429_switch_off},
            {"delete_429_pause", hand_matrix_delete_429_pause},
            {"delete_429_key_gone", hand_matrix_delete_429_key_gone},
            {"delete_off_manual", hand_matrix_delete_off_manual},
            {"delete_off_desk", hand_matrix_delete_off_desk},
            {"delete_off_disabled", hand_matrix_delete_off_disabled},
            {"delete_off_switch_off", hand_matrix_delete_off_switch_off},
            {"delete_off_pause", hand_matrix_delete_off_pause},
            {"delete_off_key_gone", hand_matrix_delete_off_key_gone})
