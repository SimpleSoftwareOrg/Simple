#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/run_plan/run_plan.h"

static run_state run_plan_events_storage;

static void run_plan_events_fixture(run_state *state, run_plan_stop_ctx *ctx) {
    memset(state, 0, sizeof *state);
    memset(ctx, 0, sizeof *ctx);
    state->run_id = 9;
    state->step_index = 4;
    state->active_job_id[0] = 1;
    state->active_pub_id[0] = 2;
    ctx->run_id = 9;
    ctx->site_id = 7;
    ctx->job_id[0] = 1;
    ctx->pub_id[0] = 2;
}

static void t_run_plan_step_ended_for_stop_clamps_step(ctest_t *test) {
    run_plan_stop_ctx ctx;
    run_state *state = &run_plan_events_storage;
    work_step_ended event;
    work_step_ended expected = {0};
    run_plan_events_fixture(state, &ctx);
    expected.run_id = 9;
    expected.step_index = 5;
    expected.result = 2;
    expected.stop_reason = 4;
    run_plan_step_ended_for_stop(&ctx, 5, (run_plan_stop){2, 2, 4, 2}, &event);
    CHECK_EQ_MEM(test, &event, sizeof event, &expected, sizeof expected);
    expected.step_index = 63;
    run_plan_step_ended_for_stop(&ctx, 200, (run_plan_stop){2, 2, 4, 2}, &event);
    CHECK_EQ_MEM(test, &event, sizeof event, &expected, sizeof expected);
    CHECK_EQ_U64(test, event.reserved[0], 0);
}

static void t_run_plan_run_ended_for_stop_copies_context(ctest_t *test) {
    run_plan_stop_ctx ctx;
    run_state *state = &run_plan_events_storage;
    work_run_ended event;
    work_run_ended expected = {0};
    run_plan_events_fixture(state, &ctx);
    expected.job_id[0] = 1;
    expected.pub_id[0] = 2;
    expected.run_id = 9;
    expected.last_step = 5;
    expected.result = 3;
    expected.stop_reason = 5;
    expected.next_action = 2;
    run_plan_run_ended_for_stop(&ctx, 5, (run_plan_stop){2, 3, 5, 2}, &event);
    CHECK_EQ_MEM(test, &event, sizeof event, &expected, sizeof expected);
    expected.last_step = 63;
    run_plan_run_ended_for_stop(&ctx, 100, (run_plan_stop){2, 3, 5, 2}, &event);
    CHECK_EQ_MEM(test, &event, sizeof event, &expected, sizeof expected);
}

static void t_run_plan_readback_ended_fills_live_result(ctest_t *test) {
    run_plan_stop_ctx ctx;
    run_state *state = &run_plan_events_storage;
    work_readback_ended input = {0};
    work_run_ended event;
    work_run_ended expected = {0};
    run_plan_events_fixture(state, &ctx);
    input.result = WORK_RB_RES_LIVE;
    expected.job_id[0] = 1;
    expected.pub_id[0] = 2;
    expected.run_id = 9;
    expected.last_step = 4;
    expected.result = 1;
    run_plan_readback_ended(state, &input, &event);
    CHECK_EQ_MEM(test, &event, sizeof event, &expected, sizeof expected);
    state->step_index = 200;
    expected.last_step = 0;
    run_plan_readback_ended(state, &input, &event);
    CHECK_EQ_MEM(test, &event, sizeof event, &expected, sizeof expected);
}

static void t_run_plan_readback_ended_fills_unknown_and_clamps(ctest_t *test) {
    run_plan_stop_ctx ctx;
    run_state *state = &run_plan_events_storage;
    work_readback_ended input = {0};
    work_run_ended event;
    work_run_ended expected = {0};
    run_plan_events_fixture(state, &ctx);
    input.result = WORK_RB_RES_UNKNOWN;
    input.stop_reason = 9;
    input.next_action = 2;
    expected.job_id[0] = 1;
    expected.pub_id[0] = 2;
    expected.run_id = 9;
    expected.last_step = 4;
    expected.result = 3;
    expected.stop_reason = 9;
    expected.next_action = 2;
    run_plan_readback_ended(state, &input, &event);
    CHECK_EQ_MEM(test, &event, sizeof event, &expected, sizeof expected);
    input.stop_reason = 99;
    input.next_action = 99;
    expected.stop_reason = 0;
    expected.next_action = 2;
    run_plan_readback_ended(state, &input, &event);
    CHECK_EQ_MEM(test, &event, sizeof event, &expected, sizeof expected);
}

CTEST_SUITE("run_plan_events",
            {"step_ended_for_stop_clamps_step", t_run_plan_step_ended_for_stop_clamps_step},
            {"run_ended_for_stop_copies_context", t_run_plan_run_ended_for_stop_copies_context},
            {"readback_ended_fills_live_result", t_run_plan_readback_ended_fills_live_result},
            {"readback_ended_fills_unknown_and_clamps",
             t_run_plan_readback_ended_fills_unknown_and_clamps})
