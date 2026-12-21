#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/guest/screen/tests/screen_bench.h"

static void t_landmark_probe_capture_allowed_while_locked(ctest_t *test) {
    uint8_t hash[32];
    guest_screen_frame frame = {0};
    scr_bench_fill_hash(hash, 23);
    CHECK(test, scr_bench_open());
    CHECK_EQ_I64(test, scr_bench_set_size(1280, 800), EVTEST_OK);
    CHECK_EQ_I64(test, scr_bench_lock(), EVTEST_OK);
    CHECK_EQ_I64(test, scr_bench_wanted((uint32_t)GUEST_SCREEN_LANDMARK_STEP, 1), EVTEST_OK);
    CHECK_EQ_U64(test, scr_bench_outputs(), 1);
    CHECK_EQ_U64(test, scr_bench_out_kind(0), GUEST_DRIVER_SCREEN_WANTED);
    CHECK(test, scr_bench_out_refused(1) == false);
    CHECK_EQ_I64(test, scr_bench_captured(hash, 1024, 1280, 800), EVTEST_OK);
    CHECK(test, scr_bench_out_frame(&frame));
    CHECK_EQ_U64(test, frame.step_num, GUEST_SCREEN_LANDMARK_STEP);
    CHECK_EQ_U64(test, frame.short_lived, 1);
    CHECK_EQ_U64(test, screen_frame_count(scr_bench_state()), 1);
}

static void t_other_steps_still_refused_while_locked(ctest_t *test) {
    CHECK(test, scr_bench_open());
    CHECK_EQ_I64(test, scr_bench_set_size(1280, 800), EVTEST_OK);
    CHECK_EQ_I64(test, scr_bench_lock(), EVTEST_OK);
    CHECK_EQ_I64(test, scr_bench_wanted(7, 1), EVTEST_OK);
    CHECK(test, scr_bench_out_refused(1));
}

CTEST_SUITE("screen_landmark",
            {"landmark_probe_capture_allowed_while_locked", t_landmark_probe_capture_allowed_while_locked},
            {"other_steps_still_refused_while_locked", t_other_steps_still_refused_while_locked})
