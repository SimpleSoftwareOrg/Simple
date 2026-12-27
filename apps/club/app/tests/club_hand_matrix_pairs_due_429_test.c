#include "apps/club/app/tests/club_hand_matrix.h"
#include "ctest/ctest.h"

static void hand_matrix_pd429_run_first(ctest_t *test, hand_matrix_way first) {
    hand_matrix_tally local = {0};
    for (uint32_t second = (uint32_t)first + 1u; second < HAND_WAYS_COUNT; second++) {
        for (uint32_t kind = 0u; kind < 3u; kind++) {
            hand_matrix_cell cell = {
                .wait_kind = HAND_WAIT_DUE_429,
                .first_way = first,
                .second_way = (hand_matrix_way)second,
                .back_when = HAND_BACK_AFTER_TICK,
                .pair_mode = kind == 2u ? 2u : 1u,
                .second_first = kind == 1u ? 1u : 0u
            };
            CHECK_EQ_U64(test, hand_matrix_run_cell(&cell, &local, NULL, 0u), 0u);
        }
    }
    hand_matrix_print_summary(hand_matrix_way_name(first), &local);
}

static void hand_matrix_pd429_manual_range(ctest_t *test, uint32_t first_second, uint32_t last_second) {
    hand_matrix_tally local = {0};
    for (uint32_t second = first_second; second <= last_second; second++) {
        for (uint32_t kind = 0u; kind < 3u; kind++) {
            hand_matrix_cell cell = {
                .wait_kind = HAND_WAIT_DUE_429,
                .first_way = HAND_WAY_MANUAL,
                .second_way = (hand_matrix_way)second,
                .back_when = HAND_BACK_AFTER_TICK,
                .pair_mode = kind == 2u ? 2u : 1u,
                .second_first = kind == 1u ? 1u : 0u
            };
            CHECK_EQ_U64(test, hand_matrix_run_cell(&cell, &local, NULL, 0u), 0u);
        }
    }
    hand_matrix_print_summary("manual", &local);
}

static void hand_matrix_pd429_manual_first(ctest_t *test) {
    hand_matrix_pd429_manual_range(test, HAND_WAY_DESK, HAND_WAY_SWITCH_OFF);
}

static void hand_matrix_pd429_manual_second(ctest_t *test) {
    hand_matrix_pd429_manual_range(test, HAND_WAY_PAUSE_429, HAND_WAY_KEY_GONE);
}

static void hand_matrix_pd429_desk(ctest_t *test) {
    hand_matrix_pd429_run_first(test, HAND_WAY_DESK);
}

static void hand_matrix_pd429_disabled(ctest_t *test) {
    hand_matrix_pd429_run_first(test, HAND_WAY_DISABLED);
}

static void hand_matrix_pd429_switch_off(ctest_t *test) {
    hand_matrix_pd429_run_first(test, HAND_WAY_SWITCH_OFF);
}

static void hand_matrix_pd429_pause(ctest_t *test) {
    hand_matrix_pd429_run_first(test, HAND_WAY_PAUSE_429);
}

CTEST_SUITE("club_hand_matrix_pairs_due_429",
            {"manual_first", hand_matrix_pd429_manual_first},
            {"manual_second", hand_matrix_pd429_manual_second},
            {"desk", hand_matrix_pd429_desk},
            {"disabled", hand_matrix_pd429_disabled},
            {"switch_off", hand_matrix_pd429_switch_off},
            {"pause", hand_matrix_pd429_pause})
