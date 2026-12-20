#include "ctest/ctest.h"
#include "systems/desk/guest/screen/tests/screen_bench.h"

static void t_size_set_sets_fixed_display_size(ctest_t *test) {
    CHECK(test, scr_bench_open());
    CHECK_EQ_I64(test, scr_bench_set_size(1280, 800), EVTEST_OK);
    CHECK_EQ_U64(test, scr_bench_outputs(), 0);
    CHECK_EQ_U64(test, scr_bench_state()->size_set, 1);
    CHECK_EQ_U64(test, scr_bench_state()->display_width, 1280);
    CHECK_EQ_U64(test, scr_bench_state()->display_height, 800);
}

static void t_size_set_refuses_zero_and_oversized(ctest_t *test) {
    CHECK(test, scr_bench_open());
    CHECK_EQ_I64(test, scr_bench_set_size(0, 800), EVTEST_OK);
    CHECK(test, scr_bench_out_refused(9));
    CHECK_EQ_I64(test, scr_bench_set_size(1280, 0), EVTEST_OK);
    CHECK(test, scr_bench_out_refused(9));
    CHECK_EQ_I64(test, scr_bench_set_size(16385, 800), EVTEST_OK);
    CHECK(test, scr_bench_out_refused(9));
    CHECK_EQ_I64(test, scr_bench_set_size(1280, 16385), EVTEST_OK);
    CHECK(test, scr_bench_out_refused(9));
    CHECK_EQ_U64(test, scr_bench_state()->size_set, 0);
}

static void t_wanted_without_size_is_refused(ctest_t *test) {
    CHECK(test, scr_bench_open());
    CHECK_EQ_I64(test, scr_bench_wanted(1, 0), EVTEST_OK);
    CHECK(test, scr_bench_out_refused(3));
    CHECK(test, !screen_is_capturing(scr_bench_state()));
}

static void t_wanted_while_locked_is_refused(ctest_t *test) {
    CHECK(test, scr_bench_open());
    CHECK_EQ_I64(test, scr_bench_set_size(1280, 800), EVTEST_OK);
    CHECK_EQ_I64(test, scr_bench_lock(), EVTEST_OK);
    CHECK(test, screen_is_console_locked(scr_bench_state()));
    CHECK_EQ_I64(test, scr_bench_wanted(2, 0), EVTEST_OK);
    CHECK(test, scr_bench_out_refused(1));
    CHECK(test, !screen_is_capturing(scr_bench_state()));
    CHECK_EQ_I64(test, scr_bench_unlock(), EVTEST_OK);
    CHECK(test, !screen_is_console_locked(scr_bench_state()));
    CHECK_EQ_I64(test, scr_bench_wanted(2, 0), EVTEST_OK);
    CHECK_EQ_U64(test, scr_bench_outputs(), 1);
    CHECK_EQ_U64(test, scr_bench_out_kind(0), 4129);
    CHECK_EQ_U64(test, scr_bench_out_len(0), 8);
    CHECK(test, screen_is_capturing(scr_bench_state()));
}

static void t_wanted_while_capturing_is_refused(ctest_t *test) {
    CHECK(test, scr_bench_open());
    CHECK_EQ_I64(test, scr_bench_set_size(1280, 800), EVTEST_OK);
    CHECK_EQ_I64(test, scr_bench_wanted(1, 0), EVTEST_OK);
    CHECK(test, screen_is_capturing(scr_bench_state()));
    CHECK_EQ_I64(test, scr_bench_wanted(2, 0), EVTEST_OK);
    CHECK(test, scr_bench_out_refused(2));
    CHECK(test, screen_is_capturing(scr_bench_state()));
    CHECK_EQ_U64(test, scr_bench_state()->pending_step, 1);
}

static void t_wanted_bad_short_lived_flag_is_refused(ctest_t *test) {
    CHECK(test, scr_bench_open());
    CHECK_EQ_I64(test, scr_bench_set_size(1280, 800), EVTEST_OK);
    CHECK_EQ_I64(test, scr_bench_wanted(3, 2), EVTEST_OK);
    CHECK(test, scr_bench_out_refused_detail(4, 2));
    CHECK(test, !screen_is_capturing(scr_bench_state()));
}

static void t_capture_stores_one_frame_event_with_hash_size_step(ctest_t *test) {
    uint8_t hash[32];
    guest_screen_frame frame = {0};
    scr_bench_fill_hash(hash, 11);
    CHECK(test, scr_bench_open());
    CHECK_EQ_I64(test, scr_bench_set_size(1280, 800), EVTEST_OK);
    CHECK_EQ_I64(test, scr_bench_wanted(7, 0), EVTEST_OK);
    CHECK_EQ_I64(test, scr_bench_captured(hash, 4096, 1280, 800), EVTEST_OK);
    CHECK(test, scr_bench_out_frame(&frame));
    CHECK_EQ_U64(test, scr_bench_out_len(0), 64);
    CHECK_EQ_U64(test, frame.frame_seq, 1);
    CHECK_EQ_U64(test, frame.step_num, 7);
    CHECK_EQ_U64(test, frame.byte_len, 4096);
    CHECK_EQ_U64(test, frame.width, 1280);
    CHECK_EQ_U64(test, frame.height, 800);
    CHECK_EQ_U64(test, frame.short_lived, 0);
    CHECK_EQ_MEM(test, frame.hash, 32, hash, 32);
    CHECK(test, !screen_is_capturing(scr_bench_state()));
    CHECK_EQ_U64(test, screen_frame_count(scr_bench_state()), 1);
}

static void t_capture_carries_short_lived_mark(ctest_t *test) {
    uint8_t hash[32];
    guest_screen_frame frame = {0};
    guest_screen_frame last = {0};
    scr_bench_fill_hash(hash, 42);
    CHECK(test, scr_bench_open());
    CHECK_EQ_I64(test, scr_bench_set_size(1280, 800), EVTEST_OK);
    CHECK_EQ_I64(test, scr_bench_wanted(9, 1), EVTEST_OK);
    CHECK_EQ_I64(test, scr_bench_captured(hash, 16777216, 1280, 800), EVTEST_OK);
    CHECK(test, scr_bench_out_frame(&frame));
    CHECK_EQ_U64(test, frame.short_lived, 1);
    CHECK_EQ_U64(test, frame.byte_len, 16777216);
    CHECK(test, screen_last_frame(scr_bench_state(), &last));
    CHECK_EQ_U64(test, last.short_lived, 1);
    CHECK_EQ_U64(test, last.step_num, 9);
}

static void t_driver_failure_ends_capture_with_refusal_no_frame(ctest_t *test) {
    CHECK(test, scr_bench_open());
    CHECK_EQ_I64(test, scr_bench_set_size(1280, 800), EVTEST_OK);
    CHECK_EQ_I64(test, scr_bench_wanted(4, 0), EVTEST_OK);
    CHECK_EQ_I64(test, scr_bench_failed(77), EVTEST_OK);
    CHECK(test, scr_bench_out_refused_detail(5, 77));
    CHECK(test, !screen_is_capturing(scr_bench_state()));
    CHECK_EQ_U64(test, screen_frame_count(scr_bench_state()), 0);
}

static void t_captured_while_locked_refuses_and_stores_no_frame(ctest_t *test) {
    uint8_t hash[32];
    scr_bench_fill_hash(hash, 5);
    CHECK(test, scr_bench_open());
    CHECK_EQ_I64(test, scr_bench_set_size(1280, 800), EVTEST_OK);
    CHECK_EQ_I64(test, scr_bench_wanted(1, 0), EVTEST_OK);
    CHECK_EQ_I64(test, scr_bench_lock(), EVTEST_OK);
    CHECK_EQ_I64(test, scr_bench_captured(hash, 1024, 1280, 800), EVTEST_OK);
    CHECK(test, scr_bench_out_refused(1));
    CHECK(test, !screen_is_capturing(scr_bench_state()));
    CHECK_EQ_U64(test, screen_frame_count(scr_bench_state()), 0);
}

static void t_captured_size_mismatch_refuses_and_stores_no_frame(ctest_t *test) {
    uint8_t hash[32];
    scr_bench_fill_hash(hash, 9);
    CHECK(test, scr_bench_open());
    CHECK_EQ_I64(test, scr_bench_set_size(1280, 800), EVTEST_OK);
    CHECK_EQ_I64(test, scr_bench_wanted(1, 0), EVTEST_OK);
    CHECK_EQ_I64(test, scr_bench_captured(hash, 1024, 1024, 800), EVTEST_OK);
    CHECK(test, scr_bench_out_refused_detail(6, 1));
    CHECK_EQ_I64(test, scr_bench_wanted(2, 0), EVTEST_OK);
    CHECK_EQ_I64(test, scr_bench_captured(hash, 1024, 1280, 720), EVTEST_OK);
    CHECK(test, scr_bench_out_refused_detail(6, 2));
    CHECK_EQ_I64(test, scr_bench_wanted(3, 0), EVTEST_OK);
    CHECK_EQ_I64(test, scr_bench_captured(hash, 1024, 640, 480), EVTEST_OK);
    CHECK(test, scr_bench_out_refused_detail(6, 3));
    CHECK_EQ_U64(test, screen_frame_count(scr_bench_state()), 0);
}

static void t_captured_empty_or_over_16mib_refuses_and_stores_no_frame(ctest_t *test) {
    uint8_t hash[32];
    scr_bench_fill_hash(hash, 19);
    CHECK(test, scr_bench_open());
    CHECK_EQ_I64(test, scr_bench_set_size(1280, 800), EVTEST_OK);
    CHECK_EQ_I64(test, scr_bench_wanted(1, 0), EVTEST_OK);
    CHECK_EQ_I64(test, scr_bench_captured(hash, 0, 1280, 800), EVTEST_OK);
    CHECK(test, scr_bench_out_refused(7));
    CHECK_EQ_I64(test, scr_bench_wanted(2, 0), EVTEST_OK);
    CHECK_EQ_I64(test, scr_bench_captured(hash, 16777217, 1280, 800), EVTEST_OK);
    CHECK(test, scr_bench_out_refused(8));
    CHECK_EQ_U64(test, screen_frame_count(scr_bench_state()), 0);
}

static void t_unsolicited_driver_replies_are_ignored(ctest_t *test) {
    uint8_t hash[32];
    scr_bench_fill_hash(hash, 3);
    CHECK(test, scr_bench_open());
    CHECK_EQ_I64(test, scr_bench_set_size(1280, 800), EVTEST_OK);
    CHECK_EQ_I64(test, scr_bench_captured(hash, 1024, 1280, 800), EVTEST_OK);
    CHECK_EQ_U64(test, scr_bench_outputs(), 0);
    CHECK_EQ_I64(test, scr_bench_failed(12), EVTEST_OK);
    CHECK_EQ_U64(test, scr_bench_outputs(), 0);
    CHECK_EQ_U64(test, screen_frame_count(scr_bench_state()), 0);
}

CTEST_SUITE("screen_capture",
            {"size_set_sets_fixed_display_size", t_size_set_sets_fixed_display_size},
            {"size_set_refuses_zero_and_oversized", t_size_set_refuses_zero_and_oversized},
            {"wanted_without_size_is_refused", t_wanted_without_size_is_refused},
            {"wanted_while_locked_is_refused", t_wanted_while_locked_is_refused},
            {"wanted_while_capturing_is_refused", t_wanted_while_capturing_is_refused},
            {"wanted_bad_short_lived_flag_is_refused", t_wanted_bad_short_lived_flag_is_refused},
            {"capture_stores_one_frame_event_with_hash_size_step", t_capture_stores_one_frame_event_with_hash_size_step},
            {"capture_carries_short_lived_mark", t_capture_carries_short_lived_mark},
            {"driver_failure_ends_capture_with_refusal_no_frame", t_driver_failure_ends_capture_with_refusal_no_frame},
            {"captured_while_locked_refuses_and_stores_no_frame", t_captured_while_locked_refuses_and_stores_no_frame},
            {"captured_size_mismatch_refuses_and_stores_no_frame", t_captured_size_mismatch_refuses_and_stores_no_frame},
            {"captured_empty_or_over_16mib_refuses_and_stores_no_frame",
             t_captured_empty_or_over_16mib_refuses_and_stores_no_frame},
            {"unsolicited_driver_replies_are_ignored", t_unsolicited_driver_replies_are_ignored})
