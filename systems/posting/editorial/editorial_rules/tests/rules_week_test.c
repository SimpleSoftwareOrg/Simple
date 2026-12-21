#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/editorial_rules/rules.h"

static rules_state week_state;

static void week_setup_zone(ctest_t *test, rules_zone_set *zone) {
    rules_state_init(&week_state);
    CHECK_EQ_U64(test, rules_apply_zone(&week_state, zone), RULES_OK);
}

static int64_t week_utc(int32_t year, uint8_t month, uint8_t day, uint8_t hour) {
    int32_t local_day = 0;
    bool valid = rules_day_from_ymd(year, month, day, &local_day);
    return valid ? (int64_t)local_day * 86400 + (int64_t)hour * 3600 : 0;
}

static void t_week_batch_flag_requires_zone_and_valid_channel(ctest_t *test) {
    rules_state_init(&week_state);
    CHECK_EQ_U64(test, rules_apply_week_batch(&week_state, 1u, 1u), RULES_REFUSE_NO_ZONE);
    CHECK_EQ_U64(test, rules_apply_week_batch(&week_state, 0u, 1u), RULES_REFUSE_BAD_CHANNEL);
    CHECK_EQ_U64(test, rules_apply_week_batch(&week_state, 17u, 1u), RULES_REFUSE_BAD_CHANNEL);
    CHECK_EQ_U64(test, rules_apply_week_batch(&week_state, 1u, 2u), RULES_REFUSE_BAD_RULE);
    CHECK(test, !rules_week_batch_enabled(&week_state, 1u));
    CHECK_EQ_U64(test, rules_apply_week_batch(&week_state, 1u, 0u), RULES_OK);
}

static void t_week_day_boundary_is_monday_local_midnight(ctest_t *test) {
    rules_zone_set zone = {.std_offset_s = 7200, .dst_offset_s = 7200};
    int32_t day = 0;
    week_setup_zone(test, &zone);
    CHECK(test, rules_week_day(&week_state, week_utc(2026, 6, 14, 21) + 3599, &day));
    CHECK_EQ_I64(test, day, 20612);
    CHECK(test, rules_week_day(&week_state, week_utc(2026, 6, 14, 22), &day));
    CHECK_EQ_I64(test, day, 20619);
    CHECK(test, rules_week_day(&week_state, week_utc(2026, 6, 21, 21) + 3599, &day));
    CHECK_EQ_I64(test, day, 20619);
    CHECK(test, rules_week_day(&week_state, week_utc(2026, 6, 21, 22), &day));
    CHECK_EQ_I64(test, day, 20626);
}

static void t_week_boundary_holds_across_summer_time_change(ctest_t *test) {
    rules_zone_set zone = {.std_offset_s = 7200, .dst_offset_s = 10800,
                           .dst_start = {.month = 3, .hour_utc = 1},
                           .dst_end = {.month = 10, .hour_utc = 1}};
    int32_t before_day = 0;
    int32_t after_day = 0;
    int32_t next_day = 0;
    week_setup_zone(test, &zone);
    CHECK(test, rules_week_day(&week_state, week_utc(2026, 3, 29, 1) - 1, &before_day));
    CHECK(test, rules_week_day(&week_state, week_utc(2026, 3, 29, 1), &after_day));
    CHECK(test, rules_week_day(&week_state, week_utc(2026, 3, 29, 21), &next_day));
    CHECK_EQ_I64(test, before_day, 20535);
    CHECK_EQ_I64(test, after_day, 20535);
    CHECK_EQ_I64(test, next_day, 20542);
    CHECK_EQ_I64(test, rules_offset_s(&zone, week_utc(2026, 3, 29, 1) - 1), 7200);
    CHECK_EQ_I64(test, rules_offset_s(&zone, week_utc(2026, 3, 29, 1)), 10800);
}

static void t_week_batch_toggle_and_lead_lookup(ctest_t *test) {
    rules_zone_set zone = {.std_offset_s = 0, .dst_offset_s = 0};
    rules_cadence_set cadence = {.lead_s = 86400, .max_per_day = 1, .channel = 2};
    week_setup_zone(test, &zone);
    CHECK_EQ_U64(test, rules_apply_week_batch(&week_state, 2u, 1u), RULES_OK);
    CHECK(test, rules_week_batch_enabled(&week_state, 2u));
    CHECK(test, !rules_week_batch_enabled(&week_state, 1u));
    CHECK_EQ_U64(test, rules_channel_lead_s(&week_state, 2u), 0);
    CHECK_EQ_U64(test, rules_apply_cadence(&week_state, &cadence), RULES_OK);
    CHECK_EQ_U64(test, rules_channel_lead_s(&week_state, 2u), 86400);
    CHECK_EQ_U64(test, rules_apply_week_batch(&week_state, 2u, 0u), RULES_OK);
    CHECK(test, !rules_week_batch_enabled(&week_state, 2u));
}

CTEST_SUITE("rules_week",
            {"week_batch_flag_requires_zone_and_valid_channel",
             t_week_batch_flag_requires_zone_and_valid_channel},
            {"week_day_boundary_is_monday_local_midnight", t_week_day_boundary_is_monday_local_midnight},
            {"week_boundary_holds_across_summer_time_change", t_week_boundary_holds_across_summer_time_change},
            {"week_batch_toggle_and_lead_lookup", t_week_batch_toggle_and_lead_lookup})
