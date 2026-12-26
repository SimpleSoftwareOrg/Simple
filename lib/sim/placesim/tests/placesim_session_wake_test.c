#include "ctest/ctest.h"
#include "lib/sim/placesim/tests/placesim_session_kit.h"

enum { LONG_RUN_MS = 14400000, WINDOW_MS = 5 * SESSION_KIT_HOUR_MS };

static const uint32_t NOBODY = UINT32_MAX;

static accountroom_window *begin_with_five_hours(uint32_t left_ppm, uint64_t hour_ppm) {
    accountroom_window *window;
    placesim_session_kit_begin(10000);
    window = placesim_session_kit_account(left_ppm, hour_ppm);
    window->reset_us *= 5;
    window->length_us *= 5;
    return window;
}

static void a_run_longer_than_a_window_starts_inside_it(ctest_t *test) {
    (void)begin_with_five_hours(ACCOUNTROOM_WHOLE_PPM, 300000);
    placesim_session_kit_session((session_kit_spec){0, 0, LONG_RUN_MS, 1000, 0});
    (void)placesim_session_kit_run(test);
    placesim_session_kit_ended(test, 0, 6000000 + LONG_RUN_MS);
    (void)begin_with_five_hours(ACCOUNTROOM_WHOLE_PPM, 300000);
    placesim_session_kit_session((session_kit_spec){0, 0, LONG_RUN_MS, 1000, 0});
    (void)placesim_session_kit_job((session_kit_spec){1, 0, 7200000, 1, NOBODY});
    (void)placesim_session_kit_run(test);
    placesim_session_kit_ended(test, 0, 6000000 + LONG_RUN_MS);
}

static void a_run_starts_when_the_part_before_the_reset_fits(ctest_t *test) {
    (void)begin_with_five_hours(700000, 240000);
    placesim_session_kit_session((session_kit_spec){0, 0, LONG_RUN_MS, 1000, 0});
    (void)placesim_session_kit_run(test);
    placesim_session_kit_ended(test, 0, 7500000 + LONG_RUN_MS);
    (void)begin_with_five_hours(700000, 240000);
    placesim_session_kit_session((session_kit_spec){0, 7500000, LONG_RUN_MS, 1000, 0});
    (void)placesim_session_kit_run(test);
    placesim_session_kit_ended(test, 0, 7500000 + LONG_RUN_MS);
}

static void a_run_asked_too_late_waits_for_the_next_window(ctest_t *test) {
    (void)begin_with_five_hours(ACCOUNTROOM_WHOLE_PPM, 300000);
    placesim_session_kit_session((session_kit_spec){0, 15600000, LONG_RUN_MS, 1000, 0});
    (void)placesim_session_kit_run(test);
    placesim_session_kit_ended(test, 0, 15600000 + LONG_RUN_MS);
    (void)begin_with_five_hours(ACCOUNTROOM_WHOLE_PPM, 300000);
    placesim_session_kit_session((session_kit_spec){0, 15600001, LONG_RUN_MS, 1000, 0});
    (void)placesim_session_kit_run(test);
    placesim_session_kit_ended(test, 0, WINDOW_MS + 6000000 + LONG_RUN_MS);
}

static void a_moment_must_suit_both_windows(ctest_t *test) {
    accountroom_window *longer;
    (void)begin_with_five_hours(ACCOUNTROOM_WHOLE_PPM, 300000);
    longer = placesim_session_kit_account(0, 1000);
    longer->reset_us = 34000000000;
    longer->length_us = 100000000000u;
    placesim_session_kit_session((session_kit_spec){0, 0, LONG_RUN_MS, 1000, 0});
    (void)placesim_session_kit_run(test);
    placesim_session_kit_ended(test, 0, 2 * WINDOW_MS + 6000000 + LONG_RUN_MS);
}

static void a_run_of_two_windows_is_the_longest(ctest_t *test) {
    const placesim *sim;
    placesim_session_kit_begin(10000);
    placesim_session_kit_account(0, 2u * ACCOUNTROOM_WHOLE_PPM);
    placesim_session_kit_session((session_kit_spec){0, 0, SESSION_KIT_HOUR_MS, 1000, 0});
    (void)placesim_session_kit_run(test);
    placesim_session_kit_ended(test, 0, 2 * SESSION_KIT_HOUR_MS + 1800000);
    placesim_session_kit_begin(10000);
    placesim_session_kit_account(0, 2u * ACCOUNTROOM_WHOLE_PPM + 1000u);
    placesim_session_kit_session((session_kit_spec){0, 0, SESSION_KIT_HOUR_MS, 1000, 0});
    sim = placesim_session_kit_run(test);
    CHECK_EQ_U64(test, sim->waiting_count, 1);
    CHECK_EQ_U64(test, sim->now_ms, 0);
}

static void a_job_without_a_machine_is_not_woken_for_its_account(ctest_t *test) {
    const placesim *sim;
    accountroom_window *window = begin_with_five_hours(ACCOUNTROOM_WHOLE_PPM, 300000);
    window->hour_ppm[1] = 240000;
    window->hour_known[1] = true;
    placesim_session_kit_session((session_kit_spec){0, 0, 1000, 6000, NOBODY});
    (void)placesim_session_kit_job((session_kit_spec){1, 0, LONG_RUN_MS, 5000, 0});
    placesim_session_kit_job((session_kit_spec){2, 0, 29000000, 5000, 0})->kind = 1;
    placesim_session_kit_build(0, (session_kit_spec){3, 100, 100, 5000, NOBODY});
    sim = placesim_session_kit_run(test);
    CHECK_EQ_U64(test, sim->waiting_count, 3);
    CHECK_EQ_U64(test, sim->now_ms, 100);
}

static void a_window_that_opens_later_wakes(ctest_t *test) {
    placesim_session_kit_begin(10000);
    placesim_session_kit_account(ACCOUNTROOM_WHOLE_PPM, 1000)->reset_us *= 2;
    placesim_session_kit_session((session_kit_spec){0, 0, 1000, 1000, 0});
    (void)placesim_session_kit_run(test);
    placesim_session_kit_ended(test, 0, SESSION_KIT_HOUR_MS + 1000);
    placesim_session_kit_begin(10000);
    placesim_session_kit_account(ACCOUNTROOM_WHOLE_PPM, 1000)->sampled_us = 500000000;
    placesim_session_kit_session((session_kit_spec){0, 0, 1000, 1000, 0});
    (void)placesim_session_kit_run(test);
    placesim_session_kit_ended(test, 0, 501000);
}

static void begin_with_a_stop_and_a_build(uint32_t build_ms) {
    placesim_session_job *meta;
    placesim_session_kit_begin(10000);
    placesim_session_kit_account(ACCOUNTROOM_WHOLE_PPM, 2u * ACCOUNTROOM_WHOLE_PPM);
    meta = placesim_session_kit_job((session_kit_spec){0, 0, 1000000, 1000, 0});
    meta->is_session = true;
    meta->safe_peak_kib = 1500;
    meta->peak_kib = 3000;
    meta->peak_count = 1;
    placesim_session_kit_build(0, (session_kit_spec){1, 500000, build_ms, 1000, NOBODY});
}

static void a_stopped_session_starts_again_while_its_build_runs(ctest_t *test) {
    const placesim *sim;
    begin_with_a_stop_and_a_build(1000000);
    sim = placesim_session_kit_run(test);
    CHECK_EQ_U64(test, sim->jobs[0].started_ms, 1200001);
    placesim_session_kit_ended(test, 1, 1500000);
    placesim_session_kit_ended(test, 0, 2500000);
}

static void a_build_of_many_windows_does_not_hide_the_first_moment(ctest_t *test) {
    const placesim *sim;
    begin_with_a_stop_and_a_build(40u * SESSION_KIT_HOUR_MS);
    sim = placesim_session_kit_run(test);
    CHECK_EQ_U64(test, sim->jobs[0].started_ms, 142200000);
    placesim_session_kit_ended(test, 0, 145500000);
    begin_with_a_stop_and_a_build(1000u * SESSION_KIT_HOUR_MS);
    sim = placesim_session_kit_run(test);
    CHECK_EQ_U64(test, sim->jobs[0].started_ms, 3598200000);
    placesim_session_kit_ended(test, 0, 3601500000);
}

static void a_build_still_to_come_does_not_wake_every_moment(ctest_t *test) {
    const placesim *sim;
    (void)begin_with_five_hours(ACCOUNTROOM_WHOLE_PPM - 1, 200000);
    placesim_session_kit_session((session_kit_spec){0, 0, 3 * SESSION_KIT_HOUR_MS, 1000, 0});
    placesim_session_kit_session((session_kit_spec){1, 0, 3 * SESSION_KIT_HOUR_MS, 1000, 0});
    placesim_session_kit_build(0, (session_kit_spec){2, 4 * SESSION_KIT_HOUR_MS, 1000, 1000, NOBODY});
    sim = placesim_session_kit_run(test);
    CHECK_EQ_U64(test, sim->session_loads.wait_counts[PLACESIM_DIM_ACCOUNT], 4);
    CHECK_EQ_U64(test, sim->jobs[1].started_ms, 14401026);
}

static void a_build_that_was_asked_for_counts_for_the_start(ctest_t *test) {
    placesim_session_kit_begin(10000);
    placesim_session_kit_account(500000, ACCOUNTROOM_WHOLE_PPM);
    placesim_session_kit_session((session_kit_spec){0, 0, 1000000, 1000, 0});
    placesim_session_kit_build(0, (session_kit_spec){1, 0, 2000000, 1000, NOBODY});
    (void)placesim_session_kit_run(test);
    placesim_session_kit_ended(test, 1, 3800000);
    placesim_session_kit_ended(test, 0, 4800000);
}

static void a_session_held_by_a_build_is_not_woken_for_its_account(ctest_t *test) {
    const placesim *sim;
    placesim_session_kit_begin(2500);
    placesim_session_kit_account(0, ACCOUNTROOM_WHOLE_PPM);
    placesim_session_kit_session((session_kit_spec){0, 0, 1000, 1000, 0});
    placesim_session_kit_session((session_kit_spec){1, 0, 1000, 1000, NOBODY});
    placesim_session_kit_build(1, (session_kit_spec){2, 0, 100, 2000, NOBODY});
    sim = placesim_session_kit_run(test);
    CHECK_EQ_U64(test, sim->session_loads.session_stuck, 1);
    CHECK_EQ_U64(test, sim->waiting_count, 2);
    CHECK_EQ_U64(test, sim->now_ms, 0);
}

CTEST_SUITE("placesim_session_wake",
            {"a_run_longer_than_a_window_starts_inside_it", a_run_longer_than_a_window_starts_inside_it},
            {"a_run_starts_when_the_part_before_the_reset_fits", a_run_starts_when_the_part_before_the_reset_fits},
            {"a_run_asked_too_late_waits_for_the_next_window", a_run_asked_too_late_waits_for_the_next_window},
            {"a_moment_must_suit_both_windows", a_moment_must_suit_both_windows},
            {"a_run_of_two_windows_is_the_longest", a_run_of_two_windows_is_the_longest},
            {"a_job_without_a_machine_is_not_woken_for_its_account", a_job_without_a_machine_is_not_woken_for_its_account},
            {"a_window_that_opens_later_wakes", a_window_that_opens_later_wakes},
            {"a_stopped_session_starts_again_while_its_build_runs", a_stopped_session_starts_again_while_its_build_runs},
            {"a_build_of_many_windows_does_not_hide_the_first_moment", a_build_of_many_windows_does_not_hide_the_first_moment},
            {"a_build_still_to_come_does_not_wake_every_moment", a_build_still_to_come_does_not_wake_every_moment},
            {"a_build_that_was_asked_for_counts_for_the_start", a_build_that_was_asked_for_counts_for_the_start},
            {"a_session_held_by_a_build_is_not_woken_for_its_account", a_session_held_by_a_build_is_not_woken_for_its_account})
