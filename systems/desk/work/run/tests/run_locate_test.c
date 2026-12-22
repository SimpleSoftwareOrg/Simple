#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/run/tests/run_bench.h"

static evtest_rc run_locate_reply(uint8_t answer_code, uint16_t point_x, uint16_t point_y) {
    work_verify_replied event = {0};
    run_bench_fill(event.frame_hash, WORK_HASH_BYTES, 9u);
    event.run_id = 1u;
    event.step_index = 0u;
    event.point_x = point_x;
    event.point_y = point_y;
    event.question_code = WORK_QID_LOCATE_CONTROL;
    event.answer_code = answer_code;
    event.question_kind = WORK_QKIND_STEP;
    return run_bench_step_raw(WORK_VERIFY_REPLIED, &event, sizeof event);
}

static bool run_locate_last_payload(uint16_t kind, void *dest, uint32_t bytes) {
    uint32_t count = run_bench_outputs();
    for (uint32_t index = count; index > 0u; index--) {
        uint32_t position = index - 1u;
        if (run_bench_out_kind(position) != kind) continue;
        if (run_bench_out_len(position) < bytes) return false;
        memcpy(dest, run_bench_out_payload(position), bytes);
        return true;
    }
    return false;
}

static uint32_t run_locate_count_kind(uint16_t kind) {
    uint32_t total = 0u;
    for (uint32_t index = 0u; index < run_bench_outputs(); index++) {
        if (run_bench_out_kind(index) == kind) total += 1u;
    }
    return total;
}

static void run_locate_check_control_stop(ctest_t *test, uint8_t answer_code,
                                          uint16_t point_x, uint16_t point_y) {
    run_step step;
    work_verify_asked asked;
    run_bench_make_step(&step, WORK_STEP_MOVE, WORK_STEP_FLAG_LOCATE, 10u);
    CHECK(test, run_bench_open());
    CHECK_EQ_I64(test, run_bench_load(&step, 1u, 0u, 100u), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_want(0u, 17u), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_frame(1u, 0u), EVTEST_OK);
    CHECK(test, run_locate_last_payload(WORK_VERIFY_ASKED, &asked, sizeof asked));
    CHECK_EQ_U64(test, asked.question_code, WORK_QID_LOCATE_CONTROL);
    CHECK_EQ_I64(test, run_locate_reply(answer_code, point_x, point_y), EVTEST_OK);
    CHECK(test, run_bench_out_ended(WORK_RESULT_STOPPED, WORK_STOP_CONTROL_MISSING, WORK_NEXT_PERSON));
    CHECK(test, !run_is_active(run_bench_state()));
    CHECK_EQ_U64(test, run_last_stop_reason(run_bench_state()), WORK_STOP_CONTROL_MISSING);
    CHECK_EQ_U64(test, run_last_stop_reason(run_bench_state()), 11u);
    CHECK_EQ_U64(test, run_locate_count_kind(RUN_BENCH_FOREIGN_MOVE), 0u);
}

static void t_run_locate_crop_point_moves_to_centre_and_step_goes_on(ctest_t *test) {
    run_step steps[2];
    guest_input_move_wanted move;
    work_verify_asked asked;
    run_bench_make_step(&steps[0], WORK_STEP_MOVE, WORK_STEP_FLAG_LOCATE, 10u);
    run_bench_make_step(&steps[1], WORK_STEP_WAIT, 0u, 10u);
    CHECK(test, run_bench_open());
    CHECK_EQ_I64(test, run_bench_load(steps, 2u, 1u, 100u), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_want(0u, 17u), EVTEST_OK);
    CHECK_EQ_U64(test, run_current_phase(run_bench_state()), WORK_PHASE_LOCATE);
    CHECK_EQ_I64(test, run_bench_frame(1u, 0u), EVTEST_OK);
    CHECK(test, run_locate_last_payload(WORK_VERIFY_ASKED, &asked, sizeof asked));
    CHECK_EQ_U64(test, asked.question_code, WORK_QID_LOCATE_CONTROL);
    CHECK_EQ_I64(test, run_locate_reply(WORK_VERIFY_POINT, 400u, 140u), EVTEST_OK);
    CHECK(test, run_locate_last_payload(RUN_BENCH_FOREIGN_MOVE, &move, sizeof move));
    CHECK_EQ_U64(test, move.pos_x, 400u);
    CHECK_EQ_U64(test, move.pos_y, 140u);
    CHECK_EQ_U64(test, move.site_id, 7u);
    CHECK_EQ_I64(test, run_bench_input_done(1u), EVTEST_OK);
    CHECK_EQ_U64(test, run_current_phase(run_bench_state()), WORK_PHASE_CAPTURE);
    CHECK_EQ_I64(test, run_bench_frame(2u, 0u), EVTEST_OK);
    CHECK_EQ_U64(test, run_current_phase(run_bench_state()), WORK_PHASE_CHECK);
    CHECK(test, run_locate_last_payload(WORK_VERIFY_ASKED, &asked, sizeof asked));
    CHECK_EQ_U64(test, asked.question_code, WORK_QID_SCREEN_MATCHES);
    CHECK_EQ_I64(test, run_bench_answer(WORK_VERIFY_YES, 1u, 0u), EVTEST_OK);
    CHECK(test, run_is_active(run_bench_state()));
    CHECK_EQ_U64(test, run_current_step(run_bench_state()), 1u);
    CHECK_EQ_U64(test, run_current_phase(run_bench_state()), WORK_PHASE_CAPTURE);
}

static void t_run_locate_model_point_moves_there(ctest_t *test) {
    run_step step;
    guest_input_move_wanted move;
    run_bench_make_step(&step, WORK_STEP_MOVE, WORK_STEP_FLAG_LOCATE, 10u);
    CHECK(test, run_bench_open());
    CHECK_EQ_I64(test, run_bench_load(&step, 1u, 0u, 100u), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_want(0u, 17u), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_frame(1u, 0u), EVTEST_OK);
    CHECK_EQ_I64(test, run_locate_reply(WORK_VERIFY_POINT, 321u, 456u), EVTEST_OK);
    CHECK(test, run_locate_last_payload(RUN_BENCH_FOREIGN_MOVE, &move, sizeof move));
    CHECK_EQ_U64(test, move.pos_x, 321u);
    CHECK_EQ_U64(test, move.pos_y, 456u);
    CHECK_EQ_I64(test, run_bench_input_done(1u), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_frame(2u, 0u), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_answer(WORK_VERIFY_YES, 1u, 0u), EVTEST_OK);
    CHECK(test, run_bench_out_ended(WORK_RESULT_DONE, WORK_STOP_NONE, WORK_NEXT_NONE));
}

static void t_run_locate_no_stops_control_missing(ctest_t *test) {
    run_locate_check_control_stop(test, WORK_VERIFY_NO, 0u, 0u);
}

static void t_run_locate_other_answers_stop_control_missing(ctest_t *test) {
    run_locate_check_control_stop(test, WORK_VERIFY_YES, 0u, 0u);
    run_locate_check_control_stop(test, WORK_VERIFY_UNAVAILABLE, 0u, 0u);
    run_locate_check_control_stop(test, WORK_VERIFY_BAD_REPLY, 0u, 0u);
    run_locate_check_control_stop(test, WORK_VERIFY_REFUSED, 0u, 0u);
    run_locate_check_control_stop(test, WORK_VERIFY_ABSENT, 0u, 0u);
}

static void t_run_locate_point_outside_frame_stops(ctest_t *test) {
    run_locate_check_control_stop(test, WORK_VERIFY_POINT, 1280u, 10u);
    run_locate_check_control_stop(test, WORK_VERIFY_POINT, 10u, 800u);
    run_locate_check_control_stop(test, WORK_VERIFY_POINT, 65535u, 65535u);
}

static void t_run_locate_timeout_stops_control_missing(ctest_t *test) {
    run_step step;
    work_verify_asked asked;
    run_bench_make_step(&step, WORK_STEP_MOVE, WORK_STEP_FLAG_LOCATE, 10u);
    CHECK(test, run_bench_open());
    CHECK_EQ_I64(test, run_bench_load(&step, 1u, 0u, 100u), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_want(0u, 17u), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_frame(1u, 0u), EVTEST_OK);
    CHECK(test, run_locate_last_payload(WORK_VERIFY_ASKED, &asked, sizeof asked));
    CHECK_EQ_U64(test, asked.question_code, WORK_QID_LOCATE_CONTROL);
    CHECK_EQ_I64(test, run_bench_tick(4u), EVTEST_OK);
    CHECK(test, run_is_active(run_bench_state()));
    CHECK_EQ_U64(test, run_verify_wait_ticks(run_bench_state()), 4u);
    CHECK_EQ_I64(test, run_bench_tick(1u), EVTEST_OK);
    CHECK(test, run_bench_out_ended(WORK_RESULT_STOPPED, WORK_STOP_CONTROL_MISSING, WORK_NEXT_PERSON));
    CHECK_EQ_U64(test, run_last_stop_reason(run_bench_state()), 11u);
    CHECK_EQ_U64(test, run_locate_count_kind(RUN_BENCH_FOREIGN_MOVE), 0u);
}

static void t_run_locate_tick_cap_applies_to_locate_phase(ctest_t *test) {
    run_step step;
    run_bench_make_step(&step, WORK_STEP_MOVE, WORK_STEP_FLAG_LOCATE, 3u);
    CHECK(test, run_bench_open());
    CHECK_EQ_I64(test, run_bench_load(&step, 1u, 0u, 100u), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_want(0u, 17u), EVTEST_OK);
    CHECK_EQ_U64(test, run_current_phase(run_bench_state()), WORK_PHASE_LOCATE);
    CHECK_EQ_I64(test, run_bench_tick(2u), EVTEST_OK);
    CHECK(test, run_is_active(run_bench_state()));
    CHECK_EQ_I64(test, run_bench_tick(1u), EVTEST_OK);
    CHECK(test, run_bench_out_ended(WORK_RESULT_STOPPED, WORK_STOP_CAP_REACHED, WORK_NEXT_PERSON));
    CHECK_EQ_U64(test, run_last_stop_reason(run_bench_state()), WORK_STOP_CAP_REACHED);
    CHECK_EQ_U64(test, run_last_stop_reason(run_bench_state()), 4u);
}

static void t_run_locate_wait_budget_applies_to_locate_phase(ctest_t *test) {
    run_step step;
    run_bench_make_step(&step, WORK_STEP_MOVE, WORK_STEP_FLAG_LOCATE, 10u);
    CHECK(test, run_bench_open());
    CHECK_EQ_I64(test, run_bench_load(&step, 1u, 0u, 3u), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_want(0u, 17u), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_tick(2u), EVTEST_OK);
    CHECK(test, run_is_active(run_bench_state()));
    CHECK_EQ_I64(test, run_bench_tick(1u), EVTEST_OK);
    CHECK(test, run_bench_out_ended(WORK_RESULT_STOPPED, WORK_STOP_CAP_REACHED, WORK_NEXT_PERSON));
    CHECK_EQ_U64(test, run_total_wait_ticks(run_bench_state()), 3u);
}

static void run_locate_check_move_started(const run_bench_trace *trace, ctest_t *test) {
    work_step_started started;
    guest_input_move_wanted move;
    work_verify_asked asked;
    work_step_ended ended;
    work_run_ended run_end;
    memcpy(&started, trace->items[1].bytes, sizeof started);
    CHECK_EQ_U64(test, started.phase, WORK_PHASE_ACT);
    memcpy(&move, trace->items[2].bytes, sizeof move);
    CHECK_EQ_U64(test, move.pos_x, 100u);
    CHECK_EQ_U64(test, move.pos_y, 200u);
    CHECK_EQ_U64(test, move.site_id, 7u);
    memcpy(&asked, trace->items[7].bytes, sizeof asked);
    CHECK_EQ_U64(test, asked.question_code, WORK_QID_SCREEN_MATCHES);
    memcpy(&ended, trace->items[8].bytes, sizeof ended);
    CHECK_EQ_U64(test, ended.result, WORK_STEP_RES_OK);
    memcpy(&run_end, trace->items[9].bytes, sizeof run_end);
    CHECK_EQ_U64(test, run_end.result, WORK_RESULT_DONE);
    CHECK_EQ_U64(test, run_end.next_action, WORK_NEXT_NONE);
}

static void t_run_move_without_locate_emits_pinned_sequence(ctest_t *test) {
    static const uint16_t expected[10] = {
        WORK_RUN_STARTED, WORK_STEP_STARTED, RUN_BENCH_FOREIGN_MOVE, RUN_BENCH_FOREIGN_CLOCK_WAKE,
        WORK_STEP_STARTED, RUN_BENCH_FOREIGN_SCREEN_WANTED, WORK_STEP_STARTED, WORK_VERIFY_ASKED,
        WORK_STEP_ENDED, WORK_RUN_ENDED
    };
    static run_bench_trace trace;
    run_step step;
    run_bench_make_step(&step, WORK_STEP_MOVE, 0u, 10u);
    CHECK(test, run_bench_open());
    CHECK_EQ_I64(test, run_bench_load(&step, 1u, 0u, 100u), EVTEST_OK);
    memset(&trace, 0, sizeof trace);
    CHECK_EQ_I64(test, run_bench_want(0u, 17u), EVTEST_OK);
    run_bench_record_outputs(&trace);
    CHECK_EQ_I64(test, run_bench_input_done(1u), EVTEST_OK);
    run_bench_record_outputs(&trace);
    CHECK_EQ_I64(test, run_bench_frame(1u, 0u), EVTEST_OK);
    run_bench_record_outputs(&trace);
    CHECK_EQ_I64(test, run_bench_answer(WORK_VERIFY_YES, 1u, 0u), EVTEST_OK);
    run_bench_record_outputs(&trace);
    CHECK_EQ_U64(test, trace.count, 10u);
    for (uint32_t index = 0u; index < 10u; index++) {
        CHECK_EQ_U64(test, trace.items[index].kind, expected[index]);
    }
    run_locate_check_move_started(&trace, test);
}

static void run_locate_record(ctest_t *test, run_bench_trace *trace, evtest_rc result) {
    CHECK_EQ_I64(test, result, EVTEST_OK);
    run_bench_record_outputs(trace);
}

static void run_locate_play_script(ctest_t *test, run_bench_trace *trace) {
    run_step steps[2];
    run_bench_make_step(&steps[0], WORK_STEP_MOVE, WORK_STEP_FLAG_LOCATE, 10u);
    run_bench_make_step(&steps[1], WORK_STEP_WAIT, 0u, 10u);
    memset(trace, 0, sizeof *trace);
    CHECK(test, run_bench_open());
    CHECK_EQ_I64(test, run_bench_load(steps, 2u, 1u, 100u), EVTEST_OK);
    run_locate_record(test, trace, run_bench_want(0u, 17u));
    run_locate_record(test, trace, run_bench_frame(1u, 0u));
    run_locate_record(test, trace, run_locate_reply(WORK_VERIFY_POINT, 400u, 140u));
    run_locate_record(test, trace, run_bench_input_done(1u));
    run_locate_record(test, trace, run_bench_frame(2u, 0u));
    run_locate_record(test, trace, run_bench_answer(WORK_VERIFY_YES, 1u, 0u));
    run_locate_record(test, trace, run_bench_frame(3u, 1u));
    run_locate_record(test, trace, run_bench_answer(WORK_VERIFY_YES, 1u, 1u));
}

static void t_run_locate_replay_same_state_and_events(ctest_t *test) {
    static run_bench_trace first;
    static run_bench_trace second;
    static run_state saved;
    run_locate_play_script(test, &first);
    CHECK_EQ_U64(test, run_last_result(run_bench_state()), WORK_RESULT_DONE);
    memcpy(&saved, run_bench_state(), sizeof saved);
    CHECK_EQ_I64(test, evtest_kit_refold(run_bench_kit()), EVTEST_OK);
    CHECK_EQ_MEM(test, &saved, sizeof saved, run_bench_state(), sizeof saved);
    run_locate_play_script(test, &second);
    CHECK(test, first.count > 0u);
    CHECK_EQ_U64(test, first.count, second.count);
    CHECK_EQ_I64(test, memcmp(&first, &second, sizeof first), 0);
}

CTEST_SUITE("run_locate",
            {"run_locate_crop_point_moves_to_centre_and_step_goes_on",
             t_run_locate_crop_point_moves_to_centre_and_step_goes_on},
            {"run_locate_model_point_moves_there", t_run_locate_model_point_moves_there},
            {"run_locate_no_stops_control_missing", t_run_locate_no_stops_control_missing},
            {"run_locate_other_answers_stop_control_missing",
             t_run_locate_other_answers_stop_control_missing},
            {"run_locate_point_outside_frame_stops", t_run_locate_point_outside_frame_stops},
            {"run_locate_timeout_stops_control_missing", t_run_locate_timeout_stops_control_missing},
            {"run_locate_tick_cap_applies_to_locate_phase",
             t_run_locate_tick_cap_applies_to_locate_phase},
            {"run_locate_wait_budget_applies_to_locate_phase",
             t_run_locate_wait_budget_applies_to_locate_phase},
            {"run_move_without_locate_emits_pinned_sequence",
             t_run_move_without_locate_emits_pinned_sequence},
            {"run_locate_replay_same_state_and_events", t_run_locate_replay_same_state_and_events})
