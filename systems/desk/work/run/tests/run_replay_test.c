#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/run/tests/run_bench.h"

static run_bench_trace trace_first;
static run_bench_trace trace_second;
static run_state saved_state;
static run_state old_log_saved_state;

static void play_one_step(ctest_t *test, run_bench_trace *trace, uint16_t step_index, uint8_t frame_seed) {
    CHECK_EQ_I64(test, run_bench_tick(1), EVTEST_OK);
    run_bench_record_outputs(trace);
    CHECK_EQ_I64(test, run_bench_input_done(1), EVTEST_OK);
    run_bench_record_outputs(trace);
    CHECK_EQ_I64(test, run_bench_frame(frame_seed, step_index), EVTEST_OK);
    run_bench_record_outputs(trace);
    CHECK_EQ_I64(test, run_bench_answer(WORK_VERIFY_YES, 1, step_index), EVTEST_OK);
    run_bench_record_outputs(trace);
}

static void play_script(ctest_t *test, run_bench_trace *trace) {
    run_step steps[3];
    memset(trace, 0, sizeof *trace);
    run_bench_make_step(&steps[0], WORK_STEP_MOVE, WORK_STEP_FLAG_LANDMARK, 10);
    run_bench_make_step(&steps[1], WORK_STEP_TYPE, WORK_STEP_FLAG_PREVIEW, 10);
    memcpy(steps[1].text_ref, "body_text", 9);
    run_bench_make_step(&steps[2], WORK_STEP_CLICK, WORK_STEP_FLAG_SUBMIT, 10);
    CHECK(test, run_bench_open());
    CHECK_EQ_I64(test, run_bench_load(steps, 3, 2, 100), EVTEST_OK);
    run_bench_record_outputs(trace);
    CHECK_EQ_I64(test, run_bench_want(0, 17), EVTEST_OK);
    run_bench_record_outputs(trace);
    CHECK_EQ_I64(test, run_bench_gate_open(1, 2), EVTEST_OK);
    run_bench_record_outputs(trace);
    play_one_step(test, trace, 0, 1);
    CHECK_EQ_I64(test, run_bench_tick(1), EVTEST_OK);
    run_bench_record_outputs(trace);
    CHECK_EQ_I64(test, run_bench_input_done(1), EVTEST_OK);
    run_bench_record_outputs(trace);
    CHECK_EQ_I64(test, run_bench_frame(2, 1), EVTEST_OK);
    run_bench_record_outputs(trace);
    CHECK_EQ_I64(test, run_bench_preview_ended(1, 1, 1, 1), EVTEST_OK);
    run_bench_record_outputs(trace);
    play_one_step(test, trace, 2, 3);
    CHECK_EQ_I64(test, run_bench_readback_ended(1, WORK_RB_RES_LIVE, WORK_STOP_NONE, WORK_NEXT_NONE), EVTEST_OK);
    run_bench_record_outputs(trace);
}

static void t_replay_produces_identical_events_and_state(ctest_t *test) {
    play_script(test, &trace_first);
    CHECK_EQ_U64(test, run_last_result(run_bench_state()), 1);
    memcpy(&saved_state, run_bench_state(), sizeof saved_state);
    CHECK_EQ_I64(test, evtest_kit_refold(run_bench_kit()), EVTEST_OK);
    CHECK_EQ_I64(test, memcmp(&saved_state, run_bench_state(), sizeof saved_state), 0);
    play_script(test, &trace_second);
    CHECK(test, trace_first.count > 0);
    CHECK_EQ_U64(test, trace_first.count, trace_second.count);
    CHECK_EQ_I64(test, memcmp(&trace_first, &trace_second, sizeof trace_first), 0);
}

typedef struct run_replay_raw {
    uint64_t seq;
    uint32_t len;
    uint16_t kind;
    uint16_t reserved;
    const void *payload;
} run_replay_raw;

static void run_replay_fold_legacy(evtest_kit *kit, const run_replay_raw *item) {
    ev_head head = {.len = item->len, .kind = item->kind, .seq = item->seq, .time_us = INT64_C(1700000000000000)};
    evstep_fold(&kit->bench.plan, 0u, &head, item->payload);
}

static void t_run_old_log_move_with_click_folds_equal(ctest_t *test) {
    static _Alignas(8) unsigned char pb_buf[WORK_PLAYBOOK_LOADED_BYTES + WORK_STEP_BYTES];
    static const work_run_started started = {.run_id = 1u, .step_count = 1u, .site_id = 7u};
    static const work_step_started st_act = {.run_id = 1u, .step_index = 0u, .step_kind = WORK_STEP_MOVE,
                                             .phase = WORK_PHASE_ACT, .attempt = 1u};
    static const work_guest_click_wanted old_click = {.pos_x = 400u, .pos_y = 300u, .site_id = 7u, .button = 1u};
    static const work_step_ended st_end = {.run_id = 1u, .step_index = 0u, .result = WORK_STEP_RES_OK};
    static const work_run_ended run_end = {.run_id = 1u, .last_step = 0u, .result = WORK_RESULT_DONE};
    work_playbook_loaded header = {.wait_budget_ticks = 100u, .step_count = 1u, .gate_step = 0u};
    run_step step;
    uint32_t bytes;
    run_bench_make_step(&step, WORK_STEP_MOVE, 0u, 10u);
    run_bench_fill(header.playbook_hash, WORK_HASH_BYTES, 17u);
    bytes = run_pack_playbook(&header, &step, pb_buf, sizeof pb_buf);
    const run_replay_raw rows[6] = {
        {1u, bytes, WORK_PLAYBOOK_LOADED, 0u, pb_buf}, {2u, sizeof started, WORK_RUN_STARTED, 0u, &started},
        {3u, sizeof st_act, WORK_STEP_STARTED, 0u, &st_act}, {4u, sizeof old_click, WORK_GUEST_CLICK_WANTED, 0u, &old_click},
        {5u, sizeof st_end, WORK_STEP_ENDED, 0u, &st_end}, {6u, sizeof run_end, WORK_RUN_ENDED, 0u, &run_end},
    };
    CHECK(test, bytes > 0u && run_bench_open());
    for (uint32_t idx = 0u; idx < 6u; idx++) run_replay_fold_legacy(run_bench_kit(), &rows[idx]);
    CHECK(test, !run_is_active(run_bench_state()));
    CHECK_EQ_U64(test, run_steps_taken(run_bench_state()), 1);
    CHECK_EQ_U64(test, run_last_result(run_bench_state()), 1);
    CHECK_EQ_U64(test, run_current_state(run_bench_state()), 4);
}

static void t_run_old_log_unavailable_answer_replays_same(ctest_t *test) {
    run_step step;
    run_bench_make_step(&step, WORK_STEP_WAIT, 0, 10);
    CHECK(test, run_bench_open());
    CHECK_EQ_I64(test, run_bench_load(&step, 1, 0, 100), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_want(0, 17), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_frame(21, 0), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_answer(WORK_VERIFY_UNAVAILABLE, 1, 0), EVTEST_OK);
    CHECK(test, run_bench_out_ended(2, 6, 2));
    memcpy(&old_log_saved_state, run_bench_state(), sizeof old_log_saved_state);
    CHECK_EQ_I64(test, evtest_kit_refold(run_bench_kit()), EVTEST_OK);
    CHECK_EQ_MEM(test, &old_log_saved_state, sizeof old_log_saved_state,
                 run_bench_state(), sizeof old_log_saved_state);
    CHECK_EQ_U64(test, run_last_result(run_bench_state()), 2);
    CHECK_EQ_U64(test, run_last_stop_reason(run_bench_state()), 6);
}

CTEST_SUITE("run_replay",
            {"replay_produces_identical_events_and_state", t_replay_produces_identical_events_and_state},
            {"run_old_log_move_with_click_folds_equal", t_run_old_log_move_with_click_folds_equal},
            {"run_old_log_unavailable_answer_replays_same", t_run_old_log_unavailable_answer_replays_same})
