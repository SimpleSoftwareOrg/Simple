#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/editorial_rules/rules.h"

static rules_zone_set sofia_zone(void) {
    rules_zone_set zone = {
        .std_offset_s = 7200,
        .dst_offset_s = 10800,
        .dst_start = {.month = 3, .hour_utc = 1, .reserved = {0, 0}},
        .dst_end = {.month = 10, .hour_utc = 1, .reserved = {0, 0}},
    };
    return zone;
}

static rules_zone_set london_zone(void) {
    rules_zone_set zone = {
        .std_offset_s = 0,
        .dst_offset_s = 3600,
        .dst_start = {.month = 3, .hour_utc = 1, .reserved = {0, 0}},
        .dst_end = {.month = 10, .hour_utc = 1, .reserved = {0, 0}},
    };
    return zone;
}

static rules_zone_set south_zone(void) {
    rules_zone_set zone = {
        .std_offset_s = 36000,
        .dst_offset_s = 39600,
        .dst_start = {.month = 10, .hour_utc = 1, .reserved = {0, 0}},
        .dst_end = {.month = 4, .hour_utc = 1, .reserved = {0, 0}},
    };
    return zone;
}

static int64_t date_utc(int32_t year, uint8_t month, uint8_t day) {
    int32_t day_num = 0;
    bool ok_day = rules_day_from_ymd(year, month, day, &day_num);
    return ok_day ? (int64_t)day_num * 86400 : 0;
}

static int64_t hms(uint8_t hour, uint8_t minute, uint8_t second) {
    return (int64_t)hour * 3600 + (int64_t)minute * 60 + (int64_t)second;
}

static void check_local_fields(ctest_t *test, const rules_local_time *loc, const rules_local_time *exp) {
    CHECK_EQ_U64(test, loc->hour, exp->hour);
    CHECK_EQ_U64(test, loc->minute, exp->minute);
    CHECK_EQ_I64(test, loc->offset_s, exp->offset_s);
    CHECK_EQ_U64(test, loc->is_dst, exp->is_dst);
}

static void t_spring_change_both_sides_sofia(ctest_t *test) {
    rules_zone_set zone = sofia_zone();
    rules_local_time before;
    rules_local_time after;
    rules_local_time exp_before = {.hour = 2, .minute = 59, .offset_s = 7200, .is_dst = 0};
    rules_local_time exp_after = {.hour = 4, .minute = 0, .offset_s = 10800, .is_dst = 1};
    int64_t switch_utc = date_utc(2026, 3, 29) + hms(1, 0, 0);
    CHECK(test, rules_utc_to_local(&zone, switch_utc - 1, &before));
    CHECK_EQ_U64(test, before.day, 29);
    check_local_fields(test, &before, &exp_before);
    CHECK_EQ_U64(test, before.second, 59);
    CHECK(test, rules_utc_to_local(&zone, switch_utc, &after));
    CHECK_EQ_U64(test, after.day, 29);
    check_local_fields(test, &after, &exp_after);
    CHECK_EQ_U64(test, after.second, 0);
}

static void t_autumn_change_both_sides_sofia(ctest_t *test) {
    rules_zone_set zone = sofia_zone();
    rules_local_time before;
    rules_local_time after;
    rules_local_time exp_before = {.hour = 3, .minute = 59, .offset_s = 10800, .is_dst = 1};
    rules_local_time exp_after = {.hour = 3, .minute = 0, .offset_s = 7200, .is_dst = 0};
    int64_t switch_utc = date_utc(2026, 10, 25) + hms(1, 0, 0);
    CHECK(test, rules_utc_to_local(&zone, switch_utc - 1, &before));
    CHECK_EQ_U64(test, before.day, 25);
    check_local_fields(test, &before, &exp_before);
    CHECK_EQ_U64(test, before.second, 59);
    CHECK(test, rules_utc_to_local(&zone, switch_utc, &after));
    CHECK_EQ_U64(test, after.day, 25);
    check_local_fields(test, &after, &exp_after);
    CHECK_EQ_U64(test, after.second, 0);
}

static void t_london_switch_instants_match(ctest_t *test) {
    rules_zone_set zone = london_zone();
    rules_local_time loc;
    rules_local_time s_prev = {.hour = 0, .minute = 59, .offset_s = 0, .is_dst = 0};
    rules_local_time s_next = {.hour = 2, .minute = 0, .offset_s = 3600, .is_dst = 1};
    rules_local_time a_prev = {.hour = 1, .minute = 59, .offset_s = 3600, .is_dst = 1};
    rules_local_time a_next = {.hour = 1, .minute = 0, .offset_s = 0, .is_dst = 0};
    int64_t spring = date_utc(2024, 3, 31) + hms(1, 0, 0);
    int64_t autumn = date_utc(2024, 10, 27) + hms(1, 0, 0);
    CHECK(test, rules_utc_to_local(&zone, spring - 1, &loc));
    check_local_fields(test, &loc, &s_prev);
    CHECK(test, rules_utc_to_local(&zone, spring, &loc));
    check_local_fields(test, &loc, &s_next);
    CHECK(test, rules_utc_to_local(&zone, autumn - 1, &loc));
    check_local_fields(test, &loc, &a_prev);
    CHECK(test, rules_utc_to_local(&zone, autumn, &loc));
    check_local_fields(test, &loc, &a_next);
}

static void t_nonexistent_hour_is_reported(ctest_t *test) {
    rules_zone_set zone = sofia_zone();
    rules_local_time gap = {.year = 2026, .month = 3, .day = 29, .hour = 3, .minute = 30, .second = 0};
    rules_utc_match match;
    uint8_t kind = rules_local_to_utc(&zone, &gap, &match);
    CHECK_EQ_U64(test, kind, RULES_TIME_NONEXISTENT);
    CHECK_EQ_U64(test, match.kind, RULES_TIME_NONEXISTENT);
    CHECK_EQ_I64(test, match.utc, date_utc(2026, 3, 29) + hms(1, 30, 0));
    CHECK_EQ_I64(test, match.alt_utc, date_utc(2026, 3, 29) + hms(0, 30, 0));
    CHECK_EQ_I64(test, match.offset_s, 7200);
}

static void t_ambiguous_hour_returns_both_instants(ctest_t *test) {
    rules_zone_set zone = sofia_zone();
    rules_local_time overlap = {.year = 2026, .month = 10, .day = 25, .hour = 3, .minute = 30, .second = 0};
    rules_utc_match match;
    uint8_t kind = rules_local_to_utc(&zone, &overlap, &match);
    CHECK_EQ_U64(test, kind, RULES_TIME_AMBIGUOUS);
    CHECK_EQ_U64(test, match.kind, RULES_TIME_AMBIGUOUS);
    CHECK_EQ_I64(test, match.utc, date_utc(2026, 10, 25) + hms(0, 30, 0));
    CHECK_EQ_I64(test, match.alt_utc, date_utc(2026, 10, 25) + hms(1, 30, 0));
    CHECK_EQ_I64(test, match.offset_s, 10800);
}

static void t_unique_times_roundtrip_around_changes(ctest_t *test) {
    rules_zone_set zone = sofia_zone();
    rules_local_time before = {.year = 2026, .month = 3, .day = 29, .hour = 2, .minute = 59, .second = 59};
    rules_local_time after = {.year = 2026, .month = 3, .day = 29, .hour = 4, .minute = 0, .second = 0};
    rules_utc_match first;
    rules_utc_match second;
    CHECK_EQ_U64(test, rules_local_to_utc(&zone, &before, &first), RULES_TIME_UNIQUE);
    CHECK_EQ_U64(test, rules_local_to_utc(&zone, &after, &second), RULES_TIME_UNIQUE);
    CHECK_EQ_I64(test, second.utc - first.utc, 1);
}

static void t_southern_hemisphere_and_fixed_zone(ctest_t *test) {
    rules_zone_set south = south_zone();
    rules_zone_set fixed = {.std_offset_s = 3600, .dst_offset_s = 3600};
    CHECK_EQ_I64(test, rules_offset_s(&south, date_utc(2026, 1, 15)), 39600);
    CHECK_EQ_I64(test, rules_offset_s(&south, date_utc(2026, 7, 15)), 36000);
    CHECK_EQ_I64(test, rules_offset_s(&fixed, date_utc(2026, 7, 15)), 3600);
    CHECK_EQ_I64(test, rules_offset_s(&fixed, date_utc(2026, 1, 15)), 3600);
}

static void t_invalid_dates_and_zone_rules_refused(ctest_t *test) {
    rules_zone_set bad = {.std_offset_s = 7200, .dst_offset_s = 10800, .dst_start = {.month = 3}, .dst_end = {.month = 3}};
    rules_zone_set reserved = sofia_zone();
    rules_zone_set good = sofia_zone();
    rules_local_time feb29 = {.year = 2026, .month = 2, .day = 29, .hour = 12};
    rules_utc_match match;
    int32_t day_num = 0;
    reserved.dst_start.reserved[0] = 1;
    CHECK(test, !rules_zone_valid(&bad));
    CHECK(test, !rules_zone_valid(&reserved));
    CHECK(test, rules_zone_valid(&good));
    CHECK(test, !rules_day_from_ymd(2100, 2, 29, &day_num));
    CHECK(test, rules_day_from_ymd(2024, 2, 29, &day_num));
    CHECK_EQ_U64(test, rules_local_to_utc(&good, &feb29, &match), RULES_TIME_INVALID);
}

static void t_weekdays_and_epoch_bounds(ctest_t *test) {
    int32_t day_num = 0;
    int32_t year = 0;
    uint8_t month = 0;
    uint8_t day = 0;
    CHECK(test, rules_day_from_ymd(1970, 1, 1, &day_num));
    CHECK_EQ_I64(test, day_num, 0);
    CHECK_EQ_U64(test, rules_weekday(0), 3);
    CHECK(test, rules_day_from_ymd(2199, 12, 31, &day_num));
    CHECK_EQ_I64(test, day_num, 84005);
    CHECK(test, rules_ymd_from_day(84005, &year, &month, &day));
    CHECK_EQ_I64(test, year, 2199);
    CHECK_EQ_U64(test, month, 12);
    CHECK_EQ_U64(test, day, 31);
}

CTEST_SUITE("rules_time",
            {"spring_change_both_sides_sofia", t_spring_change_both_sides_sofia},
            {"autumn_change_both_sides_sofia", t_autumn_change_both_sides_sofia},
            {"london_switch_instants_match", t_london_switch_instants_match},
            {"nonexistent_hour_is_reported", t_nonexistent_hour_is_reported},
            {"ambiguous_hour_returns_both_instants", t_ambiguous_hour_returns_both_instants},
            {"unique_times_roundtrip_around_changes", t_unique_times_roundtrip_around_changes},
            {"southern_hemisphere_and_fixed_zone", t_southern_hemisphere_and_fixed_zone},
            {"invalid_dates_and_zone_rules_refused", t_invalid_dates_and_zone_rules_refused},
            {"weekdays_and_epoch_bounds", t_weekdays_and_epoch_bounds})
