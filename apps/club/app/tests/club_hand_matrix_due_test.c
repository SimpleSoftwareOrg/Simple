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

static void hand_matrix_due_run_range(ctest_t *test, hand_matrix_wait wait_kind, hand_matrix_way way, uint32_t range) {
    hand_matrix_tally local = {0};
    uint32_t start = range == 0u ? 0u : 3u;
    uint32_t limit = range == 0u ? 3u : HAND_BACKS_COUNT;
    for (uint32_t back = start; back < limit; back++) {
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

static void hand_matrix_due_429_manual_early(ctest_t *test) {
    hand_matrix_due_run_range(test, HAND_WAIT_DUE_429, HAND_WAY_MANUAL, 0u);
}

static void hand_matrix_due_429_manual_late(ctest_t *test) {
    hand_matrix_due_run_range(test, HAND_WAIT_DUE_429, HAND_WAY_MANUAL, 1u);
}

static void hand_matrix_due_429_desk_early(ctest_t *test) {
    hand_matrix_due_run_range(test, HAND_WAIT_DUE_429, HAND_WAY_DESK, 0u);
}

static void hand_matrix_due_429_desk_late(ctest_t *test) {
    hand_matrix_due_run_range(test, HAND_WAIT_DUE_429, HAND_WAY_DESK, 1u);
}

static void hand_matrix_due_429_disabled_early(ctest_t *test) {
    hand_matrix_due_run_range(test, HAND_WAIT_DUE_429, HAND_WAY_DISABLED, 0u);
}

static void hand_matrix_due_429_disabled_late(ctest_t *test) {
    hand_matrix_due_run_range(test, HAND_WAIT_DUE_429, HAND_WAY_DISABLED, 1u);
}

static void hand_matrix_due_429_switch_off_early(ctest_t *test) {
    hand_matrix_due_run_range(test, HAND_WAIT_DUE_429, HAND_WAY_SWITCH_OFF, 0u);
}

static void hand_matrix_due_429_switch_off_late(ctest_t *test) {
    hand_matrix_due_run_range(test, HAND_WAIT_DUE_429, HAND_WAY_SWITCH_OFF, 1u);
}

static void hand_matrix_due_429_pause_early(ctest_t *test) {
    hand_matrix_due_run_range(test, HAND_WAIT_DUE_429, HAND_WAY_PAUSE_429, 0u);
}

static void hand_matrix_due_429_pause_late(ctest_t *test) {
    hand_matrix_due_run_range(test, HAND_WAIT_DUE_429, HAND_WAY_PAUSE_429, 1u);
}

static void hand_matrix_due_429_key_gone_early(ctest_t *test) {
    hand_matrix_due_run_range(test, HAND_WAIT_DUE_429, HAND_WAY_KEY_GONE, 0u);
}

static void hand_matrix_due_429_key_gone_late(ctest_t *test) {
    hand_matrix_due_run_range(test, HAND_WAIT_DUE_429, HAND_WAY_KEY_GONE, 1u);
}

static void hand_matrix_due_off_manual_early(ctest_t *test) {
    hand_matrix_due_run_range(test, HAND_WAIT_DUE_OFF, HAND_WAY_MANUAL, 0u);
}

static void hand_matrix_due_off_manual_late(ctest_t *test) {
    hand_matrix_due_run_range(test, HAND_WAIT_DUE_OFF, HAND_WAY_MANUAL, 1u);
}

static void hand_matrix_due_off_desk_early(ctest_t *test) {
    hand_matrix_due_run_range(test, HAND_WAIT_DUE_OFF, HAND_WAY_DESK, 0u);
}

static void hand_matrix_due_off_desk_late(ctest_t *test) {
    hand_matrix_due_run_range(test, HAND_WAIT_DUE_OFF, HAND_WAY_DESK, 1u);
}

static void hand_matrix_due_off_disabled_early(ctest_t *test) {
    hand_matrix_due_run_range(test, HAND_WAIT_DUE_OFF, HAND_WAY_DISABLED, 0u);
}

static void hand_matrix_due_off_disabled_late(ctest_t *test) {
    hand_matrix_due_run_range(test, HAND_WAIT_DUE_OFF, HAND_WAY_DISABLED, 1u);
}

static void hand_matrix_due_off_switch_off_early(ctest_t *test) {
    hand_matrix_due_run_range(test, HAND_WAIT_DUE_OFF, HAND_WAY_SWITCH_OFF, 0u);
}

static void hand_matrix_due_off_switch_off_late(ctest_t *test) {
    hand_matrix_due_run_range(test, HAND_WAIT_DUE_OFF, HAND_WAY_SWITCH_OFF, 1u);
}

static void hand_matrix_due_off_pause_early(ctest_t *test) {
    hand_matrix_due_run_range(test, HAND_WAIT_DUE_OFF, HAND_WAY_PAUSE_429, 0u);
}

static void hand_matrix_due_off_pause_late(ctest_t *test) {
    hand_matrix_due_run_range(test, HAND_WAIT_DUE_OFF, HAND_WAY_PAUSE_429, 1u);
}

static void hand_matrix_due_off_key_gone_early(ctest_t *test) {
    hand_matrix_due_run_range(test, HAND_WAIT_DUE_OFF, HAND_WAY_KEY_GONE, 0u);
}

static void hand_matrix_due_off_key_gone_late(ctest_t *test) {
    hand_matrix_due_run_range(test, HAND_WAIT_DUE_OFF, HAND_WAY_KEY_GONE, 1u);
}

CTEST_SUITE("club_hand_matrix_due",
            {"due_429_manual_early", hand_matrix_due_429_manual_early},
            {"due_429_manual_late", hand_matrix_due_429_manual_late},
            {"due_429_desk_early", hand_matrix_due_429_desk_early},
            {"due_429_desk_late", hand_matrix_due_429_desk_late},
            {"due_429_disabled_early", hand_matrix_due_429_disabled_early},
            {"due_429_disabled_late", hand_matrix_due_429_disabled_late},
            {"due_429_switch_off_early", hand_matrix_due_429_switch_off_early},
            {"due_429_switch_off_late", hand_matrix_due_429_switch_off_late},
            {"due_429_pause_early", hand_matrix_due_429_pause_early},
            {"due_429_pause_late", hand_matrix_due_429_pause_late},
            {"due_429_key_gone_early", hand_matrix_due_429_key_gone_early},
            {"due_429_key_gone_late", hand_matrix_due_429_key_gone_late},
            {"due_off_manual_early", hand_matrix_due_off_manual_early},
            {"due_off_manual_late", hand_matrix_due_off_manual_late},
            {"due_off_desk_early", hand_matrix_due_off_desk_early},
            {"due_off_desk_late", hand_matrix_due_off_desk_late},
            {"due_off_disabled_early", hand_matrix_due_off_disabled_early},
            {"due_off_disabled_late", hand_matrix_due_off_disabled_late},
            {"due_off_switch_off_early", hand_matrix_due_off_switch_off_early},
            {"due_off_switch_off_late", hand_matrix_due_off_switch_off_late},
            {"due_off_pause_early", hand_matrix_due_off_pause_early},
            {"due_off_pause_late", hand_matrix_due_off_pause_late},
            {"due_off_key_gone_early", hand_matrix_due_off_key_gone_early},
            {"due_off_key_gone_late", hand_matrix_due_off_key_gone_late})
