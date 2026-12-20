#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/evidence/tests/evidence_bench.h"

static evidence_state cap_state;

static void seed_full_runs(uint32_t live_short_run) {
    memset(&cap_state, 0, sizeof cap_state);
    cap_state.next_run_order = 256;
    cap_state.run_count = 256;
    cap_state.frame_count = 256;
    for (uint32_t index = 0; index < 256; index++) {
        uint32_t run_id = index + 1u;
        cap_state.runs[index].used = 1;
        cap_state.runs[index].run_id = run_id;
        cap_state.runs[index].order_rank = run_id;
        cap_state.runs[index].frame_count = 1;
        cap_state.frames[index].used = 1;
        cap_state.frames[index].run_id = run_id;
        cap_state.frames[index].retention_class = 2;
        cap_state.frames[index].removed = run_id == live_short_run ? 0u : 1u;
        cap_state.frames[index].captured_time_us = evidence_bench_time_us(0);
        cap_state.frames[index].removed_time_us = evidence_bench_time_us(100);
        evidence_bench_fill(cap_state.frames[index].frame_hash, 32, (uint8_t)(index & 0xFFu));
    }
}

static void t_evicts_oldest_run_with_all_short_frames_removed(ctest_t *test) {
    evidence_run_info info;
    seed_full_runs(1u);
    CHECK(test, evidence_bench_open());
    CHECK(test, evidence_bench_preset(&cap_state));
    CHECK_EQ_I64(test, evidence_bench_start_run(300, 1, 2, evidence_bench_time_us(200)), EVTEST_OK);
    CHECK_EQ_U64(test, evidence_run_count(evidence_bench_state()), 256);
    CHECK(test, evidence_get_run(evidence_bench_state(), 1, &info));
    CHECK(test, !evidence_get_run(evidence_bench_state(), 2, &info));
    CHECK(test, evidence_get_run(evidence_bench_state(), 300, &info));
}

static void t_refuses_eviction_when_all_runs_hold_live_short_frames(ctest_t *test) {
    evidence_run_info info;
    seed_full_runs(0u);
    for (uint32_t index = 0; index < 256; index++) {
        cap_state.frames[index].removed = 0u;
    }
    CHECK(test, evidence_bench_open());
    CHECK(test, evidence_bench_preset(&cap_state));
    CHECK_EQ_I64(test, evidence_bench_start_run(301, 1, 2, evidence_bench_time_us(200)), EVTEST_OK);
    CHECK_EQ_U64(test, evidence_run_count(evidence_bench_state()), 256);
    CHECK(test, evidence_get_run(evidence_bench_state(), 1, &info));
    CHECK(test, !evidence_get_run(evidence_bench_state(), 301, &info));
}

static void t_frame_capacity_evicts_oldest_evictable_run_with_frames(ctest_t *test) {
    evidence_bench_frame_args extra = {.hash_seed = 99, .step_num = 0, .time_us = evidence_bench_time_us(300)};
    evidence_run_info info;
    memset(&cap_state, 0, sizeof cap_state);
    cap_state.run_count = 3;
    cap_state.next_run_order = 3;
    cap_state.frame_count = 4096;
    cap_state.active_run_id = 3;
    cap_state.has_active_run = 1;
    for (uint32_t index = 0; index < 3; index++) {
        cap_state.runs[index].used = 1;
        cap_state.runs[index].run_id = index + 1u;
        cap_state.runs[index].order_rank = index + 1u;
        cap_state.runs[index].active = index == 2u ? 1u : 0u;
    }
    for (uint32_t index = 0; index < 4096; index++) {
        cap_state.frames[index].used = 1;
        cap_state.frames[index].run_id = index == 0u ? 1u : 2u;
        cap_state.frames[index].retention_class = 2;
        cap_state.frames[index].removed = index == 0u ? 0u : 1u;
    }
    CHECK(test, evidence_bench_open());
    CHECK(test, evidence_bench_preset(&cap_state));
    CHECK_EQ_I64(test, evidence_bench_frame(&extra), EVTEST_OK);
    CHECK(test, evidence_get_run(evidence_bench_state(), 1, &info));
    CHECK(test, !evidence_get_run(evidence_bench_state(), 2, &info));
    CHECK_EQ_U64(test, evidence_frame_count(evidence_bench_state()), 2);
}

CTEST_SUITE("evidence_capacity",
            {"evicts_oldest_run_with_all_short_frames_removed", t_evicts_oldest_run_with_all_short_frames_removed},
            {"refuses_eviction_when_all_runs_hold_live_short_frames",
             t_refuses_eviction_when_all_runs_hold_live_short_frames},
            {"frame_capacity_evicts_oldest_evictable_run_with_frames",
             t_frame_capacity_evicts_oldest_evictable_run_with_frames})
