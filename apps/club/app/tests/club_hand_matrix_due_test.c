#include "apps/club/app/tests/club_hand_matrix.h"
#include "ctest/ctest.h"

static const hand_matrix_known due_known[] = {
    {HAND_WAIT_DUE_429, HAND_WAY_PAUSE_429, 0, HAND_BACK_NEVER, HAND_RESTART_NONE, HAND_FAULT_FALSE_PROMISE, 0u, 0u, {0}},
    {HAND_WAIT_DUE_429, HAND_WAY_KEY_GONE, 0, HAND_BACK_NEVER, HAND_RESTART_NONE, HAND_FAULT_FALSE_PROMISE, 0u, 0u, {0}},
    {HAND_WAIT_DUE_OFF, HAND_WAY_MANUAL, 0, HAND_BACK_BEFORE_TICK, HAND_RESTART_NONE, HAND_FAULT_ALERT_STEP_FAILED, 0u, 0u, {0}},
    {HAND_WAIT_DUE_OFF, HAND_WAY_MANUAL, 0, HAND_BACK_AFTER_TICK, HAND_RESTART_NONE, HAND_FAULT_ALERT_STEP_FAILED, 0u, 0u, {0}},
    {HAND_WAIT_DUE_OFF, HAND_WAY_MANUAL, 0, HAND_BACK_INSIDE_LATE, HAND_RESTART_NONE, HAND_FAULT_ALERT_STEP_FAILED, 0u, 0u, {0}},
    {HAND_WAIT_DUE_OFF, HAND_WAY_MANUAL, 0, HAND_BACK_AFTER_LATE, HAND_RESTART_NONE, HAND_FAULT_ALERT_STEP_FAILED, 0u, 0u, {0}},
    {HAND_WAIT_DUE_OFF, HAND_WAY_DESK, 0, HAND_BACK_BEFORE_TICK, HAND_RESTART_NONE, HAND_FAULT_ALERT_STEP_FAILED, 0u, 0u, {0}},
    {HAND_WAIT_DUE_OFF, HAND_WAY_DESK, 0, HAND_BACK_AFTER_TICK, HAND_RESTART_NONE, HAND_FAULT_ALERT_STEP_FAILED, 0u, 0u, {0}},
    {HAND_WAIT_DUE_OFF, HAND_WAY_DESK, 0, HAND_BACK_INSIDE_LATE, HAND_RESTART_NONE, HAND_FAULT_ALERT_STEP_FAILED, 0u, 0u, {0}},
    {HAND_WAIT_DUE_OFF, HAND_WAY_DESK, 0, HAND_BACK_AFTER_LATE, HAND_RESTART_NONE, HAND_FAULT_ALERT_STEP_FAILED, 0u, 0u, {0}}
};

static void hand_matrix_due_run(ctest_t *test, hand_matrix_wait wait_kind, hand_matrix_way way) {
    hand_matrix_tally local = {0};
    for (uint32_t back = 0u; back < HAND_BACKS_COUNT; back++) {
        hand_matrix_cell cell = {
            .wait_kind = wait_kind,
            .first_way = way,
            .back_when = (hand_matrix_back)back,
            .verbose = 0u
        };
        CHECK_EQ_U64(test, hand_matrix_run_cell(&cell, &local, due_known,
                                                sizeof due_known / sizeof due_known[0]), 0u);
    }
    hand_matrix_print_summary(hand_matrix_way_name(way), &local);
}

static void hand_matrix_due_429_manual(ctest_t *test) {
    hand_matrix_due_run(test, HAND_WAIT_DUE_429, HAND_WAY_MANUAL);
}

static void hand_matrix_due_429_desk(ctest_t *test) {
    hand_matrix_due_run(test, HAND_WAIT_DUE_429, HAND_WAY_DESK);
}

static void hand_matrix_due_429_disabled(ctest_t *test) {
    hand_matrix_due_run(test, HAND_WAIT_DUE_429, HAND_WAY_DISABLED);
}

static void hand_matrix_due_429_switch_off(ctest_t *test) {
    hand_matrix_due_run(test, HAND_WAIT_DUE_429, HAND_WAY_SWITCH_OFF);
}

static void hand_matrix_due_429_pause(ctest_t *test) {
    hand_matrix_due_run(test, HAND_WAIT_DUE_429, HAND_WAY_PAUSE_429);
}

static void hand_matrix_due_429_key_gone(ctest_t *test) {
    hand_matrix_due_run(test, HAND_WAIT_DUE_429, HAND_WAY_KEY_GONE);
}

static void hand_matrix_due_off_manual(ctest_t *test) {
    hand_matrix_due_run(test, HAND_WAIT_DUE_OFF, HAND_WAY_MANUAL);
}

static void hand_matrix_due_off_desk(ctest_t *test) {
    hand_matrix_due_run(test, HAND_WAIT_DUE_OFF, HAND_WAY_DESK);
}

static void hand_matrix_due_off_disabled(ctest_t *test) {
    hand_matrix_due_run(test, HAND_WAIT_DUE_OFF, HAND_WAY_DISABLED);
}

static void hand_matrix_due_off_switch_off(ctest_t *test) {
    hand_matrix_due_run(test, HAND_WAIT_DUE_OFF, HAND_WAY_SWITCH_OFF);
}

static void hand_matrix_due_off_pause(ctest_t *test) {
    hand_matrix_due_run(test, HAND_WAIT_DUE_OFF, HAND_WAY_PAUSE_429);
}

static void hand_matrix_due_off_key_gone(ctest_t *test) {
    hand_matrix_due_run(test, HAND_WAIT_DUE_OFF, HAND_WAY_KEY_GONE);
}

CTEST_SUITE("club_hand_matrix_due",
            {"due_429_manual", hand_matrix_due_429_manual},
            {"due_429_desk", hand_matrix_due_429_desk},
            {"due_429_disabled", hand_matrix_due_429_disabled},
            {"due_429_switch_off", hand_matrix_due_429_switch_off},
            {"due_429_pause", hand_matrix_due_429_pause},
            {"due_429_key_gone", hand_matrix_due_429_key_gone},
            {"due_off_manual", hand_matrix_due_off_manual},
            {"due_off_desk", hand_matrix_due_off_desk},
            {"due_off_disabled", hand_matrix_due_off_disabled},
            {"due_off_switch_off", hand_matrix_due_off_switch_off},
            {"due_off_pause", hand_matrix_due_off_pause},
            {"due_off_key_gone", hand_matrix_due_off_key_gone})
