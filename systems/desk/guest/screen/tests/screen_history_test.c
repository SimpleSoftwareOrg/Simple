#include "ctest/ctest.h"
#include "systems/desk/guest/screen/tests/screen_bench.h"

static bool capture_one(uint32_t step_num, uint8_t seed, uint8_t short_lived) {
    uint8_t hash[32];
    scr_bench_fill_hash(hash, seed);
    if (scr_bench_wanted(step_num, short_lived) != EVTEST_OK) return false;
    return scr_bench_captured(hash, 1000u + step_num, 1280, 800) == EVTEST_OK;
}

static void t_history_keeps_last_64_frames_and_drops_older_from_state(ctest_t *test) {
    guest_screen_frame newest = {0};
    guest_screen_frame oldest = {0};
    guest_screen_frame missing = {0};
    uint8_t expect_hash[32];
    CHECK(test, scr_bench_open());
    CHECK_EQ_I64(test, scr_bench_set_size(1280, 800), EVTEST_OK);
    for (uint32_t step_num = 1; step_num <= 70; step_num++) {
        CHECK(test, capture_one(step_num, (uint8_t)(step_num & 0xFFu), (uint8_t)(step_num % 2u)));
    }
    CHECK_EQ_U64(test, screen_frame_count(scr_bench_state()), 70);
    CHECK_EQ_U64(test, screen_history_count(scr_bench_state()), 64);
    CHECK(test, screen_last_frame(scr_bench_state(), &newest));
    CHECK_EQ_U64(test, newest.frame_seq, 70);
    CHECK_EQ_U64(test, newest.step_num, 70);
    scr_bench_fill_hash(expect_hash, 70);
    CHECK_EQ_MEM(test, newest.hash, 32, expect_hash, 32);
    CHECK(test, screen_history_frame(scr_bench_state(), 63, &oldest));
    CHECK_EQ_U64(test, oldest.frame_seq, 7);
    CHECK_EQ_U64(test, oldest.step_num, 7);
    CHECK(test, !screen_history_frame(scr_bench_state(), 64, &missing));
}

static void t_selectors_report_empty_locked_capturing_and_last_frame(ctest_t *test) {
    guest_screen_frame frame = {0};
    CHECK(test, !screen_is_capturing(NULL));
    CHECK(test, !screen_is_console_locked(NULL));
    CHECK_EQ_U64(test, screen_frame_count(NULL), 0);
    CHECK_EQ_U64(test, screen_history_count(NULL), 0);
    CHECK(test, !screen_last_frame(NULL, &frame));
    CHECK(test, scr_bench_open());
    CHECK(test, !screen_last_frame(scr_bench_state(), &frame));
    CHECK_EQ_U64(test, screen_frame_count(scr_bench_state()), 0);
    CHECK_EQ_U64(test, screen_history_count(scr_bench_state()), 0);
    CHECK(test, !screen_is_capturing(scr_bench_state()));
    CHECK(test, !screen_is_console_locked(scr_bench_state()));
    CHECK_EQ_I64(test, scr_bench_set_size(1280, 800), EVTEST_OK);
    CHECK_EQ_I64(test, scr_bench_wanted(5, 0), EVTEST_OK);
    CHECK(test, screen_is_capturing(scr_bench_state()));
    CHECK_EQ_I64(test, scr_bench_lock(), EVTEST_OK);
    CHECK(test, screen_is_console_locked(scr_bench_state()));
}

static void t_run_started_resets_run_frame_count_and_keeps_seq_monotonic(ctest_t *test) {
    guest_screen_frame last = {0};
    CHECK(test, scr_bench_open());
    CHECK_EQ_I64(test, scr_bench_set_size(1280, 800), EVTEST_OK);
    CHECK(test, capture_one(1, 1, 0));
    CHECK(test, capture_one(2, 2, 1));
    CHECK_EQ_U64(test, screen_frame_count(scr_bench_state()), 2);
    CHECK_EQ_I64(test, scr_bench_start_run(99, 3), EVTEST_OK);
    CHECK_EQ_U64(test, screen_frame_count(scr_bench_state()), 0);
    CHECK_EQ_U64(test, screen_history_count(scr_bench_state()), 2);
    CHECK(test, capture_one(1, 3, 0));
    CHECK_EQ_U64(test, screen_frame_count(scr_bench_state()), 1);
    CHECK(test, screen_last_frame(scr_bench_state(), &last));
    CHECK_EQ_U64(test, last.frame_seq, 3);
    CHECK_EQ_U64(test, last.step_num, 1);
}

CTEST_SUITE("screen_history",
            {"history_keeps_last_64_frames_and_drops_older_from_state",
             t_history_keeps_last_64_frames_and_drops_older_from_state},
            {"selectors_report_empty_locked_capturing_and_last_frame",
             t_selectors_report_empty_locked_capturing_and_last_frame},
            {"run_started_resets_run_frame_count_and_keeps_seq_monotonic",
             t_run_started_resets_run_frame_count_and_keeps_seq_monotonic})
