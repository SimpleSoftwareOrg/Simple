#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/run_plan/run_plan.h"

static run_state run_plan_request_storage;

static run_state *run_plan_request_fixture(void) {
    run_state *state = &run_plan_request_storage;
    memset(state, 0, sizeof *state);
    state->step_count = 1;
    state->steps[0].kind = WORK_STEP_MOVE;
    return state;
}

static void t_run_plan_bound_ready_accepts_unbound_and_bound_steps(ctest_t *test) {
    run_state *state = run_plan_request_fixture();
    uint8_t job_id[WORK_JOB_ID_BYTES] = {0};
    CHECK(test, run_plan_bound_ready(state, job_id, 0));
    state->bound_valid = 1;
    state->bound_job_id[0] = 7;
    state->active_job_id[0] = 7;
    state->steps[0].kind = WORK_STEP_TYPE;
    memcpy(state->steps[0].text_ref, "title", 5);
    state->bound_has_text_blob = 1;
    state->bound_field_count = 1;
    state->bound_fields[0].field_code = WORK_FIELD_TITLE;
    state->bound_fields[0].key_events = 2;
    state->bound_fields[0].length = 5;
    CHECK(test, run_plan_bound_ready(state, state->active_job_id, 0));
    state->bound_fields[0].key_events = 1;
    CHECK(test, !run_plan_bound_ready(state, state->active_job_id, 0));
    state->steps[0].kind = WORK_STEP_UPLOAD;
    memcpy(state->steps[0].text_ref, "image_2", 7);
    state->bound_image_count = 2;
    CHECK(test, run_plan_bound_ready(state, state->active_job_id, 0));
    state->bound_image_count = 1;
    CHECK(test, !run_plan_bound_ready(state, state->active_job_id, 0));
    CHECK(test, !run_plan_bound_ready(state, state->active_job_id, 1));
    CHECK(test, !run_plan_bound_ready(NULL, state->active_job_id, 0));
}

static void t_run_plan_step_runnable_checks_kind_and_bounds(ctest_t *test) {
    run_state *state = run_plan_request_fixture();
    CHECK(test, run_plan_step_runnable(state, 0));
    state->steps[0].kind = 0;
    CHECK(test, !run_plan_step_runnable(state, 0));
    state->steps[0].kind = WORK_STEP_MOVE;
    CHECK(test, !run_plan_step_runnable(state, 1));
    CHECK(test, !run_plan_step_runnable(NULL, 0));
}

static void t_run_plan_frame_ready_requires_capture_step(ctest_t *test) {
    run_state *state = run_plan_request_fixture();
    state->active = 1;
    state->step_phase = WORK_PHASE_CAPTURE;
    CHECK(test, run_plan_frame_ready(state));
    state->active = 0;
    CHECK(test, !run_plan_frame_ready(state));
    state->active = 1;
    state->step_phase = WORK_PHASE_ACT;
    CHECK(test, !run_plan_frame_ready(state));
    state->step_phase = WORK_PHASE_CAPTURE;
    state->step_index = 1;
    CHECK(test, !run_plan_frame_ready(state));
    state->step_index = 0;
    state->steps[0].kind = 0;
    CHECK(test, !run_plan_frame_ready(state));
    CHECK(test, !run_plan_frame_ready(NULL));
}

static void t_run_plan_locate_step_checks_flag_kind_and_bounds(ctest_t *test) {
    run_state *state = run_plan_request_fixture();
    state->active = 1;
    state->step_phase = WORK_PHASE_LOCATE;
    CHECK(test, !run_plan_locate_step(state));
    state->steps[0].flags = WORK_STEP_FLAG_LOCATE;
    state->steps[0].kind = WORK_STEP_CLICK;
    CHECK(test, !run_plan_locate_step(state));
    state->steps[0].kind = WORK_STEP_MOVE;
    CHECK(test, run_plan_locate_step(state));
    state->step_index = 1;
    CHECK(test, !run_plan_locate_step(state));
    CHECK(test, !run_plan_locate_step(NULL));
}

static void t_run_plan_locate_frame_ready_checks_phase_and_active(ctest_t *test) {
    run_state *state = run_plan_request_fixture();
    state->active = 1;
    state->step_phase = WORK_PHASE_LOCATE;
    CHECK(test, !run_plan_locate_frame_ready(state));
    state->steps[0].flags = WORK_STEP_FLAG_LOCATE;
    CHECK(test, run_plan_locate_frame_ready(state));
    state->step_phase = WORK_PHASE_ACT;
    CHECK(test, !run_plan_locate_frame_ready(state));
    state->step_phase = WORK_PHASE_LOCATE;
    state->active = 0;
    CHECK(test, !run_plan_locate_frame_ready(state));
    CHECK(test, !run_plan_locate_frame_ready(NULL));
}

static void t_run_plan_locate_point_ok_checks_frame_bounds(ctest_t *test) {
    CHECK(test, run_plan_locate_point_ok(0u, 0u));
    CHECK(test, run_plan_locate_point_ok(1279u, 799u));
    CHECK(test, !run_plan_locate_point_ok(1280u, 0u));
    CHECK(test, !run_plan_locate_point_ok(0u, 800u));
    CHECK(test, !run_plan_locate_point_ok(65535u, 65535u));
}

static void t_run_plan_submit_step_covers_readback_and_flag(ctest_t *test) {
    run_state *state = run_plan_request_fixture();
    state->step_phase = WORK_PHASE_ACT;
    CHECK(test, !run_plan_submit_step(state));
    state->steps[0].flags = WORK_STEP_FLAG_SUBMIT;
    CHECK(test, run_plan_submit_step(state));
    state->waiting_readback = 1;
    state->step_phase = WORK_PHASE_NONE;
    CHECK(test, run_plan_submit_step(state));
    CHECK(test, !run_plan_submit_step(NULL));
}

static void t_run_plan_stop_matches_zero_or_active_ids(ctest_t *test) {
    run_state *state = run_plan_request_fixture();
    work_run_stop_wanted event = {0};
    state->run_id = 9;
    state->active_job_id[0] = 4;
    CHECK(test, run_plan_stop_matches(state, &event));
    event.run_id = 9;
    memcpy(event.job_id, state->active_job_id, WORK_JOB_ID_BYTES);
    CHECK(test, run_plan_stop_matches(state, &event));
    event.run_id = 8;
    CHECK(test, !run_plan_stop_matches(state, &event));
    event.run_id = 0;
    event.job_id[0] = 5;
    CHECK(test, !run_plan_stop_matches(state, &event));
    CHECK(test, !run_plan_stop_matches(NULL, &event));
}

static void t_run_plan_bound_type_fills_request_and_refuses_short_fields(ctest_t *test) {
    run_state *state = run_plan_request_fixture();
    work_guest_blob_type_wanted event = {0};
    state->steps[0].kind = WORK_STEP_TYPE;
    memcpy(state->steps[0].text_ref, "title", 5);
    state->bound_has_text_blob = 1;
    state->bound_field_count = 1;
    state->bound_fields[0].field_code = WORK_FIELD_TITLE;
    state->bound_fields[0].key_events = 3;
    state->bound_fields[0].length = 9;
    state->bound_fields[0].offset = 4;
    state->bound_text_blob_hash[0] = 6;
    CHECK(test, run_plan_bound_type(state, 7, 0, &event));
    CHECK_EQ_U64(test, event.site_id, 7);
    CHECK_EQ_U64(test, event.field_code, WORK_FIELD_TITLE);
    CHECK_EQ_U64(test, event.offset, 4);
    CHECK_EQ_U64(test, event.length, 9);
    CHECK_EQ_U64(test, event.key_events, 3);
    CHECK_EQ_U64(test, event.blob_hash[0], 6);
    CHECK_EQ_U64(test, event.reserved, 0);
    state->bound_fields[0].length = 1;
    CHECK(test, !run_plan_bound_type(state, 7, 0, &event));
    state->bound_fields[0].length = 9;
    memcpy(state->steps[0].text_ref, "bogus", 6);
    CHECK(test, !run_plan_bound_type(state, 7, 0, &event));
    CHECK(test, !run_plan_bound_type(state, 7, 1, &event));
    CHECK(test, !run_plan_bound_type(state, 7, 0, NULL));
    CHECK(test, !run_plan_bound_type(NULL, 7, 0, &event));
}

CTEST_SUITE("run_plan_request",
            {"bound_ready_accepts_unbound_and_bound_steps",
             t_run_plan_bound_ready_accepts_unbound_and_bound_steps},
            {"step_runnable_checks_kind_and_bounds", t_run_plan_step_runnable_checks_kind_and_bounds},
            {"frame_ready_requires_capture_step", t_run_plan_frame_ready_requires_capture_step},
            {"locate_step_checks_flag_kind_and_bounds",
             t_run_plan_locate_step_checks_flag_kind_and_bounds},
            {"locate_frame_ready_checks_phase_and_active",
             t_run_plan_locate_frame_ready_checks_phase_and_active},
            {"locate_point_ok_checks_frame_bounds", t_run_plan_locate_point_ok_checks_frame_bounds},
            {"submit_step_covers_readback_and_flag", t_run_plan_submit_step_covers_readback_and_flag},
            {"stop_matches_zero_or_active_ids", t_run_plan_stop_matches_zero_or_active_ids},
            {"bound_type_fills_request_and_refuses_short_fields",
             t_run_plan_bound_type_fills_request_and_refuses_short_fields})
