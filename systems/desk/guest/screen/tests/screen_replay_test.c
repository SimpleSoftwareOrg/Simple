#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/guest/screen/tests/screen_bench.h"

static scr_bench_trace replay_first;
static scr_bench_trace replay_second;

typedef struct replay_capture {
    uint32_t step_num;
    uint32_t bytes;
    uint8_t seed;
    uint8_t short_lived;
} replay_capture;

static bool run_capture_step(const replay_capture *spec, scr_bench_trace *trace) {
    uint8_t hash[32];
    scr_bench_fill_hash(hash, spec->seed);
    if (scr_bench_wanted(spec->step_num, spec->short_lived) != EVTEST_OK) return false;
    if (scr_bench_captured(hash, spec->bytes, 1280, 800) != EVTEST_OK) return false;
    scr_bench_record_output(trace);
    return true;
}

static bool run_lock_and_fail_steps(scr_bench_trace *trace) {
    if (scr_bench_lock() != EVTEST_OK) return false;
    if (scr_bench_wanted(2, 0) != EVTEST_OK) return false;
    scr_bench_record_output(trace);
    if (scr_bench_unlock() != EVTEST_OK) return false;
    if (scr_bench_wanted(3, 1) != EVTEST_OK) return false;
    if (scr_bench_failed(9) != EVTEST_OK) return false;
    scr_bench_record_output(trace);
    return true;
}

static bool run_screen_script(scr_bench_trace *trace) {
    replay_capture first = {.step_num = 1, .bytes = 2048, .seed = 10, .short_lived = 0};
    replay_capture second = {.step_num = 4, .bytes = 4096, .seed = 20, .short_lived = 1};
    memset(trace, 0, sizeof *trace);
    if (!scr_bench_open()) return false;
    if (scr_bench_set_size(1280, 800) != EVTEST_OK) return false;
    if (!run_capture_step(&first, trace)) return false;
    if (!run_lock_and_fail_steps(trace)) return false;
    return run_capture_step(&second, trace);
}

static void t_replay_same_log_emits_identical_bytes(ctest_t *test) {
    CHECK(test, run_screen_script(&replay_first));
    CHECK(test, run_screen_script(&replay_second));
    CHECK_EQ_U64(test, replay_first.count, 4);
    CHECK_EQ_U64(test, replay_first.count, replay_second.count);
    CHECK_EQ_MEM(test, replay_first.items, (size_t)replay_first.count * sizeof(scr_bench_record),
                 replay_second.items, (size_t)replay_second.count * sizeof(scr_bench_record));
}

static void t_refold_rebuilds_identical_state(ctest_t *test) {
    static screen_state saved_state;
    CHECK(test, run_screen_script(&replay_first));
    memcpy(&saved_state, scr_bench_state(), sizeof saved_state);
    CHECK_EQ_I64(test, evtest_kit_refold(scr_bench_kit()), EVTEST_OK);
    CHECK_EQ_MEM(test, &saved_state, sizeof saved_state, scr_bench_state(), sizeof saved_state);
}

CTEST_SUITE("screen_replay",
            {"replay_same_log_emits_identical_bytes", t_replay_same_log_emits_identical_bytes},
            {"refold_rebuilds_identical_state", t_refold_rebuilds_identical_state})
