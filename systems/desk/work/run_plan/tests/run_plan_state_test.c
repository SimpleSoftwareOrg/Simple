#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/run_plan/run_plan.h"

static run_state run_plan_state_storage;

static run_state *run_plan_state_fixture(void) {
    run_state *state = &run_plan_state_storage;
    memset(state, 0, sizeof *state);
    state->step_count = 1;
    state->steps[0].kind = WORK_STEP_MOVE;
    return state;
}

static void run_plan_state_expect_stop(ctest_t *test, run_plan_stop actual, run_plan_stop expected) {
    CHECK_EQ_U64(test, actual.step_result, expected.step_result);
    CHECK_EQ_U64(test, actual.run_result, expected.run_result);
    CHECK_EQ_U64(test, actual.stop_reason, expected.stop_reason);
    CHECK_EQ_U64(test, actual.next_action, expected.next_action);
}

static void t_run_plan_wanted_problem_checks_state_and_values(ctest_t *test) {
    run_state *state = run_plan_state_fixture();
    work_run_wanted event = {0};
    state->has_playbook = 1;
    state->playbook_hash[0] = 3;
    event.playbook_hash[0] = 3;
    CHECK_EQ_U64(test, run_plan_wanted_problem(state, &event), 0);
    state->active = 1;
    CHECK_EQ_U64(test, run_plan_wanted_problem(state, &event), 1);
    state->active = 0;
    event.flags = 4;
    CHECK_EQ_U64(test, run_plan_wanted_problem(state, &event), 5);
    event.flags = 0;
    state->has_playbook = 0;
    CHECK_EQ_U64(test, run_plan_wanted_problem(state, &event), 2);
    state->has_playbook = 1;
    event.playbook_hash[0] = 4;
    CHECK_EQ_U64(test, run_plan_wanted_problem(state, &event), 3);
    event.playbook_hash[0] = 3;
    state->steps[0].kind = 0;
    CHECK_EQ_U64(test, run_plan_wanted_problem(state, &event), 4);
    CHECK_EQ_U64(test, run_plan_wanted_problem(NULL, &event), 4);
}

static void t_run_plan_build_started_assigns_run_id_and_copies(ctest_t *test) {
    run_state *state = run_plan_state_fixture();
    work_run_wanted event = {0};
    work_run_started started;
    state->run_id = 5;
    state->last_run_id = 7;
    state->step_count = 2;
    event.job_id[0] = 1;
    event.pub_id[0] = 2;
    event.playbook_hash[0] = 3;
    event.content_hash[0] = 4;
    event.site_id = 8;
    event.flags = 2;
    run_plan_build_started(state, &event, &started);
    CHECK_EQ_U64(test, started.run_id, 8);
    CHECK_EQ_U64(test, started.step_count, 2);
    CHECK_EQ_U64(test, started.site_id, 8);
    CHECK_EQ_U64(test, started.flags, 2);
    CHECK_EQ_U64(test, started.job_id[0], 1);
    CHECK_EQ_U64(test, started.pub_id[0], 2);
    CHECK_EQ_U64(test, started.playbook_hash[0], 3);
    CHECK_EQ_U64(test, started.content_hash[0], 4);
    state->run_id = UINT32_MAX;
    state->last_run_id = 0;
    run_plan_build_started(state, &event, &started);
    CHECK_EQ_U64(test, started.run_id, 1);
}

static void t_run_plan_wait_limits_use_bounds_and_defaults(ctest_t *test) {
    run_state *state = run_plan_state_fixture();
    CHECK_EQ_U64(test, run_plan_readback_wait_limit(state), 600);
    CHECK_EQ_U64(test, run_plan_verify_timeout_limit(state), 5);
    state->readback_wait_set = 1;
    state->readback_wait_ticks = 5;
    state->verify_timeout_set = 1;
    state->verify_timeout_ticks = 3;
    CHECK_EQ_U64(test, run_plan_readback_wait_limit(state), 5);
    CHECK_EQ_U64(test, run_plan_verify_timeout_limit(state), 3);
    state->readback_wait_ticks = 0;
    state->verify_timeout_ticks = 0;
    CHECK_EQ_U64(test, run_plan_readback_wait_limit(state), 600);
    CHECK_EQ_U64(test, run_plan_verify_timeout_limit(state), 5);
    state->readback_wait_ticks = 86401;
    state->verify_timeout_ticks = 61;
    CHECK_EQ_U64(test, run_plan_readback_wait_limit(state), 600);
    CHECK_EQ_U64(test, run_plan_verify_timeout_limit(state), 5);
    state->readback_wait_ticks = 1;
    state->verify_timeout_ticks = 60;
    CHECK_EQ_U64(test, run_plan_readback_wait_limit(state), 1);
    CHECK_EQ_U64(test, run_plan_verify_timeout_limit(state), 60);
    state->readback_wait_ticks = 86400;
    state->verify_timeout_ticks = 1;
    CHECK_EQ_U64(test, run_plan_readback_wait_limit(state), 86400);
    CHECK_EQ_U64(test, run_plan_verify_timeout_limit(state), 1);
    CHECK_EQ_U64(test, run_plan_readback_wait_limit(NULL), 600);
    CHECK_EQ_U64(test, run_plan_verify_timeout_limit(NULL), 5);
}

static void t_run_plan_work_tick_action_covers_caps_and_verify(ctest_t *test) {
    run_state *state = run_plan_state_fixture();
    run_plan_stop stop = {0};
    state->steps[0].cap_ticks = 3;
    state->wait_budget_ticks = 100;
    CHECK_EQ_U64(test, run_plan_work_tick_action(state, 2, &stop), 0);
    CHECK_EQ_U64(test, run_plan_work_tick_action(state, 3, &stop), 2);
    run_plan_state_expect_stop(test, stop, (run_plan_stop){2, 2, 4, 2});
    state->steps[0].cap_ticks = 10;
    state->verify_asked_pending = 1;
    state->verify_wait_ticks = 2;
    state->verify_timeout_set = 1;
    state->verify_timeout_ticks = 5;
    CHECK_EQ_U64(test, run_plan_work_tick_action(state, 2, &stop), 0);
    CHECK_EQ_U64(test, run_plan_work_tick_action(state, 3, &stop), 2);
    run_plan_state_expect_stop(test, stop, (run_plan_stop){2, 2, 6, 2});
    state->verify_asked_pending = 0;
    state->step_index = 64;
    CHECK_EQ_U64(test, run_plan_work_tick_action(state, 1, &stop), 1);
    CHECK_EQ_U64(test, run_plan_work_tick_action(NULL, 1, &stop), 1);
    CHECK_EQ_U64(test, run_plan_work_tick_action(state, 1, NULL), 1);
}

static void t_run_plan_work_tick_locate_timeout_stops_control_missing(ctest_t *test) {
    run_state *state = run_plan_state_fixture();
    run_plan_stop stop = {0};
    state->step_phase = WORK_PHASE_LOCATE;
    state->steps[0].cap_ticks = 10;
    state->wait_budget_ticks = 100;
    state->verify_asked_pending = 1;
    state->verify_wait_ticks = 2;
    state->verify_timeout_set = 1;
    state->verify_timeout_ticks = 5;
    CHECK_EQ_U64(test, run_plan_work_tick_action(state, 2, &stop), 0);
    CHECK_EQ_U64(test, run_plan_work_tick_action(state, 3, &stop), 2);
    run_plan_state_expect_stop(test, stop, (run_plan_stop){2, 2, 11, 2});
}

static void t_run_plan_work_tick_action_covers_readback(ctest_t *test) {
    run_state *state = run_plan_state_fixture();
    run_plan_stop stop = {0};
    state->waiting_readback = 1;
    state->readback_wait_set = 1;
    state->readback_wait_ticks = 5;
    state->step_wait_ticks = 0;
    CHECK_EQ_U64(test, run_plan_work_tick_action(state, 4, &stop), 1);
    CHECK_EQ_U64(test, run_plan_work_tick_action(state, 5, &stop), 2);
    run_plan_state_expect_stop(test, stop, (run_plan_stop){4, 3, 4, 2});
}

static void t_run_plan_clock_tick_action_uses_separate_deltas(ctest_t *test) {
    run_state *state = run_plan_state_fixture();
    run_plan_stop stop = {0};
    state->steps[0].cap_ticks = 10;
    state->wait_budget_ticks = 100;
    state->verify_asked_pending = 1;
    state->verify_wait_ticks = 2;
    state->verify_timeout_set = 1;
    state->verify_timeout_ticks = 5;
    CHECK_EQ_U64(test, run_plan_clock_tick_action(state, 3, 2, &stop), 0);
    CHECK_EQ_U64(test, run_plan_clock_tick_action(state, 3, 3, &stop), 2);
    run_plan_state_expect_stop(test, stop, (run_plan_stop){2, 2, 6, 2});
    state->verify_asked_pending = 0;
    state->steps[0].cap_ticks = 3;
    CHECK_EQ_U64(test, run_plan_clock_tick_action(state, 3, 0, &stop), 2);
    run_plan_state_expect_stop(test, stop, (run_plan_stop){2, 2, 4, 2});
    state->waiting_readback = 1;
    state->readback_wait_set = 1;
    state->readback_wait_ticks = 5;
    state->step_wait_ticks = 0;
    CHECK_EQ_U64(test, run_plan_clock_tick_action(state, 5, 0, &stop), 2);
    run_plan_state_expect_stop(test, stop, (run_plan_stop){4, 3, 4, 2});
    state->waiting_readback = 0;
    state->step_index = 64;
    CHECK_EQ_U64(test, run_plan_clock_tick_action(state, 1, 1, &stop), 1);
    CHECK_EQ_U64(test, run_plan_clock_tick_action(NULL, 1, 1, &stop), 1);
    CHECK_EQ_U64(test, run_plan_clock_tick_action(state, 1, 1, NULL), 1);
}

static void t_run_plan_stop_gate_selects_prepare_dry_and_closed(ctest_t *test) {
    run_plan_state_expect_stop(test, run_plan_stop_gate(0), (run_plan_stop){2, 2, 7, 2});
    run_plan_state_expect_stop(test, run_plan_stop_gate(2), (run_plan_stop){3, 4, 0, 2});
    run_plan_state_expect_stop(test, run_plan_stop_gate(1), (run_plan_stop){3, 1, 0, 0});
    run_plan_state_expect_stop(test, run_plan_stop_gate(3), (run_plan_stop){3, 4, 0, 2});
}

static void t_run_plan_stop_refusal_checks_submit_step(ctest_t *test) {
    run_state *state = run_plan_state_fixture();
    state->step_phase = WORK_PHASE_ACT;
    state->steps[0].flags = WORK_STEP_FLAG_SUBMIT;
    run_plan_state_expect_stop(test, run_plan_stop_refusal(state), (run_plan_stop){4, 3, 10, 2});
    state->steps[0].flags = 0;
    run_plan_state_expect_stop(test, run_plan_stop_refusal(state), (run_plan_stop){2, 2, 10, 2});
    state->waiting_readback = 1;
    state->step_phase = WORK_PHASE_NONE;
    run_plan_state_expect_stop(test, run_plan_stop_refusal(state), (run_plan_stop){4, 3, 10, 2});
    run_plan_state_expect_stop(test, run_plan_stop_refusal(NULL), (run_plan_stop){2, 2, 10, 2});
}

static void t_run_plan_preview_stop_fills_detail_and_reason(ctest_t *test) {
    run_state *state = run_plan_state_fixture();
    work_preview_ended event = {0};
    work_run_stop_detail detail = {0};
    run_plan_stop stop = {0};
    state->run_id = 9;
    state->step_index = 3;
    event.fields_checked = 4;
    run_plan_preview_stop(state, &event, &detail, &stop);
    run_plan_state_expect_stop(test, stop, (run_plan_stop){2, 2, 3, 2});
    CHECK_EQ_U64(test, detail.run_id, 9);
    CHECK_EQ_U64(test, detail.step_index, 3);
    CHECK_EQ_U64(test, detail.detail, 3);
    CHECK_EQ_U64(test, detail.stop_reason, 3);
    event.stop_reason = 2;
    event.fields_checked = 0;
    run_plan_preview_stop(state, &event, &detail, &stop);
    run_plan_state_expect_stop(test, stop, (run_plan_stop){2, 2, 2, 2});
    CHECK_EQ_U64(test, detail.detail, 0);
    CHECK_EQ_U64(test, detail.stop_reason, 2);
    state->step_index = 200;
    event.stop_reason = 0;
    run_plan_preview_stop(state, &event, &detail, &stop);
    CHECK_EQ_U64(test, detail.step_index, 0);
}

static void t_run_plan_reject_event_fills_zeroed_payload(ctest_t *test) {
    work_rejected event;
    work_rejected expected = {0};
    memset(&event, 0xAA, sizeof event);
    expected.run_id = 9;
    expected.reason = 4;
    expected.detail = 12;
    run_plan_reject_event(9, 4, 12, &event);
    CHECK_EQ_MEM(test, &event, sizeof event, &expected, sizeof expected);
}

CTEST_SUITE("run_plan_state",
            {"wanted_problem_checks_state_and_values", t_run_plan_wanted_problem_checks_state_and_values},
            {"build_started_assigns_run_id_and_copies", t_run_plan_build_started_assigns_run_id_and_copies},
            {"wait_limits_use_bounds_and_defaults", t_run_plan_wait_limits_use_bounds_and_defaults},
            {"work_tick_action_covers_caps_and_verify", t_run_plan_work_tick_action_covers_caps_and_verify},
            {"work_tick_locate_timeout_stops_control_missing",
             t_run_plan_work_tick_locate_timeout_stops_control_missing},
            {"work_tick_action_covers_readback", t_run_plan_work_tick_action_covers_readback},
            {"clock_tick_action_uses_separate_deltas", t_run_plan_clock_tick_action_uses_separate_deltas},
            {"stop_gate_selects_prepare_dry_and_closed", t_run_plan_stop_gate_selects_prepare_dry_and_closed},
            {"stop_refusal_checks_submit_step", t_run_plan_stop_refusal_checks_submit_step},
            {"preview_stop_fills_detail_and_reason", t_run_plan_preview_stop_fills_detail_and_reason},
            {"reject_event_fills_zeroed_payload", t_run_plan_reject_event_fills_zeroed_payload})
