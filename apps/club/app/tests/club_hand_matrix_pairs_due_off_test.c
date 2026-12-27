#include "apps/club/app/tests/club_hand_matrix.h"
#include "ctest/ctest.h"

static const hand_matrix_known pdoff_known[] = {
    {HAND_WAIT_DUE_OFF, HAND_WAY_MANUAL, HAND_WAY_DESK, HAND_BACK_AFTER_TICK, HAND_RESTART_NONE, HAND_FAULT_ALERT_STEP_FAILED, 1u, 0u, {0}},
    {HAND_WAIT_DUE_OFF, HAND_WAY_MANUAL, HAND_WAY_DESK, HAND_BACK_AFTER_TICK, HAND_RESTART_NONE, HAND_FAULT_ALERT_STEP_FAILED, 1u, 1u, {0}},
    {HAND_WAIT_DUE_OFF, HAND_WAY_MANUAL, HAND_WAY_DESK, HAND_BACK_AFTER_TICK, HAND_RESTART_NONE, HAND_FAULT_ALERT_STEP_FAILED, 2u, 0u, {0}},
    {HAND_WAIT_DUE_OFF, HAND_WAY_MANUAL, HAND_WAY_DISABLED, HAND_BACK_AFTER_TICK, HAND_RESTART_NONE, HAND_FAULT_ALERT_STEP_FAILED, 1u, 0u, {0}},
    {HAND_WAIT_DUE_OFF, HAND_WAY_MANUAL, HAND_WAY_DISABLED, HAND_BACK_AFTER_TICK, HAND_RESTART_NONE, HAND_FAULT_ALERT_STEP_FAILED, 1u, 1u, {0}},
    {HAND_WAIT_DUE_OFF, HAND_WAY_MANUAL, HAND_WAY_DISABLED, HAND_BACK_AFTER_TICK, HAND_RESTART_NONE, HAND_FAULT_ALERT_STEP_FAILED, 2u, 0u, {0}},
    {HAND_WAIT_DUE_OFF, HAND_WAY_MANUAL, HAND_WAY_PAUSE_429, HAND_BACK_AFTER_TICK, HAND_RESTART_NONE, HAND_FAULT_ALERT_STEP_FAILED, 1u, 0u, {0}},
    {HAND_WAIT_DUE_OFF, HAND_WAY_MANUAL, HAND_WAY_PAUSE_429, HAND_BACK_AFTER_TICK, HAND_RESTART_NONE, HAND_FAULT_ALERT_STEP_FAILED, 1u, 1u, {0}},
    {HAND_WAIT_DUE_OFF, HAND_WAY_MANUAL, HAND_WAY_PAUSE_429, HAND_BACK_AFTER_TICK, HAND_RESTART_NONE, HAND_FAULT_ALERT_STEP_FAILED, 2u, 0u, {0}},
    {HAND_WAIT_DUE_OFF, HAND_WAY_MANUAL, HAND_WAY_KEY_GONE, HAND_BACK_AFTER_TICK, HAND_RESTART_NONE, HAND_FAULT_ALERT_STEP_FAILED, 1u, 0u, {0}},
    {HAND_WAIT_DUE_OFF, HAND_WAY_MANUAL, HAND_WAY_KEY_GONE, HAND_BACK_AFTER_TICK, HAND_RESTART_NONE, HAND_FAULT_ALERT_STEP_FAILED, 1u, 1u, {0}},
    {HAND_WAIT_DUE_OFF, HAND_WAY_MANUAL, HAND_WAY_KEY_GONE, HAND_BACK_AFTER_TICK, HAND_RESTART_NONE, HAND_FAULT_ALERT_STEP_FAILED, 2u, 0u, {0}},
    {HAND_WAIT_DUE_OFF, HAND_WAY_DESK, HAND_WAY_DISABLED, HAND_BACK_AFTER_TICK, HAND_RESTART_NONE, HAND_FAULT_ALERT_STEP_FAILED, 1u, 0u, {0}},
    {HAND_WAIT_DUE_OFF, HAND_WAY_DESK, HAND_WAY_DISABLED, HAND_BACK_AFTER_TICK, HAND_RESTART_NONE, HAND_FAULT_ALERT_STEP_FAILED, 1u, 1u, {0}},
    {HAND_WAIT_DUE_OFF, HAND_WAY_DESK, HAND_WAY_DISABLED, HAND_BACK_AFTER_TICK, HAND_RESTART_NONE, HAND_FAULT_ALERT_STEP_FAILED, 2u, 0u, {0}},
    {HAND_WAIT_DUE_OFF, HAND_WAY_DESK, HAND_WAY_PAUSE_429, HAND_BACK_AFTER_TICK, HAND_RESTART_NONE, HAND_FAULT_ALERT_STEP_FAILED, 1u, 0u, {0}},
    {HAND_WAIT_DUE_OFF, HAND_WAY_DESK, HAND_WAY_PAUSE_429, HAND_BACK_AFTER_TICK, HAND_RESTART_NONE, HAND_FAULT_ALERT_STEP_FAILED, 1u, 1u, {0}},
    {HAND_WAIT_DUE_OFF, HAND_WAY_DESK, HAND_WAY_PAUSE_429, HAND_BACK_AFTER_TICK, HAND_RESTART_NONE, HAND_FAULT_ALERT_STEP_FAILED, 2u, 0u, {0}},
    {HAND_WAIT_DUE_OFF, HAND_WAY_DESK, HAND_WAY_KEY_GONE, HAND_BACK_AFTER_TICK, HAND_RESTART_NONE, HAND_FAULT_ALERT_STEP_FAILED, 1u, 0u, {0}},
    {HAND_WAIT_DUE_OFF, HAND_WAY_DESK, HAND_WAY_KEY_GONE, HAND_BACK_AFTER_TICK, HAND_RESTART_NONE, HAND_FAULT_ALERT_STEP_FAILED, 1u, 1u, {0}},
    {HAND_WAIT_DUE_OFF, HAND_WAY_DESK, HAND_WAY_KEY_GONE, HAND_BACK_AFTER_TICK, HAND_RESTART_NONE, HAND_FAULT_ALERT_STEP_FAILED, 2u, 0u, {0}},
    {HAND_WAIT_DUE_OFF, HAND_WAY_SWITCH_OFF, HAND_WAY_KEY_GONE, HAND_BACK_AFTER_TICK, HAND_RESTART_NONE, HAND_FAULT_ALERT_STEP_FAILED, 1u, 0u, {0}}
};

static void hand_matrix_pdoff_range(ctest_t *test, hand_matrix_way first, hand_matrix_way from, hand_matrix_way last) {
    hand_matrix_tally local = {0};
    for (uint32_t second = (uint32_t)from; second <= (uint32_t)last; second++) {
        for (uint32_t kind = 0u; kind < 3u; kind++) {
            hand_matrix_cell cell = {
                .wait_kind = HAND_WAIT_DUE_OFF,
                .first_way = first,
                .second_way = (hand_matrix_way)second,
                .back_when = HAND_BACK_AFTER_TICK,
                .pair_mode = kind == 2u ? 2u : 1u,
                .second_first = kind == 1u ? 1u : 0u
            };
            CHECK_EQ_U64(test, hand_matrix_run_cell(&cell, &local, pdoff_known, sizeof pdoff_known / sizeof pdoff_known[0]), 0u);
        }
    }
    hand_matrix_print_summary(hand_matrix_way_name(first), &local);
}

static void hand_matrix_pdoff_manual_first(ctest_t *test) {
    hand_matrix_pdoff_range(test, HAND_WAY_MANUAL, HAND_WAY_DESK, HAND_WAY_DISABLED);
}

static void hand_matrix_pdoff_manual_second(ctest_t *test) {
    hand_matrix_pdoff_range(test, HAND_WAY_MANUAL, HAND_WAY_SWITCH_OFF, HAND_WAY_PAUSE_429);
}

static void hand_matrix_pdoff_manual_third(ctest_t *test) {
    hand_matrix_pdoff_range(test, HAND_WAY_MANUAL, HAND_WAY_KEY_GONE, HAND_WAY_KEY_GONE);
}

static void hand_matrix_pdoff_desk_first(ctest_t *test) {
    hand_matrix_pdoff_range(test, HAND_WAY_DESK, HAND_WAY_DISABLED, HAND_WAY_SWITCH_OFF);
}

static void hand_matrix_pdoff_desk_second(ctest_t *test) {
    hand_matrix_pdoff_range(test, HAND_WAY_DESK, HAND_WAY_PAUSE_429, HAND_WAY_KEY_GONE);
}

static void hand_matrix_pdoff_disabled_first(ctest_t *test) {
    hand_matrix_pdoff_range(test, HAND_WAY_DISABLED, HAND_WAY_SWITCH_OFF, HAND_WAY_PAUSE_429);
}

static void hand_matrix_pdoff_disabled_second(ctest_t *test) {
    hand_matrix_pdoff_range(test, HAND_WAY_DISABLED, HAND_WAY_KEY_GONE, HAND_WAY_KEY_GONE);
}

static void hand_matrix_pdoff_switch_off(ctest_t *test) {
    hand_matrix_pdoff_range(test, HAND_WAY_SWITCH_OFF, HAND_WAY_PAUSE_429, HAND_WAY_KEY_GONE);
}

static void hand_matrix_pdoff_pause(ctest_t *test) {
    hand_matrix_pdoff_range(test, HAND_WAY_PAUSE_429, HAND_WAY_KEY_GONE, HAND_WAY_KEY_GONE);
}

CTEST_SUITE("club_hand_matrix_pairs_due_off",
            {"manual_first", hand_matrix_pdoff_manual_first},
            {"manual_second", hand_matrix_pdoff_manual_second},
            {"manual_third", hand_matrix_pdoff_manual_third},
            {"desk_first", hand_matrix_pdoff_desk_first},
            {"desk_second", hand_matrix_pdoff_desk_second},
            {"disabled_first", hand_matrix_pdoff_disabled_first},
            {"disabled_second", hand_matrix_pdoff_disabled_second},
            {"switch_off", hand_matrix_pdoff_switch_off},
            {"pause", hand_matrix_pdoff_pause})
