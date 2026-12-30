#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/guest/input/tests/input_bench.h"

static bench_trace replay_first;
static bench_trace replay_second;

static bool run_script(uint64_t seed, bench_trace *trace) {
    const unsigned char text[] = {'O', 'k', ' ', 0xD0, 0x9F};
    memset(trace, 0, sizeof *trace);
    if (!input_bench_open()) return false;
    if (bench_set_frame(1280, 800) != EVTEST_OK) return false;
    if (bench_set_seed(seed) != EVTEST_OK) return false;
    if (bench_click(640, 400, 1, 0) != EVTEST_OK) return false;
    if (!bench_drain_sent(trace)) return false;
    if (bench_type(text, 5) != EVTEST_OK) return false;
    if (!bench_drain_sent(trace)) return false;
    if (bench_key(GUEST_KEY_ENTER, 0, 0, 0) != EVTEST_OK) return false;
    return bench_drain_sent(trace);
}

static void t_replay_with_same_seed_emits_identical_bytes(ctest_t *test) {
    CHECK(test, run_script(777, &replay_first));
    CHECK(test, run_script(777, &replay_second));
    CHECK(test, replay_first.count > 10);
    CHECK_EQ_U64(test, replay_first.count, replay_second.count);
    CHECK_EQ_MEM(test, replay_first.items, (size_t)replay_first.count * sizeof(bench_record),
                 replay_second.items, (size_t)replay_second.count * sizeof(bench_record));
}

static void t_a_seed_changes_nothing(ctest_t *test) {
    CHECK(test, run_script(777, &replay_first));
    CHECK(test, run_script(778, &replay_second));
    CHECK_EQ_U64(test, replay_first.count, replay_second.count);
    CHECK_EQ_MEM(test, replay_first.items, (size_t)replay_first.count * sizeof(bench_record),
                 replay_second.items, (size_t)replay_second.count * sizeof(bench_record));
}

static void t_refold_rebuilds_identical_state(ctest_t *test) {
    static input_state saved_state;
    CHECK(test, run_script(555, &replay_first));
    memcpy(&saved_state, bench_state(), sizeof saved_state);
    CHECK_EQ_I64(test, evtest_kit_refold(input_bench_kit()), EVTEST_OK);
    CHECK_EQ_MEM(test, &saved_state, sizeof saved_state, bench_state(), sizeof saved_state);
}

CTEST_SUITE("input_replay",
            {"replay_with_same_seed_emits_identical_bytes", t_replay_with_same_seed_emits_identical_bytes},
            {"a_seed_changes_nothing", t_a_seed_changes_nothing},
            {"refold_rebuilds_identical_state", t_refold_rebuilds_identical_state})
