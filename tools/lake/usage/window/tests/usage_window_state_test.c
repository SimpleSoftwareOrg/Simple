#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/lake/usage/window/tests/window_kit.h"

static const int64_t kit_day = KIT_DAY_MS;

static bool resets_at(const usage_forecast *forecast, int64_t after_ms, bool inferred) {
    return forecast->reset.known && forecast->reset.at_ms == kit_time(after_ms) && forecast->reset_inferred == inferred;
}

static void t_a_meter_flat_at_the_top_is_empty(ctest_t *test) {
    usage_forecast forecast;
    uint32_t index;
    kit_begin("seven_day");
    CHECK(test, kit_anchor(0, 2 * kit_day));
    for (index = 0; index < 8; index++) CHECK(test, kit_share((int64_t)index * 15 * KIT_MINUTE_MS, 1000000));
    forecast = kit_forecast(2 * KIT_HOUR_MS);
    CHECK_EQ_U64(test, forecast.state, USAGE_EMPTY);
    CHECK(test, resets_at(&forecast, 2 * kit_day, false));
    CHECK(test, !forecast.rate_known && !forecast.early_end.known && !forecast.late_end.known);
}

static void t_a_refusal_with_its_reset_ahead_is_empty(ctest_t *test) {
    usage_forecast forecast;
    kit_begin("seven_day");
    CHECK(test, kit_share(0, 720000) && kit_refusal(KIT_MINUTE_MS, kit_day));
    forecast = kit_forecast(5 * KIT_HOUR_MS);
    CHECK_EQ_U64(test, forecast.state, USAGE_EMPTY);
    CHECK_EQ_U64(test, forecast.used_ppm, 720000);
    CHECK_EQ_U64(test, kit_forecast(kit_day - 1).state, USAGE_EMPTY);
    CHECK_EQ_U64(test, kit_forecast(kit_day).state, USAGE_STALE);
}

static void t_a_sample_after_a_refusal_ends_it(ctest_t *test) {
    kit_begin("seven_day");
    CHECK(test, kit_refusal(0, kit_day));
    CHECK_EQ_U64(test, kit_forecast(1).state, USAGE_EMPTY);
    CHECK(test, kit_share(KIT_HOUR_MS, 0));
    CHECK_EQ_U64(test, kit_forecast(KIT_HOUR_MS).state, USAGE_NO_RATE);
    CHECK(test, kit_refusal(KIT_HOUR_MS, kit_day));
    CHECK_EQ_U64(test, kit_forecast(KIT_HOUR_MS).state, USAGE_NO_RATE);
}

static void t_a_refusal_alone_has_no_share(ctest_t *test) {
    usage_forecast forecast;
    kit_begin("five_hour");
    CHECK(test, kit_refusal(0, KIT_HOUR_MS));
    forecast = kit_forecast(2 * KIT_HOUR_MS);
    CHECK(test, !forecast.used_known && !forecast.newest.known && !forecast.reset.known);
    CHECK_EQ_U64(test, forecast.state, USAGE_NO_RATE);
}

static void t_a_share_older_than_an_hour_is_stale(ctest_t *test) {
    usage_forecast forecast;
    kit_begin("five_hour");
    CHECK(test, kit_share(0, 100000) && kit_share(KIT_HOUR_MS, 200000));
    CHECK_EQ_U64(test, kit_forecast(KIT_HOUR_MS + 60 * KIT_MINUTE_MS).state, USAGE_UNKNOWN_RESET);
    forecast = kit_forecast(KIT_HOUR_MS + 61 * KIT_MINUTE_MS);
    CHECK_EQ_U64(test, forecast.state, USAGE_STALE);
    CHECK(test, forecast.used_known && !forecast.rate_known && !forecast.early_end.known && !forecast.late_end.known);
    CHECK(test, kit_share(2 * KIT_HOUR_MS, 1000000));
    CHECK_EQ_U64(test, kit_forecast(3 * KIT_HOUR_MS + 1).state, USAGE_STALE);
}

static bool only_a_share_is_told(const usage_forecast *forecast) {
    return forecast->used_known && !forecast->rate_known && !forecast->early_end.known && !forecast->late_end.known;
}

static void t_a_full_meter_is_stale_after_its_reset(ctest_t *test) {
    usage_forecast forecast;
    kit_begin("seven_day");
    CHECK(test, kit_share(0, 1000000) && kit_share(115 * KIT_MINUTE_MS, 1000000) && kit_anchor(2 * KIT_HOUR_MS, 2 * KIT_HOUR_MS));
    CHECK_EQ_U64(test, kit_forecast(2 * KIT_HOUR_MS - 1).state, USAGE_EMPTY);
    CHECK_EQ_U64(test, kit_forecast(2 * KIT_HOUR_MS).state, USAGE_STALE);
    forecast = kit_forecast(125 * KIT_MINUTE_MS);
    CHECK_EQ_U64(test, forecast.state, USAGE_STALE);
    CHECK(test, only_a_share_is_told(&forecast) && resets_at(&forecast, 7 * kit_day + 2 * KIT_HOUR_MS, true));
    CHECK(test, kit_share(2 * KIT_HOUR_MS, 1000000));
    CHECK_EQ_U64(test, kit_forecast(125 * KIT_MINUTE_MS).state, USAGE_EMPTY);
}

static void t_a_rising_meter_is_stale_after_its_reset(ctest_t *test) {
    static const char *const names[] = {"seven_day", "five_hour"};
    usage_forecast forecast;
    uint32_t index;
    for (index = 0; index < 2; index++) {
        kit_begin(names[index]);
        CHECK(test, kit_anchor(0, 125 * KIT_MINUTE_MS) && kit_share(0, 800000) && kit_share(2 * KIT_HOUR_MS, 900000));
        CHECK_EQ_U64(test, kit_forecast(125 * KIT_MINUTE_MS - 1).state, USAGE_LASTS);
        forecast = kit_forecast(130 * KIT_MINUTE_MS);
        CHECK_EQ_U64(test, forecast.state, USAGE_STALE);
        CHECK(test, only_a_share_is_told(&forecast));
    }
}

static void t_an_inferred_reset_ends_a_period_too(ctest_t *test) {
    int64_t reset = 14 * kit_day;
    kit_begin("seven_day");
    CHECK(test, kit_anchor(0, 0) && kit_share(reset - 2 * KIT_HOUR_MS, 800000) && kit_share(reset - 5 * KIT_MINUTE_MS, 900000));
    CHECK_EQ_U64(test, kit_forecast(reset - 1).state, USAGE_LASTS);
    CHECK_EQ_U64(test, kit_forecast(reset + 5 * KIT_MINUTE_MS).state, USAGE_STALE);
    CHECK(test, kit_share(reset + 10 * KIT_MINUTE_MS, 0));
    CHECK_EQ_U64(test, kit_forecast(reset + 10 * KIT_MINUTE_MS).state, USAGE_NO_RATE);
}

static usage_window_state state_with_reset(int64_t reset_after_ms) {
    kit_begin("five_hour");
    if (!kit_anchor(0, reset_after_ms) || !kit_share(0, 100000) || !kit_share(2 * KIT_HOUR_MS, 300000)) return USAGE_WINDOW_STATES;
    return kit_forecast(2 * KIT_HOUR_MS).state;
}

static void t_the_range_is_compared_with_the_reset(ctest_t *test) {
    int64_t early = 2 * KIT_HOUR_MS + 24000000;
    int64_t late = 2 * KIT_HOUR_MS + 26526315;
    CHECK_EQ_U64(test, state_with_reset(early - 1), USAGE_LASTS);
    CHECK_EQ_U64(test, state_with_reset(early), USAGE_LASTS);
    CHECK_EQ_U64(test, state_with_reset(early + 1), USAGE_MAY_EMPTY);
    CHECK_EQ_U64(test, state_with_reset(late), USAGE_MAY_EMPTY);
    CHECK_EQ_U64(test, state_with_reset(late + 1), USAGE_EMPTIES);
}

static void t_an_open_late_end_never_says_empties(ctest_t *test) {
    kit_begin("seven_day");
    CHECK(test, kit_anchor(0, 6 * kit_day) && kit_share(0, 900000) && kit_share(KIT_HOUR_MS, 900000));
    CHECK_EQ_U64(test, kit_forecast(KIT_HOUR_MS).state, USAGE_MAY_EMPTY);
}

static void t_an_early_drop_does_not_move_the_anchor(ctest_t *test) {
    usage_forecast forecast;
    kit_begin("seven_day");
    CHECK(test, kit_anchor(0, 3 * kit_day) && kit_share(0, 800000) && kit_share(KIT_HOUR_MS, 0));
    forecast = kit_forecast(KIT_HOUR_MS);
    CHECK(test, resets_at(&forecast, 3 * kit_day, false));
    forecast = kit_forecast(4 * kit_day);
    CHECK(test, resets_at(&forecast, 10 * kit_day, true));
}

static void t_an_old_weekly_reset_gives_the_next_one(ctest_t *test) {
    static const char *const weekly[] = {"seven_day", "seven_day_overage_included", "seven_day:model"};
    static const char *const other[] = {"five_hour", "seven_days", "seven_da", "day", "my_seven_day"};
    usage_forecast forecast;
    uint32_t index;
    for (index = 0; index < sizeof weekly / sizeof weekly[0]; index++) {
        kit_begin(weekly[index]);
        CHECK(test, kit_anchor(0, 0));
        forecast = kit_forecast(15 * kit_day);
        CHECK(test, resets_at(&forecast, 21 * kit_day, true));
        forecast = kit_forecast(14 * kit_day);
        CHECK(test, resets_at(&forecast, 21 * kit_day, true));
    }
    for (index = 0; index < sizeof other / sizeof other[0]; index++) {
        kit_begin(other[index]);
        CHECK(test, kit_anchor(0, 0));
        CHECK(test, !kit_forecast(15 * kit_day).reset.known);
    }
}

static void t_the_newest_stated_reset_counts(ctest_t *test) {
    usage_forecast forecast;
    kit_begin("seven_day");
    CHECK(test, kit_anchor(0, 5 * kit_day) && kit_refusal(KIT_HOUR_MS, 2 * kit_day));
    CHECK(test, kit_anchor(KIT_HOUR_MS, 4 * kit_day) && kit_share(2 * KIT_HOUR_MS, 100000));
    forecast = kit_forecast(2 * KIT_HOUR_MS);
    CHECK(test, resets_at(&forecast, 2 * kit_day, false));
}

static void add_extreme(int64_t time_ms, uint32_t used_ppm) {
    static usage_limit limit;
    memset(&limit, 0, sizeof limit);
    memcpy(limit.window, "seven_day", 10);
    limit.time_ms = time_ms;
    limit.used_known = true;
    limit.used_ppm = used_ppm;
    limit.reset_known = true;
    limit.reset_ms = time_ms;
    (void)kit_add(&limit);
}

static bool holds_at_every_time(void) {
    static const int64_t times[] = {INT64_MIN, -1, 0, 1, 3600001, INT64_MAX - 604800000, INT64_MAX - 1, INT64_MAX};
    uint32_t index;
    for (index = 0; index < sizeof times / sizeof times[0]; index++) {
        usage_forecast forecast = kit_forecast_at(times[index]);
        if (forecast.state >= USAGE_WINDOW_STATES) return false;
        if (forecast.reset.known && forecast.reset.at_ms <= times[index]) return false;
        if (forecast.late_end.known && forecast.late_end.at_ms < forecast.early_end.at_ms) return false;
    }
    return true;
}

static void t_extreme_values_do_not_overflow(ctest_t *test) {
    static const int64_t times[] = {0, 1, 1800000, 21600000, INT64_MAX - 21600000, INT64_MAX - 1, INT64_MAX};
    static const uint32_t shares[] = {0, 1, 10000, 999999, 1000000, 1000001, UINT32_MAX};
    uint32_t index;
    for (index = 0; index < 7u * 7u * 7u * 7u; index++) {
        kit_begin("seven_day");
        add_extreme(times[index % 7u], shares[index / 7u % 7u]);
        add_extreme(times[index / 49u % 7u], shares[index / 343u]);
        CHECK(test, holds_at_every_time());
    }
}

static void t_an_end_beyond_all_times_stops_at_the_last(ctest_t *test) {
    usage_forecast forecast;
    kit_begin("seven_day");
    add_extreme(INT64_MAX - KIT_HOUR_MS, 0);
    add_extreme(INT64_MAX, 1);
    forecast = kit_forecast_at(INT64_MAX);
    CHECK_EQ_U64(test, forecast.state, USAGE_UNKNOWN_RESET);
    CHECK(test, forecast.early_end.known && forecast.early_end.at_ms == INT64_MAX);
}

CTEST_SUITE("usage_window_state", {"a_meter_flat_at_the_top_is_empty", t_a_meter_flat_at_the_top_is_empty},
            {"a_refusal_with_its_reset_ahead_is_empty", t_a_refusal_with_its_reset_ahead_is_empty},
            {"a_sample_after_a_refusal_ends_it", t_a_sample_after_a_refusal_ends_it},
            {"a_refusal_alone_has_no_share", t_a_refusal_alone_has_no_share},
            {"a_share_older_than_an_hour_is_stale", t_a_share_older_than_an_hour_is_stale},
            {"a_full_meter_is_stale_after_its_reset", t_a_full_meter_is_stale_after_its_reset},
            {"a_rising_meter_is_stale_after_its_reset", t_a_rising_meter_is_stale_after_its_reset},
            {"an_inferred_reset_ends_a_period_too", t_an_inferred_reset_ends_a_period_too},
            {"the_range_is_compared_with_the_reset", t_the_range_is_compared_with_the_reset},
            {"an_open_late_end_never_says_empties", t_an_open_late_end_never_says_empties},
            {"an_early_drop_does_not_move_the_anchor", t_an_early_drop_does_not_move_the_anchor},
            {"an_old_weekly_reset_gives_the_next_one", t_an_old_weekly_reset_gives_the_next_one},
            {"the_newest_stated_reset_counts", t_the_newest_stated_reset_counts},
            {"extreme_values_do_not_overflow", t_extreme_values_do_not_overflow},
            {"an_end_beyond_all_times_stops_at_the_last", t_an_end_beyond_all_times_stops_at_the_last})
