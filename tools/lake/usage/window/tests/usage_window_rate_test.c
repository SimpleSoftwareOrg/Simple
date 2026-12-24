#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/lake/usage/window/tests/window_kit.h"

static bool ends_at(const usage_window_time *end, int64_t after_ms) {
    return end->known && end->at_ms == kit_time(after_ms);
}

static void t_steady_use_gives_a_range(ctest_t *test) {
    usage_forecast forecast;
    kit_begin("five_hour");
    CHECK(test, kit_share(0, 100000) && kit_share(KIT_HOUR_MS, 200000) && kit_share(2 * KIT_HOUR_MS, 300000));
    forecast = kit_forecast(2 * KIT_HOUR_MS);
    CHECK_EQ_U64(test, forecast.state, USAGE_UNKNOWN_RESET);
    CHECK(test, forecast.used_known && forecast.rate_known);
    CHECK_EQ_U64(test, forecast.used_ppm, 300000);
    CHECK_EQ_U64(test, forecast.rate_ppm_per_hour, 100000);
    CHECK(test, ends_at(&forecast.newest, 2 * KIT_HOUR_MS));
    CHECK(test, ends_at(&forecast.early_end, 2 * KIT_HOUR_MS + 24000000));
    CHECK(test, ends_at(&forecast.late_end, 2 * KIT_HOUR_MS + 26526315));
}

static void t_a_flat_meter_has_an_open_late_end(ctest_t *test) {
    usage_forecast forecast;
    kit_begin("five_hour");
    CHECK(test, kit_share(0, 400000) && kit_share(KIT_HOUR_MS, 400000) && kit_share(2 * KIT_HOUR_MS, 400000));
    forecast = kit_forecast(2 * KIT_HOUR_MS);
    CHECK(test, forecast.rate_known && !forecast.late_end.known);
    CHECK_EQ_U64(test, forecast.rate_ppm_per_hour, 0);
    CHECK(test, ends_at(&forecast.early_end, 2 * KIT_HOUR_MS + 432000000));
}

static void t_a_rise_of_one_point_has_an_open_late_end(ctest_t *test) {
    usage_forecast forecast;
    kit_begin("five_hour");
    CHECK(test, kit_share(0, 400000) && kit_share(KIT_HOUR_MS, 410000));
    forecast = kit_forecast(KIT_HOUR_MS);
    CHECK_EQ_U64(test, forecast.rate_ppm_per_hour, 10000);
    CHECK(test, !forecast.late_end.known);
    CHECK(test, ends_at(&forecast.early_end, KIT_HOUR_MS + 106200000));
    kit_begin("five_hour");
    CHECK(test, kit_share(0, 400000) && kit_share(KIT_HOUR_MS, 420000));
    forecast = kit_forecast(KIT_HOUR_MS);
    CHECK(test, ends_at(&forecast.early_end, KIT_HOUR_MS + 69600000));
    CHECK(test, ends_at(&forecast.late_end, KIT_HOUR_MS + 208800000));
}

static void t_noise_below_one_point_starts_no_period(ctest_t *test) {
    usage_forecast forecast;
    kit_begin("five_hour");
    CHECK(test, kit_share(0, 500000) && kit_share(15 * KIT_MINUTE_MS, 504500));
    CHECK(test, kit_share(30 * KIT_MINUTE_MS, 500000) && kit_share(45 * KIT_MINUTE_MS, 504500));
    forecast = kit_forecast(45 * KIT_MINUTE_MS);
    CHECK_EQ_U64(test, forecast.rate_ppm_per_hour, 6000);
    CHECK(test, !forecast.late_end.known);
    CHECK(test, ends_at(&forecast.early_end, 45 * KIT_MINUTE_MS + 92265517));
}

static void t_a_small_step_down_counts_as_flat(ctest_t *test) {
    usage_forecast forecast;
    kit_begin("five_hour");
    CHECK(test, kit_share(0, 504500) && kit_share(30 * KIT_MINUTE_MS, 500000));
    forecast = kit_forecast(30 * KIT_MINUTE_MS);
    CHECK(test, forecast.rate_known);
    CHECK_EQ_U64(test, forecast.rate_ppm_per_hour, 0);
    CHECK(test, ends_at(&forecast.early_end, 30 * KIT_MINUTE_MS + 90000000));
}

static void t_a_gap_of_days_gives_no_rate(ctest_t *test) {
    int64_t back = 3 * (int64_t)KIT_DAY_MS;
    usage_forecast forecast;
    kit_begin("five_hour");
    CHECK(test, kit_share(0, 100000) && kit_share(back, 300000));
    forecast = kit_forecast(back);
    CHECK_EQ_U64(test, forecast.state, USAGE_NO_RATE);
    CHECK(test, !forecast.rate_known && !forecast.early_end.known && !forecast.late_end.known);
    CHECK(test, kit_share(back + 30 * KIT_MINUTE_MS, 310000));
    forecast = kit_forecast(back + 30 * KIT_MINUTE_MS);
    CHECK_EQ_U64(test, forecast.rate_ppm_per_hour, 20000);
    CHECK(test, ends_at(&forecast.early_end, back + 30 * KIT_MINUTE_MS + 62100000));
}

static void t_the_rate_looks_six_hours_back(ctest_t *test) {
    kit_begin("five_hour");
    CHECK(test, kit_share(0, 100000) && kit_share(KIT_HOUR_MS, 200000) && kit_share(6 * KIT_HOUR_MS, 200000));
    CHECK_EQ_U64(test, kit_forecast(6 * KIT_HOUR_MS).rate_ppm_per_hour, 16666);
    kit_begin("five_hour");
    CHECK(test, kit_share(0, 100000) && kit_share(KIT_HOUR_MS, 200000) && kit_share(6 * KIT_HOUR_MS + 1, 200000));
    CHECK(test, kit_forecast(6 * KIT_HOUR_MS + 1).rate_known);
    CHECK_EQ_U64(test, kit_forecast(6 * KIT_HOUR_MS + 1).rate_ppm_per_hour, 0);
}

static void t_less_than_thirty_minutes_give_no_rate(ctest_t *test) {
    kit_begin("five_hour");
    CHECK(test, kit_share(0, 100000));
    CHECK_EQ_U64(test, kit_forecast(0).state, USAGE_NO_RATE);
    CHECK(test, kit_share(30 * KIT_MINUTE_MS - 1, 200000));
    CHECK_EQ_U64(test, kit_forecast(30 * KIT_MINUTE_MS).state, USAGE_NO_RATE);
    CHECK(test, kit_share(30 * KIT_MINUTE_MS, 200000));
    CHECK_EQ_U64(test, kit_forecast(30 * KIT_MINUTE_MS).state, USAGE_UNKNOWN_RESET);
}

static void t_a_reset_between_samples_starts_a_new_period(ctest_t *test) {
    usage_forecast forecast;
    kit_begin("five_hour");
    CHECK(test, kit_share(0, 650000) && kit_share(KIT_HOUR_MS, 800000) && kit_share(2 * KIT_HOUR_MS, 70000));
    CHECK_EQ_U64(test, kit_forecast(2 * KIT_HOUR_MS).state, USAGE_NO_RATE);
    CHECK(test, kit_share(3 * KIT_HOUR_MS, 100000));
    forecast = kit_forecast(3 * KIT_HOUR_MS);
    CHECK_EQ_U64(test, forecast.rate_ppm_per_hour, 30000);
    CHECK(test, ends_at(&forecast.early_end, 3 * KIT_HOUR_MS + 81000000));
    CHECK(test, ends_at(&forecast.late_end, 3 * KIT_HOUR_MS + 162000000));
}

static void t_a_drop_of_one_point_is_a_new_period(ctest_t *test) {
    kit_begin("five_hour");
    CHECK(test, kit_share(0, 100000) && kit_share(KIT_HOUR_MS, 90001));
    CHECK(test, kit_forecast(KIT_HOUR_MS).rate_known);
    kit_begin("five_hour");
    CHECK(test, kit_share(0, 100000) && kit_share(KIT_HOUR_MS, 90000));
    CHECK_EQ_U64(test, kit_forecast(KIT_HOUR_MS).state, USAGE_NO_RATE);
}

static void t_a_refusal_between_two_samples_changes_no_rate(ctest_t *test) {
    usage_forecast with;
    usage_forecast without;
    kit_begin("five_hour");
    CHECK(test, kit_share(0, 720000) && kit_refusal(30 * KIT_MINUTE_MS, KIT_DAY_MS) && kit_share(KIT_HOUR_MS, 730000));
    with = kit_forecast(KIT_HOUR_MS);
    kit_begin("five_hour");
    CHECK(test, kit_anchor(0, KIT_DAY_MS) && kit_share(0, 720000) && kit_share(KIT_HOUR_MS, 730000));
    without = kit_forecast(KIT_HOUR_MS);
    CHECK_EQ_U64(test, with.rate_ppm_per_hour, 10000);
    CHECK_EQ_U64(test, with.used_ppm, 730000);
    CHECK_EQ_U64(test, with.state, USAGE_MAY_EMPTY);
    CHECK(test, memcmp(&with, &without, sizeof with) == 0);
}

static void t_only_the_last_128_samples_are_kept(ctest_t *test) {
    int64_t after = 0;
    uint32_t index;
    kit_begin("five_hour");
    for (index = 0; index < USAGE_WINDOW_SAMPLES; index++) {
        after = (int64_t)index * KIT_MINUTE_MS;
        CHECK(test, kit_share(after, index == 0 ? 100000 : 200000));
    }
    CHECK_EQ_U64(test, kit_forecast(after).rate_ppm_per_hour, 100000u * 60u / 127u);
    after += KIT_MINUTE_MS;
    CHECK(test, kit_share(after, 200000));
    CHECK(test, kit_forecast(after).rate_known);
    CHECK_EQ_U64(test, kit_forecast(after).rate_ppm_per_hour, 0);
}

static void t_a_sample_earlier_than_the_last_is_refused(ctest_t *test) {
    kit_begin("five_hour");
    CHECK(test, kit_share(KIT_HOUR_MS, 100000));
    CHECK(test, !kit_share(KIT_HOUR_MS - 1, 900000));
    CHECK_EQ_U64(test, kit_forecast(KIT_HOUR_MS).used_ppm, 100000);
    CHECK(test, kit_refusal(2 * KIT_HOUR_MS, 3 * KIT_HOUR_MS));
    CHECK(test, !kit_share(2 * KIT_HOUR_MS - 1, 900000));
    CHECK(test, !kit_anchor(0, KIT_DAY_MS));
}

static void t_of_two_samples_at_one_time_the_first_counts(ctest_t *test) {
    kit_begin("five_hour");
    CHECK(test, kit_share(0, 100000) && kit_share(0, 500000) && kit_share(0, 0));
    CHECK_EQ_U64(test, kit_forecast(0).used_ppm, 100000);
    CHECK_EQ_U64(test, kit_forecast(0).state, USAGE_NO_RATE);
    CHECK(test, kit_share(KIT_HOUR_MS, 200000));
    CHECK_EQ_U64(test, kit_forecast(KIT_HOUR_MS).rate_ppm_per_hour, 100000);
}

CTEST_SUITE("usage_window_rate", {"steady_use_gives_a_range", t_steady_use_gives_a_range},
            {"a_flat_meter_has_an_open_late_end", t_a_flat_meter_has_an_open_late_end},
            {"a_rise_of_one_point_has_an_open_late_end", t_a_rise_of_one_point_has_an_open_late_end},
            {"noise_below_one_point_starts_no_period", t_noise_below_one_point_starts_no_period},
            {"a_small_step_down_counts_as_flat", t_a_small_step_down_counts_as_flat},
            {"a_gap_of_days_gives_no_rate", t_a_gap_of_days_gives_no_rate},
            {"the_rate_looks_six_hours_back", t_the_rate_looks_six_hours_back},
            {"less_than_thirty_minutes_give_no_rate", t_less_than_thirty_minutes_give_no_rate},
            {"a_reset_between_samples_starts_a_new_period", t_a_reset_between_samples_starts_a_new_period},
            {"a_drop_of_one_point_is_a_new_period", t_a_drop_of_one_point_is_a_new_period},
            {"a_refusal_between_two_samples_changes_no_rate", t_a_refusal_between_two_samples_changes_no_rate},
            {"only_the_last_128_samples_are_kept", t_only_the_last_128_samples_are_kept},
            {"a_sample_earlier_than_the_last_is_refused", t_a_sample_earlier_than_the_last_is_refused},
            {"of_two_samples_at_one_time_the_first_counts", t_of_two_samples_at_one_time_the_first_counts})
