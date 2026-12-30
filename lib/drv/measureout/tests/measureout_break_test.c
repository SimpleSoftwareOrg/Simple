#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/drv/measureout/tests/measureout_kit.h"

enum { LEAST_BYTES = 512, STREAM_BYTES = MEASUREOUT_KIT_SOURCE_FRAME + 6 * MEASUREOUT_KIT_STEP_FRAME, SECOND_MS = 1000, CUT_STEP = 7 };

static measureout_kit kit;

static void dies_after(uint64_t bytes) {
    kit.is_there = true;
    kit.lives = bytes;
}

static void t_a_broken_frame_comes_again_whole(ctest_t *test) {
    uint32_t halves = 0;
    for (uint32_t cut = 0; cut < STREAM_BYTES; cut++) {
        CHECK(test, measureout_kit_open(&kit, LEAST_BYTES));
        measureout_kit_say(&kit, 6);
        dies_after(cut);
        measureout_kit_turn(&kit, 0);
        CHECK(test, !kit.is_there && kit.connections == 1u);
        dies_after(UINT64_MAX);
        measureout_kit_turn(&kit, SECOND_MS - 1);
        CHECK_EQ_U64(test, kit.tries, 1);
        measureout_kit_turn(&kit, SECOND_MS);
        CHECK_EQ_U64(test, kit.connections, 2);
        CHECK_EQ_U64(test, kit.arrived, 6);
        CHECK(test, measureout_kit_is_exact(&kit));
        halves += kit.halves;
    }
    CHECK_EQ_U64(test, halves, STREAM_BYTES - 7);
}

static void run_two_breaks(uint32_t first_cut, uint32_t second_cut) {
    (void)measureout_kit_open(&kit, LEAST_BYTES);
    measureout_kit_say(&kit, 9);
    dies_after(first_cut);
    measureout_kit_turn(&kit, 0);
    measureout_kit_say(&kit, 8);
    dies_after(second_cut);
    measureout_kit_turn(&kit, SECOND_MS);
    measureout_kit_say(&kit, 7);
    dies_after(UINT64_MAX);
    measureout_kit_turn(&kit, 2 * SECOND_MS);
    measureout_kit_say(&kit, 1);
    measureout_kit_turn(&kit, 3 * SECOND_MS);
}

static void t_the_dropped_number_is_exact_over_two_breaks(ctest_t *test) {
    uint32_t several = 0;
    for (uint32_t first_cut = 0; first_cut < STREAM_BYTES; first_cut += CUT_STEP) {
        for (uint32_t second_cut = 0; second_cut < STREAM_BYTES; second_cut++) {
            run_two_breaks(first_cut, second_cut);
            CHECK(test, kit.connections == 3u && kit.dropped > 0u && measureout_kit_is_exact(&kit));
            several += kit.lost_records > 1u ? 1u : 0u;
        }
    }
    CHECK(test, several > 1000u);
}

static void t_a_closed_one_says_nothing(ctest_t *test) {
    CHECK(test, measureout_kit_open(&kit, LEAST_BYTES));
    kit.is_there = true;
    measureout_kit_say(&kit, 1);
    measureout_kit_turn(&kit, 0);
    measureout_close(&kit.out);
    measureout_kit_say(&kit, 1);
    measureout_kit_turn(&kit, SECOND_MS);
    CHECK(test, kit.arrived == 1u && kit.connections == 1u && kit.wrong == 0u);
}

CTEST_SUITE("measureout_break",
            {"a_broken_frame_comes_again_whole", t_a_broken_frame_comes_again_whole},
            {"the_dropped_number_is_exact_over_two_breaks", t_the_dropped_number_is_exact_over_two_breaks},
            {"a_closed_one_says_nothing", t_a_closed_one_says_nothing})
