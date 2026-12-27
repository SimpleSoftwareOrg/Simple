#include "apps/club/app/tests/club_hand_matrix.h"
#include "ctest/ctest.h"

static const hand_matrix_known edit_known[] = {
    {HAND_WAIT_EDIT_429, HAND_WAY_PAUSE_429, 0, HAND_BACK_NEVER, HAND_RESTART_NONE, HAND_FAULT_FALSE_PROMISE, 0u, 0u, {0}},
    {HAND_WAIT_EDIT_429, HAND_WAY_KEY_GONE, 0, HAND_BACK_NEVER, HAND_RESTART_NONE, HAND_FAULT_FALSE_PROMISE, 0u, 0u, {0}},
    {HAND_WAIT_EDIT_429, HAND_WAY_SWITCH_OFF, 0, HAND_BACK_NEVER, HAND_RESTART_NONE, HAND_FAULT_SILENT_HOLD, 0u, 0u, {0}},
    {HAND_WAIT_EDIT_429, HAND_WAY_DISABLED, 0, HAND_BACK_NEVER, HAND_RESTART_NONE, HAND_FAULT_SILENT_HOLD, 0u, 0u, {0}},
    {HAND_WAIT_EDIT_OFF, HAND_WAY_SWITCH_OFF, 0, HAND_BACK_NEVER, HAND_RESTART_NONE, HAND_FAULT_SILENT_HOLD, 0u, 0u, {0}},
    {HAND_WAIT_EDIT_OFF, HAND_WAY_DISABLED, 0, HAND_BACK_BEFORE_TICK, HAND_RESTART_NONE, HAND_FAULT_SILENT_HOLD, 0u, 0u, {0}},
    {HAND_WAIT_EDIT_OFF, HAND_WAY_DISABLED, 0, HAND_BACK_AFTER_TICK, HAND_RESTART_NONE, HAND_FAULT_SILENT_HOLD, 0u, 0u, {0}},
    {HAND_WAIT_EDIT_OFF, HAND_WAY_DISABLED, 0, HAND_BACK_INSIDE_LATE, HAND_RESTART_NONE, HAND_FAULT_SILENT_HOLD, 0u, 0u, {0}},
    {HAND_WAIT_EDIT_OFF, HAND_WAY_DISABLED, 0, HAND_BACK_AFTER_LATE, HAND_RESTART_NONE, HAND_FAULT_SILENT_HOLD, 0u, 0u, {0}},
    {HAND_WAIT_EDIT_OFF, HAND_WAY_DISABLED, 0, HAND_BACK_AFTER_START, HAND_RESTART_NONE, HAND_FAULT_SILENT_HOLD, 0u, 0u, {0}},
    {HAND_WAIT_EDIT_OFF, HAND_WAY_DISABLED, 0, HAND_BACK_NEVER, HAND_RESTART_NONE, HAND_FAULT_SILENT_HOLD, 0u, 0u, {0}},
    {HAND_WAIT_EDIT_OFF, HAND_WAY_KEY_GONE, 0, HAND_BACK_BEFORE_TICK, HAND_RESTART_NONE, HAND_FAULT_SILENT_HOLD, 0u, 0u, {0}},
    {HAND_WAIT_EDIT_OFF, HAND_WAY_KEY_GONE, 0, HAND_BACK_AFTER_TICK, HAND_RESTART_NONE, HAND_FAULT_SILENT_HOLD, 0u, 0u, {0}},
    {HAND_WAIT_EDIT_OFF, HAND_WAY_KEY_GONE, 0, HAND_BACK_INSIDE_LATE, HAND_RESTART_NONE, HAND_FAULT_SILENT_HOLD, 0u, 0u, {0}},
    {HAND_WAIT_EDIT_OFF, HAND_WAY_KEY_GONE, 0, HAND_BACK_AFTER_LATE, HAND_RESTART_NONE, HAND_FAULT_SILENT_HOLD, 0u, 0u, {0}},
    {HAND_WAIT_EDIT_OFF, HAND_WAY_KEY_GONE, 0, HAND_BACK_AFTER_START, HAND_RESTART_NONE, HAND_FAULT_SILENT_HOLD, 0u, 0u, {0}},
    {HAND_WAIT_EDIT_OFF, HAND_WAY_KEY_GONE, 0, HAND_BACK_NEVER, HAND_RESTART_NONE, HAND_FAULT_SILENT_HOLD, 0u, 0u, {0}},
    {HAND_WAIT_EDIT_OFF, HAND_WAY_MANUAL, 0, HAND_BACK_BEFORE_TICK, HAND_RESTART_NONE, HAND_FAULT_ALERT_STEP_FAILED, 0u, 0u, {0}},
    {HAND_WAIT_EDIT_OFF, HAND_WAY_MANUAL, 0, HAND_BACK_AFTER_TICK, HAND_RESTART_NONE, HAND_FAULT_ALERT_STEP_FAILED, 0u, 0u, {0}},
    {HAND_WAIT_EDIT_OFF, HAND_WAY_MANUAL, 0, HAND_BACK_INSIDE_LATE, HAND_RESTART_NONE, HAND_FAULT_ALERT_STEP_FAILED, 0u, 0u, {0}},
    {HAND_WAIT_EDIT_OFF, HAND_WAY_MANUAL, 0, HAND_BACK_AFTER_LATE, HAND_RESTART_NONE, HAND_FAULT_ALERT_STEP_FAILED, 0u, 0u, {0}},
    {HAND_WAIT_EDIT_OFF, HAND_WAY_MANUAL, 0, HAND_BACK_AFTER_START, HAND_RESTART_NONE, HAND_FAULT_ALERT_STEP_FAILED, 0u, 0u, {0}},
    {HAND_WAIT_EDIT_OFF, HAND_WAY_DESK, 0, HAND_BACK_BEFORE_TICK, HAND_RESTART_NONE, HAND_FAULT_ALERT_STEP_FAILED, 0u, 0u, {0}},
    {HAND_WAIT_EDIT_OFF, HAND_WAY_DESK, 0, HAND_BACK_AFTER_TICK, HAND_RESTART_NONE, HAND_FAULT_ALERT_STEP_FAILED, 0u, 0u, {0}},
    {HAND_WAIT_EDIT_OFF, HAND_WAY_DESK, 0, HAND_BACK_INSIDE_LATE, HAND_RESTART_NONE, HAND_FAULT_ALERT_STEP_FAILED, 0u, 0u, {0}},
    {HAND_WAIT_EDIT_OFF, HAND_WAY_DESK, 0, HAND_BACK_AFTER_LATE, HAND_RESTART_NONE, HAND_FAULT_ALERT_STEP_FAILED, 0u, 0u, {0}},
    {HAND_WAIT_EDIT_OFF, HAND_WAY_DESK, 0, HAND_BACK_AFTER_START, HAND_RESTART_NONE, HAND_FAULT_ALERT_STEP_FAILED, 0u, 0u, {0}},
    {HAND_WAIT_EDIT_OFF, HAND_WAY_PAUSE_429, 0, HAND_BACK_BEFORE_TICK, HAND_RESTART_NONE, HAND_FAULT_ALERT_STEP_FAILED, 0u, 0u, {0}},
    {HAND_WAIT_EDIT_OFF, HAND_WAY_PAUSE_429, 0, HAND_BACK_AFTER_TICK, HAND_RESTART_NONE, HAND_FAULT_ALERT_STEP_FAILED, 0u, 0u, {0}},
    {HAND_WAIT_EDIT_OFF, HAND_WAY_PAUSE_429, 0, HAND_BACK_INSIDE_LATE, HAND_RESTART_NONE, HAND_FAULT_ALERT_STEP_FAILED, 0u, 0u, {0}},
    {HAND_WAIT_EDIT_OFF, HAND_WAY_PAUSE_429, 0, HAND_BACK_AFTER_LATE, HAND_RESTART_NONE, HAND_FAULT_ALERT_STEP_FAILED, 0u, 0u, {0}}
};

static void hand_matrix_edit_run(ctest_t *test, hand_matrix_wait wait_kind, hand_matrix_way way) {
    hand_matrix_tally local = {0};
    for (uint32_t back = 0u; back < HAND_BACKS_COUNT; back++) {
        hand_matrix_cell cell = {
            .wait_kind = wait_kind,
            .first_way = way,
            .back_when = (hand_matrix_back)back,
            .verbose = 0u
        };
        CHECK_EQ_U64(test, hand_matrix_run_cell(&cell, &local, edit_known,
                                                sizeof edit_known / sizeof edit_known[0]), 0u);
    }
    hand_matrix_print_summary(hand_matrix_way_name(way), &local);
}

static void hand_matrix_edit_429_manual(ctest_t *test) {
    hand_matrix_edit_run(test, HAND_WAIT_EDIT_429, HAND_WAY_MANUAL);
}

static void hand_matrix_edit_429_desk(ctest_t *test) {
    hand_matrix_edit_run(test, HAND_WAIT_EDIT_429, HAND_WAY_DESK);
}

static void hand_matrix_edit_429_disabled(ctest_t *test) {
    hand_matrix_edit_run(test, HAND_WAIT_EDIT_429, HAND_WAY_DISABLED);
}

static void hand_matrix_edit_429_switch_off(ctest_t *test) {
    hand_matrix_edit_run(test, HAND_WAIT_EDIT_429, HAND_WAY_SWITCH_OFF);
}

static void hand_matrix_edit_429_pause(ctest_t *test) {
    hand_matrix_edit_run(test, HAND_WAIT_EDIT_429, HAND_WAY_PAUSE_429);
}

static void hand_matrix_edit_429_key_gone(ctest_t *test) {
    hand_matrix_edit_run(test, HAND_WAIT_EDIT_429, HAND_WAY_KEY_GONE);
}

static void hand_matrix_edit_off_manual(ctest_t *test) {
    hand_matrix_edit_run(test, HAND_WAIT_EDIT_OFF, HAND_WAY_MANUAL);
}

static void hand_matrix_edit_off_desk(ctest_t *test) {
    hand_matrix_edit_run(test, HAND_WAIT_EDIT_OFF, HAND_WAY_DESK);
}

static void hand_matrix_edit_off_disabled(ctest_t *test) {
    hand_matrix_edit_run(test, HAND_WAIT_EDIT_OFF, HAND_WAY_DISABLED);
}

static void hand_matrix_edit_off_switch_off(ctest_t *test) {
    hand_matrix_edit_run(test, HAND_WAIT_EDIT_OFF, HAND_WAY_SWITCH_OFF);
}

static void hand_matrix_edit_off_pause(ctest_t *test) {
    hand_matrix_edit_run(test, HAND_WAIT_EDIT_OFF, HAND_WAY_PAUSE_429);
}

static void hand_matrix_edit_off_key_gone(ctest_t *test) {
    hand_matrix_edit_run(test, HAND_WAIT_EDIT_OFF, HAND_WAY_KEY_GONE);
}

CTEST_SUITE("club_hand_matrix_edit",
            {"edit_429_manual", hand_matrix_edit_429_manual},
            {"edit_429_desk", hand_matrix_edit_429_desk},
            {"edit_429_disabled", hand_matrix_edit_429_disabled},
            {"edit_429_switch_off", hand_matrix_edit_429_switch_off},
            {"edit_429_pause", hand_matrix_edit_429_pause},
            {"edit_429_key_gone", hand_matrix_edit_429_key_gone},
            {"edit_off_manual", hand_matrix_edit_off_manual},
            {"edit_off_desk", hand_matrix_edit_off_desk},
            {"edit_off_disabled", hand_matrix_edit_off_disabled},
            {"edit_off_switch_off", hand_matrix_edit_off_switch_off},
            {"edit_off_pause", hand_matrix_edit_off_pause},
            {"edit_off_key_gone", hand_matrix_edit_off_key_gone})
