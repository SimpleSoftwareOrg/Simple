#include "ctest/ctest.h"
#include "lib/sim/placesim/tests/placesim_session_kit.h"

static const uint32_t NOBODY = UINT32_MAX;

static void a_session_that_can_never_go_on_ends_the_run(ctest_t *test) {
    const placesim *sim;
    placesim_session_kit_begin(2500);
    placesim_session_kit_account(ACCOUNTROOM_WHOLE_PPM, 1000);
    placesim_session_kit_session((session_kit_spec){0, 0, 1000, 1000, 0});
    placesim_session_kit_session((session_kit_spec){1, 0, 1000, 2000, 0});
    placesim_session_kit_build(0, (session_kit_spec){2, 100, 100, 2000, NOBODY});
    sim = placesim_session_kit_run(test);
    CHECK_EQ_U64(test, sim->session_loads.session_stuck, 1);
    CHECK_EQ_U64(test, sim->waiting_count, 2);
    CHECK_EQ_U64(test, sim->now_ms, 100);
    CHECK_EQ_U64(test, sim->session_loads.wait_counts[PLACESIM_DIM_MEMORY], 3);
}

static void a_stuck_session_that_holds_the_account_ends_the_run(ctest_t *test) {
    const placesim *sim;
    placesim_session_kit_begin(2500);
    placesim_session_kit_account(ACCOUNTROOM_WHOLE_PPM, ACCOUNTROOM_WHOLE_PPM);
    placesim_session_kit_session((session_kit_spec){0, 0, SESSION_KIT_HOUR_MS, 1000, 0});
    placesim_session_kit_build(0, (session_kit_spec){1, 100, 100, 2000, NOBODY});
    (void)placesim_session_kit_job((session_kit_spec){2, 200, SESSION_KIT_HOUR_MS, 100, 0});
    sim = placesim_session_kit_run(test);
    CHECK_EQ_U64(test, sim->session_loads.session_stuck, 1);
    CHECK_EQ_U64(test, sim->waiting_count, 2);
    CHECK_EQ_U64(test, sim->now_ms, 200);
}

static void sessions_that_hold_the_room_of_their_builds_are_counted(ctest_t *test) {
    const placesim *sim;
    placesim_session_kit_begin(6000);
    for (uint32_t index = 0; index < 5; index++) placesim_session_kit_session((session_kit_spec){index, 0, 1000, 1000, NOBODY});
    for (uint32_t index = 0; index < 5; index++) {
        placesim_session_kit_build(index, (session_kit_spec){5u + index, 100, 100, 2000, NOBODY});
    }
    sim = placesim_session_kit_run(test);
    CHECK_EQ_U64(test, sim->session_loads.session_stuck, 5);
    CHECK_EQ_U64(test, sim->waiting_count, 5);
    CHECK_EQ_U64(test, sim->session_loads.session_ended, 0);
}

static void a_waiting_build_holds_new_sessions_back(ctest_t *test) {
    placesim_session_kit_begin(4000);
    placesim_session_kit_session((session_kit_spec){0, 0, 1000, 1000, NOBODY});
    (void)placesim_session_kit_job((session_kit_spec){1, 0, 500, 1500, NOBODY});
    placesim_session_kit_build(0, (session_kit_spec){2, 100, 100, 2500, NOBODY});
    placesim_session_kit_session((session_kit_spec){3, 300, 100000, 1000, NOBODY});
    (void)placesim_session_kit_run(test);
    placesim_session_kit_ended(test, 2, 600);
    placesim_session_kit_ended(test, 0, 1500);
    placesim_session_kit_ended(test, 3, 100600);
}

static void a_started_session_gets_its_builds_before_the_next_session(ctest_t *test) {
    placesim_session_kit_begin(4000);
    for (uint32_t index = 0; index < 3; index++) placesim_session_kit_session((session_kit_spec){index, 0, 1000, 1000, NOBODY});
    placesim_session_kit_build(0, (session_kit_spec){3, 0, 100, 2500, NOBODY});
    (void)placesim_session_kit_run(test);
    placesim_session_kit_ended(test, 3, 100);
    placesim_session_kit_ended(test, 0, 1100);
    placesim_session_kit_ended(test, 1, 1100);
    placesim_session_kit_ended(test, 2, 1100);
}

static void a_build_waits_until_its_session_has_started(ctest_t *test) {
    placesim_session_kit_begin(2000);
    (void)placesim_session_kit_job((session_kit_spec){0, 0, 500, 1900, NOBODY});
    placesim_session_kit_session((session_kit_spec){1, 0, 1000, 1000, NOBODY});
    placesim_session_kit_build(1, (session_kit_spec){2, 10, 100, 100, NOBODY});
    (void)placesim_session_kit_run(test);
    placesim_session_kit_ended(test, 2, 600);
    placesim_session_kit_ended(test, 1, 1600);
}

static void a_build_that_never_fits_does_not_end_the_pause_for_another(ctest_t *test) {
    const placesim *sim;
    placesim_session_kit_begin(10000);
    placesim_session_kit_session((session_kit_spec){0, 0, 1000, 1000, NOBODY});
    placesim_session_kit_build(0, (session_kit_spec){1, 200, 600, 1000, NOBODY});
    placesim_session_kit_build(0, (session_kit_spec){2, 300, 500, 50000, NOBODY});
    sim = placesim_session_kit_run(test);
    CHECK_EQ_U64(test, sim->result.never_fits, 1);
    placesim_session_kit_ended(test, 1, 800);
    placesim_session_kit_ended(test, 0, 1600);
}

static void a_stop_for_a_peak_leaves_the_rest_memory(ctest_t *test) {
    const placesim *sim;
    placesim_session_kit_begin(20000);
    for (uint32_t index = 0; index < 10; index++) {
        placesim_session_job *meta = placesim_session_kit_job((session_kit_spec){index, 0, 1000, 1000, NOBODY});
        meta->is_session = true;
        meta->safe_peak_kib = 2000;
        meta->peak_kib = 3000;
        meta->peak_count = 1;
    }
    sim = placesim_session_kit_run(test);
    CHECK_EQ_U64(test, sim->result.stopped, 10);
    CHECK_EQ_U64(test, sim->jobs[0].claim.memory_kib, 1000);
    CHECK_EQ_U64(test, sim->jobs[0].burst_kib, 3000);
    for (uint32_t index = 0; index < 10; index++) placesim_session_kit_ended(test, index, 1500);
}

static demand expect_little(void *context, const placesim_question *question) {
    demand expected = placesim_kit_plan()->jobs[question->job].truth;
    (void)context;
    expected.safe_memory_kib = 1000;
    expected.safe_space_kib = 0;
    return expected;
}

static void a_rest_larger_than_every_machine_never_fits(ctest_t *test) {
    placesim_plan *plan = placesim_session_kit_begin(10000);
    placesim_session_job *meta = placesim_session_kit_job((session_kit_spec){0, 0, 1000, 50000, NOBODY});
    const placesim *sim;
    plan->prognosis.expect = expect_little;
    meta->is_session = true;
    meta->safe_peak_kib = 2000;
    meta->peak_kib = 3000;
    meta->peak_count = 1;
    sim = placesim_session_kit_run(test);
    CHECK_EQ_U64(test, sim->result.never_fits, 1);
    CHECK_EQ_U64(test, sim->result.stopped, 5);
}

static void peaks_that_only_touch_do_not_overlap(ctest_t *test) {
    const placesim *sim;
    placesim_session_kit_begin(10000);
    for (uint32_t index = 0; index < 3; index++) {
        placesim_session_job *meta = placesim_session_kit_job((session_kit_spec){index, 0, 1000, 1000, NOBODY});
        meta->is_session = true;
        meta->safe_peak_kib = 4000;
        meta->peak_kib = 4000;
        meta->peak_count = 1;
        meta->peak_start_ms = index < 2 ? 100 : 200;
        meta->peak_duration_ms = 100;
    }
    sim = placesim_session_kit_run(test);
    CHECK_EQ_U64(test, sim->session_loads.peaks_fired, 3);
    CHECK_EQ_U64(test, sim->session_loads.peak_above_size, 0);
}

static void a_resumed_session_brings_the_files_of_a_paused_one(ctest_t *test) {
    static const placesim_pace pace = {.link_kib_per_s = 100, .keep_s = 60};
    static const placesim_input inputs[4] = {{.set = 1}, {.set = 0}, {.set = 1}, {.set = 0}};
    static const uint32_t set_kib[1] = {100};
    static const placesim_moving moving = {.paces = &pace, .inputs = inputs, .set_kib = set_kib, .set_count = 1};
    placesim_session_kit_begin(100000)->moving = &moving;
    placesim_session_kit_session((session_kit_spec){0, 0, 100, 1000, NOBODY});
    placesim_session_kit_build(0, (session_kit_spec){1, 200, 100, 1000, NOBODY});
    placesim_session_kit_session((session_kit_spec){2, 210, 100, 1000, NOBODY});
    placesim_session_kit_build(2, (session_kit_spec){3, 250, 500, 1000, NOBODY});
    (void)placesim_session_kit_run(test);
    placesim_session_kit_ended(test, 0, 1160);
    placesim_session_kit_ended(test, 2, 1160);
}

CTEST_SUITE("placesim_session_full",
            {"a_session_that_can_never_go_on_ends_the_run", a_session_that_can_never_go_on_ends_the_run},
            {"a_stuck_session_that_holds_the_account_ends_the_run", a_stuck_session_that_holds_the_account_ends_the_run},
            {"sessions_that_hold_the_room_of_their_builds_are_counted", sessions_that_hold_the_room_of_their_builds_are_counted},
            {"a_waiting_build_holds_new_sessions_back", a_waiting_build_holds_new_sessions_back},
            {"a_started_session_gets_its_builds_before_the_next_session", a_started_session_gets_its_builds_before_the_next_session},
            {"a_build_waits_until_its_session_has_started", a_build_waits_until_its_session_has_started},
            {"a_build_that_never_fits_does_not_end_the_pause_for_another", a_build_that_never_fits_does_not_end_the_pause_for_another},
            {"a_stop_for_a_peak_leaves_the_rest_memory", a_stop_for_a_peak_leaves_the_rest_memory},
            {"a_rest_larger_than_every_machine_never_fits", a_rest_larger_than_every_machine_never_fits},
            {"peaks_that_only_touch_do_not_overlap", peaks_that_only_touch_do_not_overlap},
            {"a_resumed_session_brings_the_files_of_a_paused_one", a_resumed_session_brings_the_files_of_a_paused_one})
