#include "ctest/ctest.h"
#include "lib/sim/placesim/tests/placesim_session_kit.h"

static const uint32_t NOBODY = UINT32_MAX;

static const placesim_pace SLOW_LINK = {.link_kib_per_s = 10, .keep_s = 60};
static const uint32_t LARGE_SET[1] = {50000};

static void sessions_before_a_reset_share_the_next_window_too(ctest_t *test) {
    placesim_session_kit_begin(100000);
    placesim_session_kit_account(ACCOUNTROOM_WHOLE_PPM, ACCOUNTROOM_WHOLE_PPM);
    for (uint32_t index = 0; index < 3; index++) {
        placesim_session_kit_session((session_kit_spec){index, SESSION_KIT_HOUR_MS - 1000, SESSION_KIT_HOUR_MS, 1000, 0});
    }
    (void)placesim_session_kit_run(test);
    placesim_session_kit_ended(test, 0, 2u * SESSION_KIT_HOUR_MS - 1000u);
    placesim_session_kit_ended(test, 1, 10799003);
    placesim_session_kit_ended(test, 2, 14399007);
}

static void a_build_that_comes_later_raises_the_reservation(ctest_t *test) {
    placesim_session_kit_begin(100000);
    placesim_session_kit_account(ACCOUNTROOM_WHOLE_PPM, ACCOUNTROOM_WHOLE_PPM);
    placesim_session_kit_session((session_kit_spec){0, 0, 1000000, 1000, 0});
    placesim_session_kit_build(0, (session_kit_spec){1, 100000, 3000000, 1000, NOBODY});
    placesim_session_kit_session((session_kit_spec){2, 200000, 2000000, 1000, 0});
    (void)placesim_session_kit_run(test);
    placesim_session_kit_ended(test, 0, 4000000);
    placesim_session_kit_ended(test, 2, SESSION_KIT_HOUR_MS + 2000000u);
}

static void a_build_without_a_place_counts_for_the_reservation(ctest_t *test) {
    placesim_session_kit_begin(3000);
    placesim_session_kit_account(ACCOUNTROOM_WHOLE_PPM, ACCOUNTROOM_WHOLE_PPM);
    placesim_session_kit_session((session_kit_spec){0, 0, 100000, 1000, 0});
    (void)placesim_session_kit_job((session_kit_spec){1, 0, 5000000, 1999, NOBODY});
    placesim_session_kit_build(0, (session_kit_spec){2, 100000, 1000000, 1500, NOBODY});
    (void)placesim_session_kit_job((session_kit_spec){3, SESSION_KIT_HOUR_MS, 3000000, 1, 0});
    (void)placesim_session_kit_run(test);
    placesim_session_kit_ended(test, 0, 6000000);
    placesim_session_kit_ended(test, 3, 9000002);
}

static void files_still_to_come_count_for_the_reservation(ctest_t *test) {
    static const placesim_input inputs[2] = {{.set = 1}, {.set = 0}};
    static const placesim_moving moving = {.paces = &SLOW_LINK, .inputs = inputs, .set_kib = LARGE_SET, .set_count = 1};
    placesim_session_kit_begin(10000)->moving = &moving;
    placesim_session_kit_account(ACCOUNTROOM_WHOLE_PPM, ACCOUNTROOM_WHOLE_PPM);
    placesim_session_kit_session((session_kit_spec){0, 0, 100000, 1000, 0});
    placesim_session_kit_session((session_kit_spec){1, SESSION_KIT_HOUR_MS, 3000000, 1000, 0});
    (void)placesim_session_kit_run(test);
    placesim_session_kit_ended(test, 0, 5100000);
    placesim_session_kit_ended(test, 1, 8100002);
}

static void a_build_that_waits_for_files_counts_for_the_reservation(ctest_t *test) {
    static const placesim_input inputs[4] = {{.set = 0}, {.set = 1}, {.set = 1}, {.set = 0}};
    static const placesim_moving moving = {.paces = &SLOW_LINK, .inputs = inputs, .set_kib = LARGE_SET, .set_count = 1};
    placesim_session_kit_begin(10000)->moving = &moving;
    placesim_session_kit_account(ACCOUNTROOM_WHOLE_PPM, ACCOUNTROOM_WHOLE_PPM);
    placesim_session_kit_session((session_kit_spec){0, 0, 100000, 1000, 0});
    (void)placesim_session_kit_job((session_kit_spec){1, 0, 1000, 1000, NOBODY});
    placesim_session_kit_build(0, (session_kit_spec){2, 100000, 100000, 1000, NOBODY});
    placesim_session_kit_session((session_kit_spec){3, SESSION_KIT_HOUR_MS, 3000000, 1000, 0});
    (void)placesim_session_kit_run(test);
    placesim_session_kit_ended(test, 0, 5100000);
    placesim_session_kit_ended(test, 3, 8100002);
}

static void a_session_that_enters_again_counts_its_running_build(ctest_t *test) {
    placesim_session_job *meta;
    placesim_session_kit_begin(10000);
    placesim_session_kit_account(ACCOUNTROOM_WHOLE_PPM, ACCOUNTROOM_WHOLE_PPM);
    (void)placesim_session_kit_job((session_kit_spec){0, 0, 600000, 7500, NOBODY});
    meta = placesim_session_kit_job((session_kit_spec){1, 0, 1000000, 1000, 0});
    meta->is_session = true;
    meta->safe_peak_kib = 1500;
    meta->peak_kib = 3000;
    meta->peak_count = 1;
    placesim_session_kit_build(1, (session_kit_spec){2, 500000, 2000000, 1000, NOBODY});
    placesim_session_kit_session((session_kit_spec){3, 600000, 2000000, 1000, 0});
    (void)placesim_session_kit_run(test);
    placesim_session_kit_ended(test, 1, 3500000);
    placesim_session_kit_ended(test, 3, 5400002);
}

static void a_slow_machine_needs_more_of_the_account(ctest_t *test) {
    placesim_session_kit_begin(100);
    placesim_kit_machine(64000, 500)->size.memory_kib = 10000;
    placesim_session_kit_account(500000, ACCOUNTROOM_WHOLE_PPM);
    placesim_session_kit_session((session_kit_spec){0, 0, 1500000, 1000, 0});
    (void)placesim_session_kit_run(test);
    placesim_session_kit_ended(test, 0, 4800000);
}

static void a_fast_machine_needs_less_of_the_account(ctest_t *test) {
    placesim_session_kit_begin(10000);
    placesim_session_kit_account(500000, ACCOUNTROOM_WHOLE_PPM);
    placesim_kit_plan()->machine_count = 0;
    placesim_kit_machine(64000, 2000)->size.memory_kib = 10000;
    placesim_session_kit_session((session_kit_spec){0, 0, 1800000, 1000, 0});
    placesim_session_kit_session((session_kit_spec){1, 0, 1800000, 1000, 0});
    (void)placesim_session_kit_run(test);
    placesim_session_kit_ended(test, 0, 900000);
    placesim_session_kit_ended(test, 1, 900000);
}

static void the_later_reset_of_two_windows_still_wakes(ctest_t *test) {
    accountroom_window *longer;
    placesim_session_kit_begin(10000);
    placesim_session_kit_account(0, ACCOUNTROOM_WHOLE_PPM);
    longer = placesim_session_kit_account(0, 1000);
    longer->reset_us *= 5;
    longer->length_us *= 5;
    placesim_session_kit_session((session_kit_spec){0, 0, 1000, 1000, 0});
    (void)placesim_session_kit_run(test);
    placesim_session_kit_ended(test, 0, 5u * SESSION_KIT_HOUR_MS + 1000u);
}

static void a_full_account_is_counted_once_at_one_time(ctest_t *test) {
    const placesim *sim;
    placesim_session_kit_begin(10000);
    placesim_session_kit_account(0, ACCOUNTROOM_WHOLE_PPM);
    placesim_session_kit_session((session_kit_spec){0, 0, 1000, 1000, 0});
    placesim_session_kit_session((session_kit_spec){1, 0, 1000, 1000, NOBODY});
    placesim_session_kit_build(1, (session_kit_spec){2, 0, 100, 1000, NOBODY});
    sim = placesim_session_kit_run(test);
    CHECK_EQ_U64(test, sim->session_loads.wait_counts[PLACESIM_DIM_ACCOUNT], 3);
    placesim_session_kit_ended(test, 0, SESSION_KIT_HOUR_MS + 1000u);
}

static void the_length_of_a_window_has_a_limit(ctest_t *test) {
    static placesim sim;
    placesim_result result;
    accountroom_window *window;
    placesim_session_kit_begin(10000);
    window = placesim_session_kit_account(ACCOUNTROOM_WHOLE_PPM, 1000);
    placesim_session_kit_session((session_kit_spec){0, 0, 1000, 1000, 0});
    window->length_us = ACCOUNTROOM_LENGTH_MOST_US;
    CHECK_EQ_U64(test, placesim_run(&sim, placesim_kit_plan(), &result), PLACESIM_OK);
    CHECK_EQ_U64(test, result.ended, 1);
    window->length_us = ACCOUNTROOM_LENGTH_MOST_US + 1u;
    CHECK_EQ_U64(test, placesim_run(&sim, placesim_kit_plan(), &result), PLACESIM_E_JOB);
}

CTEST_SUITE("placesim_session_account",
            {"sessions_before_a_reset_share_the_next_window_too", sessions_before_a_reset_share_the_next_window_too},
            {"a_build_that_comes_later_raises_the_reservation", a_build_that_comes_later_raises_the_reservation},
            {"a_build_without_a_place_counts_for_the_reservation", a_build_without_a_place_counts_for_the_reservation},
            {"files_still_to_come_count_for_the_reservation", files_still_to_come_count_for_the_reservation},
            {"a_build_that_waits_for_files_counts_for_the_reservation", a_build_that_waits_for_files_counts_for_the_reservation},
            {"a_session_that_enters_again_counts_its_running_build", a_session_that_enters_again_counts_its_running_build},
            {"a_slow_machine_needs_more_of_the_account", a_slow_machine_needs_more_of_the_account},
            {"a_fast_machine_needs_less_of_the_account", a_fast_machine_needs_less_of_the_account},
            {"the_later_reset_of_two_windows_still_wakes", the_later_reset_of_two_windows_still_wakes},
            {"a_full_account_is_counted_once_at_one_time", a_full_account_is_counted_once_at_one_time},
            {"the_length_of_a_window_has_a_limit", the_length_of_a_window_has_a_limit})
