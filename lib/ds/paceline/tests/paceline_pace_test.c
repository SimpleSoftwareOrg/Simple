#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/paceline/paceline.h"
#include "lib/ds/paceline/tests/paceline_kit.h"

enum { GOAL = 500000, STEP = 10, HOUR = 60, LONG = 61, ROWS = 10 };

typedef struct pace_row {
    uint32_t forecast_ppm;
    int64_t minutes;
    paceline_pace pace;
} pace_row;

static paceline_pace follow_us(paceline_state *state, const paceline_reading *reading, int64_t now_us) {
    paceline_rule rule = paceline_usual();
    rule.goal_ppm = GOAL;
    return paceline_follow(&rule, state, reading, now_us);
}

static paceline_pace follow(paceline_state *state, int64_t minutes, uint32_t forecast_ppm) {
    paceline_reading reading = paceline_kit_reading(minutes, forecast_ppm, 0);
    return follow_us(state, &reading, paceline_kit_at(minutes));
}

static paceline_pace follow_all(paceline_state *state, int64_t from, int64_t until, uint32_t forecast_ppm) {
    for (int64_t minutes = from; minutes < until; minutes += STEP) (void)follow(state, minutes, forecast_ppm);
    return follow(state, until, forecast_ppm);
}

static void t_r12_more_than_ten_points_for_more_than_an_hour(ctest_t *test) {
    static const pace_row rows[ROWS] = {
        {600000, 59, PACELINE_FITS}, {600000, 61, PACELINE_FITS}, {600001, 59, PACELINE_FITS}, {600001, 60, PACELINE_FITS},
        {600001, 61, PACELINE_FAST}, {400000, 59, PACELINE_FITS}, {400000, 61, PACELINE_FITS}, {399999, 59, PACELINE_FITS},
        {399999, 60, PACELINE_FITS}, {399999, 61, PACELINE_SLOW},
    };
    for (uint32_t index = 0; index < ROWS; index++) {
        paceline_state state = {0};
        CHECK_EQ_U64(test, follow_all(&state, 0, rows[index].minutes, rows[index].forecast_ppm), rows[index].pace);
    }
}

static void t_the_hour_ends_to_the_microsecond(ctest_t *test) {
    paceline_state state = {0};
    paceline_reading reading = paceline_kit_reading(HOUR, 600001, 0);
    CHECK_EQ_U64(test, follow_all(&state, 0, HOUR, 600001), PACELINE_FITS);
    CHECK_EQ_U64(test, follow_us(&state, &reading, paceline_kit_at(HOUR) + 1), PACELINE_FAST);
}

static void t_a_break_starts_the_hour_anew(ctest_t *test) {
    paceline_state state = {0};
    (void)follow_all(&state, 0, 50, 600001);
    (void)follow(&state, 55, 600000);
    CHECK_EQ_U64(test, follow_all(&state, 60, 120, 600001), PACELINE_FITS);
    CHECK_EQ_U64(test, follow(&state, 121, 600001), PACELINE_FAST);
}

static void t_it_fits_again_within_eight_points(ctest_t *test) {
    paceline_state fast = {0};
    paceline_state slow = {0};
    (void)follow_all(&fast, 0, LONG, 600001);
    (void)follow_all(&slow, 0, LONG, 399999);
    CHECK_EQ_U64(test, follow_all(&fast, 70, 200, 580001), PACELINE_FAST);
    CHECK_EQ_U64(test, follow_all(&slow, 70, 200, 419999), PACELINE_SLOW);
    CHECK_EQ_U64(test, follow(&fast, 210, 580000), PACELINE_FITS);
    CHECK_EQ_U64(test, follow(&slow, 210, 420000), PACELINE_FITS);
    CHECK_EQ_U64(test, follow(&fast, 220, 600001), PACELINE_FITS);
    CHECK_EQ_U64(test, follow(&slow, 220, 399999), PACELINE_FITS);
}

static void t_the_other_side_is_no_way_to_stay_fast(ctest_t *test) {
    paceline_state state = {0};
    (void)follow_all(&state, 0, LONG, 600001);
    CHECK_EQ_U64(test, follow(&state, 70, 419999), PACELINE_FITS);
    CHECK_EQ_U64(test, follow_all(&state, 80, 140, 399999), PACELINE_FITS);
    CHECK_EQ_U64(test, follow(&state, 141, 399999), PACELINE_SLOW);
    CHECK_EQ_U64(test, follow_all(&state, 150, 210, 600001), PACELINE_FITS);
    CHECK_EQ_U64(test, follow(&state, 211, 600001), PACELINE_FAST);
}

static void t_a_gap_in_the_samples_starts_the_hour_anew(ctest_t *test) {
    paceline_state state = {0};
    CHECK_EQ_U64(test, follow_all(&state, 0, LONG, 600001), PACELINE_FAST);
    CHECK_EQ_U64(test, follow(&state, LONG + HOUR, 600001), PACELINE_FAST);
    CHECK_EQ_U64(test, follow(&state, 182, 600001), PACELINE_FITS);
    CHECK_EQ_U64(test, follow_all(&state, 190, 242, 600001), PACELINE_FITS);
    CHECK_EQ_U64(test, follow(&state, 243, 600001), PACELINE_FAST);
}

static void hold_the_first_sample(paceline_state *state) {
    paceline_reading first = paceline_kit_reading(0, 600001, 0);
    for (int64_t minutes = 0; minutes <= HOUR; minutes += STEP) (void)follow_us(state, &first, paceline_kit_at(minutes));
}

static void t_calls_without_a_new_sample_do_not_close_a_gap(ctest_t *test) {
    paceline_state state = {0};
    hold_the_first_sample(&state);
    CHECK_EQ_U64(test, follow(&state, LONG, 600001), PACELINE_FITS);
}

static void t_a_sample_that_comes_late_is_no_gap(ctest_t *test) {
    paceline_state state = {0};
    paceline_reading late = paceline_kit_reading(HOUR - STEP, 600001, 0);
    hold_the_first_sample(&state);
    CHECK_EQ_U64(test, follow_us(&state, &late, paceline_kit_at(LONG)), PACELINE_FAST);
}

static void t_the_hour_begins_with_the_call_that_saw_it_first(ctest_t *test) {
    paceline_state state = {0};
    paceline_reading late = paceline_kit_reading(0, 600001, 0);
    CHECK_EQ_U64(test, follow_us(&state, &late, paceline_kit_at(STEP)), PACELINE_FITS);
    CHECK_EQ_U64(test, follow_all(&state, 2 * STEP, HOUR + STEP, 600001), PACELINE_FITS);
    CHECK_EQ_U64(test, follow(&state, LONG + STEP, 600001), PACELINE_FAST);
}

static void t_an_unknown_forecast_starts_the_hour_anew(ctest_t *test) {
    paceline_state state = {0};
    paceline_reading reading = paceline_kit_reading(70, 600001, 0);
    CHECK_EQ_U64(test, follow_all(&state, 0, LONG, 600001), PACELINE_FAST);
    reading.pace_known = false;
    CHECK_EQ_U64(test, follow_us(&state, &reading, paceline_kit_at(70)), PACELINE_UNKNOWN);
    CHECK_EQ_U64(test, follow_all(&state, 80, 140, 600001), PACELINE_FITS);
    CHECK_EQ_U64(test, follow(&state, 141, 600001), PACELINE_FAST);
}

static void t_a_small_goal_is_never_too_slow(ctest_t *test) {
    paceline_state state = {0};
    paceline_rule rule = paceline_usual();
    rule.goal_ppm = rule.apart_ppm / 2;
    for (int64_t minutes = 0; minutes <= HOUR + STEP; minutes += STEP) {
        paceline_reading reading = paceline_kit_reading(minutes, 0, 0);
        CHECK_EQ_U64(test, paceline_follow(&rule, &state, &reading, paceline_kit_at(minutes)), PACELINE_FITS);
    }
}

static void t_a_goal_above_the_whole_is_the_whole(ctest_t *test) {
    paceline_state state = {0};
    paceline_rule rule = paceline_usual();
    rule.goal_ppm = UINT32_MAX;
    for (int64_t minutes = 0; minutes <= HOUR + STEP; minutes += STEP) {
        paceline_reading reading = paceline_kit_reading(minutes, PACELINE_WHOLE_PPM + rule.apart_ppm + 1, 0);
        (void)paceline_follow(&rule, &state, &reading, paceline_kit_at(minutes));
    }
    CHECK_EQ_U64(test, state.pace, PACELINE_FAST);
}

CTEST_SUITE("paceline_pace",
            {"r12_more_than_ten_points_for_more_than_an_hour", t_r12_more_than_ten_points_for_more_than_an_hour},
            {"the_hour_ends_to_the_microsecond", t_the_hour_ends_to_the_microsecond},
            {"a_break_starts_the_hour_anew", t_a_break_starts_the_hour_anew},
            {"it_fits_again_within_eight_points", t_it_fits_again_within_eight_points},
            {"the_other_side_is_no_way_to_stay_fast", t_the_other_side_is_no_way_to_stay_fast},
            {"a_gap_in_the_samples_starts_the_hour_anew", t_a_gap_in_the_samples_starts_the_hour_anew},
            {"calls_without_a_new_sample_do_not_close_a_gap", t_calls_without_a_new_sample_do_not_close_a_gap},
            {"a_sample_that_comes_late_is_no_gap", t_a_sample_that_comes_late_is_no_gap},
            {"the_hour_begins_with_the_call_that_saw_it_first", t_the_hour_begins_with_the_call_that_saw_it_first},
            {"an_unknown_forecast_starts_the_hour_anew", t_an_unknown_forecast_starts_the_hour_anew},
            {"a_small_goal_is_never_too_slow", t_a_small_goal_is_never_too_slow},
            {"a_goal_above_the_whole_is_the_whole", t_a_goal_above_the_whole_is_the_whole})
