#include "apps/club/app/tests/club_hand_matrix.h"
#include "ctest/ctest.h"

static const hand_matrix_known restart_known[] = {
    {HAND_WAIT_DUE_OFF, HAND_WAY_MANUAL, 0, HAND_BACK_AFTER_TICK, HAND_RESTART_WHILE_AWAY, HAND_FAULT_ALERT_STEP_FAILED, 0u, 0u, {0}},
    {HAND_WAIT_DUE_OFF, HAND_WAY_DESK, 0, HAND_BACK_AFTER_TICK, HAND_RESTART_WHILE_AWAY, HAND_FAULT_ALERT_STEP_FAILED, 0u, 0u, {0}},
    {HAND_WAIT_DUE_OFF, HAND_WAY_MANUAL, 0, HAND_BACK_AFTER_TICK, HAND_RESTART_AFTER_BACK, HAND_FAULT_ALERT_STEP_FAILED, 0u, 0u, {0}},
    {HAND_WAIT_DUE_OFF, HAND_WAY_DESK, 0, HAND_BACK_AFTER_TICK, HAND_RESTART_AFTER_BACK, HAND_FAULT_ALERT_STEP_FAILED, 0u, 0u, {0}},
    {HAND_WAIT_EDIT_OFF, HAND_WAY_MANUAL, 0, HAND_BACK_AFTER_TICK, HAND_RESTART_WHILE_AWAY, HAND_FAULT_ALERT_STEP_FAILED, 0u, 0u, {0}},
    {HAND_WAIT_EDIT_OFF, HAND_WAY_DESK, 0, HAND_BACK_AFTER_TICK, HAND_RESTART_WHILE_AWAY, HAND_FAULT_ALERT_STEP_FAILED, 0u, 0u, {0}},
    {HAND_WAIT_EDIT_OFF, HAND_WAY_DISABLED, 0, HAND_BACK_AFTER_TICK, HAND_RESTART_WHILE_AWAY, HAND_FAULT_SILENT_HOLD, 0u, 0u, {0}},
    {HAND_WAIT_EDIT_OFF, HAND_WAY_PAUSE_429, 0, HAND_BACK_AFTER_TICK, HAND_RESTART_WHILE_AWAY, HAND_FAULT_ALERT_STEP_FAILED, 0u, 0u, {0}},
    {HAND_WAIT_EDIT_OFF, HAND_WAY_KEY_GONE, 0, HAND_BACK_AFTER_TICK, HAND_RESTART_WHILE_AWAY, HAND_FAULT_SILENT_HOLD, 0u, 0u, {0}},
    {HAND_WAIT_EDIT_OFF, HAND_WAY_MANUAL, 0, HAND_BACK_AFTER_TICK, HAND_RESTART_AFTER_BACK, HAND_FAULT_ALERT_STEP_FAILED, 0u, 0u, {0}},
    {HAND_WAIT_EDIT_OFF, HAND_WAY_DESK, 0, HAND_BACK_AFTER_TICK, HAND_RESTART_AFTER_BACK, HAND_FAULT_ALERT_STEP_FAILED, 0u, 0u, {0}},
    {HAND_WAIT_EDIT_OFF, HAND_WAY_DISABLED, 0, HAND_BACK_AFTER_TICK, HAND_RESTART_AFTER_BACK, HAND_FAULT_SILENT_HOLD, 0u, 0u, {0}},
    {HAND_WAIT_EDIT_OFF, HAND_WAY_PAUSE_429, 0, HAND_BACK_AFTER_TICK, HAND_RESTART_AFTER_BACK, HAND_FAULT_ALERT_STEP_FAILED, 0u, 0u, {0}},
    {HAND_WAIT_EDIT_OFF, HAND_WAY_KEY_GONE, 0, HAND_BACK_AFTER_TICK, HAND_RESTART_AFTER_BACK, HAND_FAULT_SILENT_HOLD, 0u, 0u, {0}}
};

static void hand_matrix_restart_run(ctest_t *test, hand_matrix_wait wait_kind, hand_matrix_restart when) {
    hand_matrix_tally local = {0};
    for (uint32_t way = 0u; way < HAND_WAYS_COUNT; way++) {
        hand_matrix_cell cell = {
            .wait_kind = wait_kind,
            .first_way = (hand_matrix_way)way,
            .back_when = HAND_BACK_AFTER_TICK,
            .restart_when = when
        };
        CHECK_EQ_U64(test, hand_matrix_run_cell(&cell, &local, restart_known,
                                                sizeof restart_known / sizeof restart_known[0]), 0u);
    }
    hand_matrix_print_summary(hand_matrix_wait_name(wait_kind), &local);
}

static void hand_matrix_restart_planned_away(ctest_t *test) {
    hand_matrix_restart_run(test, HAND_WAIT_PLANNED, HAND_RESTART_WHILE_AWAY);
}

static void hand_matrix_restart_planned_back(ctest_t *test) {
    hand_matrix_restart_run(test, HAND_WAIT_PLANNED, HAND_RESTART_AFTER_BACK);
}

static void hand_matrix_restart_due_429_away(ctest_t *test) {
    hand_matrix_restart_run(test, HAND_WAIT_DUE_429, HAND_RESTART_WHILE_AWAY);
}

static void hand_matrix_restart_due_429_back(ctest_t *test) {
    hand_matrix_restart_run(test, HAND_WAIT_DUE_429, HAND_RESTART_AFTER_BACK);
}

static void hand_matrix_restart_due_off_away(ctest_t *test) {
    hand_matrix_restart_run(test, HAND_WAIT_DUE_OFF, HAND_RESTART_WHILE_AWAY);
}

static void hand_matrix_restart_due_off_back(ctest_t *test) {
    hand_matrix_restart_run(test, HAND_WAIT_DUE_OFF, HAND_RESTART_AFTER_BACK);
}

static void hand_matrix_restart_edit_429_away(ctest_t *test) {
    hand_matrix_restart_run(test, HAND_WAIT_EDIT_429, HAND_RESTART_WHILE_AWAY);
}

static void hand_matrix_restart_edit_429_back(ctest_t *test) {
    hand_matrix_restart_run(test, HAND_WAIT_EDIT_429, HAND_RESTART_AFTER_BACK);
}

static void hand_matrix_restart_edit_off_away(ctest_t *test) {
    hand_matrix_restart_run(test, HAND_WAIT_EDIT_OFF, HAND_RESTART_WHILE_AWAY);
}

static void hand_matrix_restart_edit_off_back(ctest_t *test) {
    hand_matrix_restart_run(test, HAND_WAIT_EDIT_OFF, HAND_RESTART_AFTER_BACK);
}

static void hand_matrix_restart_delete_429_away(ctest_t *test) {
    hand_matrix_restart_run(test, HAND_WAIT_DELETE_429, HAND_RESTART_WHILE_AWAY);
}

static void hand_matrix_restart_delete_429_back(ctest_t *test) {
    hand_matrix_restart_run(test, HAND_WAIT_DELETE_429, HAND_RESTART_AFTER_BACK);
}

CTEST_SUITE("club_hand_matrix_restart",
            {"planned_away", hand_matrix_restart_planned_away},
            {"planned_back", hand_matrix_restart_planned_back},
            {"due_429_away", hand_matrix_restart_due_429_away},
            {"due_429_back", hand_matrix_restart_due_429_back},
            {"due_off_away", hand_matrix_restart_due_off_away},
            {"due_off_back", hand_matrix_restart_due_off_back},
            {"edit_429_away", hand_matrix_restart_edit_429_away},
            {"edit_429_back", hand_matrix_restart_edit_429_back},
            {"edit_off_away", hand_matrix_restart_edit_off_away},
            {"edit_off_back", hand_matrix_restart_edit_off_back},
            {"delete_429_away", hand_matrix_restart_delete_429_away},
            {"delete_429_back", hand_matrix_restart_delete_429_back})
