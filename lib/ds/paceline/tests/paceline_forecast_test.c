#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/paceline/paceline.h"
#include "lib/ds/paceline/tests/paceline_kit.h"

enum { NOON = 4080, HOUR = 60 };

static paceline_forecast forecast_at(const paceline_reading *reading, int64_t now_us) {
    paceline_rule rule = paceline_usual();
    return paceline_forecast_of(&rule, reading, now_us);
}

static void expect(ctest_t *test, paceline_reading reading, uint64_t at_reset_ppm) {
    paceline_forecast forecast = forecast_at(&reading, paceline_kit_at(NOON));
    CHECK(test, forecast.known);
    CHECK_EQ_U64(test, forecast.at_reset_ppm, at_reset_ppm);
}

static void unknown(ctest_t *test, paceline_reading reading, int64_t now_us) {
    CHECK(test, !forecast_at(&reading, now_us).known);
    CHECK_EQ_U64(test, forecast_at(&reading, now_us).at_reset_ppm, 0);
}

static void t_used_and_pace_until_the_reset(ctest_t *test) {
    expect(test, paceline_kit_reading(NOON, 400000, 0), 400000);
    expect(test, paceline_kit_reading(NOON, 400000, 5000), 900000);
    expect(test, paceline_kit_reading(NOON, 0, 1), 100);
}

static void t_it_is_not_cut_at_the_whole(ctest_t *test) {
    expect(test, paceline_kit_reading(NOON, 400000, 9000), 1300000);
    expect(test, paceline_kit_reading(NOON, 1200000, 0), 1200000);
    expect(test, paceline_kit_reading(NOON, 1, 51240955), 5124095501);
    expect(test, paceline_kit_reading(NOON, 1, UINT64_MAX), UINT64_MAX);
}

static void t_it_counts_from_the_sample_and_stands_still_until_the_next(ctest_t *test) {
    paceline_reading reading = paceline_kit_reading(NOON, 400000, 5000);
    CHECK_EQ_U64(test, forecast_at(&reading, paceline_kit_at(NOON + HOUR)).at_reset_ppm, 900000);
}

static void t_without_a_share_a_pace_or_a_reset_it_is_unknown(ctest_t *test) {
    paceline_reading no_share = paceline_kit_reading(NOON, 400000, 5000);
    paceline_reading no_pace = no_share;
    paceline_reading no_reset = no_share;
    no_share.used_known = false;
    no_pace.pace_known = false;
    no_reset.reset_known = false;
    unknown(test, no_share, paceline_kit_at(NOON));
    unknown(test, no_pace, paceline_kit_at(NOON));
    unknown(test, no_reset, paceline_kit_at(NOON));
}

static void t_a_share_is_fresh_for_an_hour(ctest_t *test) {
    paceline_reading reading = paceline_kit_reading(NOON, 400000, 5000);
    CHECK(test, forecast_at(&reading, paceline_kit_at(NOON + HOUR)).known);
    unknown(test, reading, paceline_kit_at(NOON + HOUR) + 1);
    unknown(test, reading, paceline_kit_at(NOON) - 1);
}

static void t_a_reset_that_has_passed_is_unknown(ctest_t *test) {
    paceline_reading reading = paceline_kit_reading(KIT_LENGTH_MINUTES - 1, 400000, 5000);
    CHECK(test, forecast_at(&reading, reading.reset_us - 1).known);
    unknown(test, reading, reading.reset_us);
}

static void t_a_share_of_the_window_before_is_unknown(ctest_t *test) {
    paceline_reading reading = paceline_kit_reading(0, 400000, 5000);
    CHECK(test, forecast_at(&reading, paceline_kit_at(1)).known);
    reading.sampled_us -= 1;
    unknown(test, reading, paceline_kit_at(1));
}

static void t_a_window_has_a_length_of_up_to_a_hundred_days(ctest_t *test) {
    paceline_reading reading = paceline_kit_reading(NOON, 400000, 5000);
    reading.length_us = PACELINE_LENGTH_MOST_US;
    expect(test, reading, 900000);
    reading.length_us = PACELINE_LENGTH_MOST_US + 1;
    unknown(test, reading, paceline_kit_at(NOON));
    reading.length_us = 0;
    unknown(test, reading, paceline_kit_at(NOON));
}

CTEST_SUITE("paceline_forecast",
            {"used_and_pace_until_the_reset", t_used_and_pace_until_the_reset},
            {"it_is_not_cut_at_the_whole", t_it_is_not_cut_at_the_whole},
            {"it_counts_from_the_sample_and_stands_still_until_the_next", t_it_counts_from_the_sample_and_stands_still_until_the_next},
            {"without_a_share_a_pace_or_a_reset_it_is_unknown", t_without_a_share_a_pace_or_a_reset_it_is_unknown},
            {"a_share_is_fresh_for_an_hour", t_a_share_is_fresh_for_an_hour},
            {"a_reset_that_has_passed_is_unknown", t_a_reset_that_has_passed_is_unknown},
            {"a_share_of_the_window_before_is_unknown", t_a_share_of_the_window_before_is_unknown},
            {"a_window_has_a_length_of_up_to_a_hundred_days", t_a_window_has_a_length_of_up_to_a_hundred_days})
