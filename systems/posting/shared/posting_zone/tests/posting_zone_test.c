#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_zone/posting_zone.h"

enum { WALK_DAYS = 22280, FIRST_SWEPT_DAY = 19358, FIRST_SWEPT_YEAR = 2023, SWEPT_YEARS = 8, DAY_S = 86400, HOUR_S = 3600 };

typedef struct walked_day {
    uint16_t year;
    uint8_t month;
    uint8_t day;
    uint8_t weekday;
} walked_day;

static walked_day walked[WALK_DAYS];
static int64_t last_sunday_day[SWEPT_YEARS][13];

static const posting_zone_setting east = {7200, 10800, 3, 1, 10, 1, {0}};
static const posting_zone_setting west = {-18000, -14400, 3, 7, 11, 6, {0}};
static const posting_zone_setting south = {36000, 39600, 10, 16, 4, 16, {0}};
static const posting_zone_setting fixed = {19800, 19800, 0, 0, 0, 0, {0}};

static uint8_t posting_zone_walked_month_length(uint16_t year, uint8_t month) {
    static const uint8_t lengths[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month == 2 && year % 4 == 0 && (year % 100 != 0 || year % 400 == 0)) {
        return 29;
    }
    return lengths[month - 1];
}

static walked_day posting_zone_walked_after(walked_day today) {
    today.weekday = (uint8_t)((today.weekday + 1) % 7);
    if (today.day < posting_zone_walked_month_length(today.year, today.month)) {
        today.day++;
        return today;
    }
    today.day = 1;
    today.month = (uint8_t)(today.month == 12 ? 1 : today.month + 1);
    today.year = (uint16_t)(today.month == 1 ? today.year + 1 : today.year);
    return today;
}

static void posting_zone_walk_calendar(void) {
    walked_day today = {1970, 1, 1, 3};
    for (int64_t index = 0; index < WALK_DAYS; index++) {
        walked[index] = today;
        if (today.year >= FIRST_SWEPT_YEAR && today.weekday == 6) {
            last_sunday_day[today.year - FIRST_SWEPT_YEAR][today.month] = index;
        }
        today = posting_zone_walked_after(today);
    }
}

static int32_t posting_zone_walked_offset(const posting_zone_setting *zone, int64_t utc) {
    if (zone->dst_start_month == 0) {
        return zone->std_offset_s;
    }
    uint16_t year = walked[utc / DAY_S].year;
    const int64_t *sundays = last_sunday_day[year - FIRST_SWEPT_YEAR];
    int64_t starts = sundays[zone->dst_start_month] * DAY_S + (int64_t)zone->dst_start_hour_utc * HOUR_S;
    int64_t ends = sundays[zone->dst_end_month] * DAY_S + (int64_t)zone->dst_end_hour_utc * HOUR_S;
    int summer = starts < ends ? (utc >= starts && utc < ends) : (utc >= starts || utc < ends);
    return summer ? zone->dst_offset_s : zone->std_offset_s;
}

static int posting_zone_walked_matches(const posting_zone_setting *zone, int64_t utc) {
    int32_t offset = posting_zone_walked_offset(zone, utc);
    int64_t local = utc + offset;
    walked_day want = walked[local / DAY_S];
    post_local_date got = {0};
    if (posting_zone_offset_s(zone, utc) != offset || !posting_zone_local_date(zone, utc, &got)) {
        return 0;
    }
    return got.year == want.year && got.month == want.month && got.day == want.day && got.weekday == want.weekday &&
           got.hour == (local % DAY_S) / HOUR_S && got.minute == (local % HOUR_S) / 60 && got.reserved == 0;
}

static void posting_zone_sweep_zone(ctest_t *test, const posting_zone_setting *zone) {
    int64_t hours = 0;
    int64_t wrong = 0;
    posting_zone_walk_calendar();
    for (int64_t utc = (int64_t)FIRST_SWEPT_DAY * DAY_S + DAY_S; utc < (int64_t)(WALK_DAYS - 2) * DAY_S; utc += HOUR_S) {
        hours++;
        wrong += posting_zone_walked_matches(zone, utc) ? 0 : 1;
        wrong += posting_zone_walked_matches(zone, utc - 1) ? 0 : 1;
    }
    CHECK_EQ_I64(test, hours, 70056);
    CHECK_EQ_I64(test, wrong, 0);
}

static void t_every_hour_of_eight_years_east_of_utc(ctest_t *test) {
    posting_zone_sweep_zone(test, &east);
}

static void t_every_hour_of_eight_years_west_of_utc(ctest_t *test) {
    posting_zone_sweep_zone(test, &west);
}

static void t_every_hour_of_eight_years_with_summer_over_new_year(ctest_t *test) {
    posting_zone_sweep_zone(test, &south);
}

static void t_every_hour_of_eight_years_without_summer_time(ctest_t *test) {
    posting_zone_sweep_zone(test, &fixed);
}

static void t_offset_changes_at_both_switch_instants(ctest_t *test) {
    CHECK_EQ_I64(test, posting_zone_offset_s(&east, 1774746000 - 1), 7200);
    CHECK_EQ_I64(test, posting_zone_offset_s(&east, 1774746000), 10800);
    CHECK_EQ_I64(test, posting_zone_offset_s(&east, 1792890000 - 1), 10800);
    CHECK_EQ_I64(test, posting_zone_offset_s(&east, 1792890000), 7200);
    CHECK_EQ_I64(test, posting_zone_offset_s(&west, 1774767600 - 1), -18000);
    CHECK_EQ_I64(test, posting_zone_offset_s(&west, 1774767600), -14400);
    CHECK_EQ_I64(test, posting_zone_offset_s(&west, 1795932000), -18000);
    CHECK_EQ_I64(test, posting_zone_offset_s(&south, 1777219200), 36000);
    CHECK_EQ_I64(test, posting_zone_offset_s(&south, 1792944000), 39600);
    CHECK(test, posting_zone_is_dst(&east, 1774746000));
    CHECK(test, !posting_zone_is_dst(&fixed, 1774746000));
}

static void posting_zone_check_date(ctest_t *test, const posting_zone_setting *zone, int64_t utc, post_local_date want) {
    post_local_date got = {0};
    CHECK(test, posting_zone_local_date(zone, utc, &got));
    CHECK_EQ_MEM(test, &got, sizeof got, &want, sizeof want);
}

static void t_limits_of_the_supported_years(ctest_t *test) {
    post_local_date got = {0};
    posting_zone_check_date(test, NULL, 0, (post_local_date){1970, 1, 1, 0, 0, 3, 0});
    posting_zone_check_date(test, NULL, 7258118399, (post_local_date){2199, 12, 31, 23, 59, 1, 0});
    posting_zone_check_date(test, &east, 0, (post_local_date){1970, 1, 1, 2, 0, 3, 0});
    CHECK(test, !posting_zone_local_date(NULL, -1, &got));
    CHECK(test, !posting_zone_local_date(NULL, 7258118400, &got));
    CHECK(test, !posting_zone_local_date(&east, 7258118399, &got));
    CHECK(test, !posting_zone_local_date(&west, 0, &got));
    CHECK(test, !posting_zone_local_date(NULL, 0, NULL));
}

static void t_limits_of_the_time_type(ctest_t *test) {
    post_local_date got = {0};
    CHECK(test, !posting_zone_local_date(&east, INT64_MAX, &got));
    CHECK(test, !posting_zone_local_date(&west, INT64_MIN, &got));
    CHECK(test, !posting_zone_local_date(NULL, INT64_MIN, &got));
    CHECK_EQ_I64(test, posting_zone_offset_s(&east, INT64_MIN), 7200);
    CHECK_EQ_I64(test, posting_zone_offset_s(&east, INT64_MAX), 7200);
    CHECK_EQ_I64(test, posting_zone_offset_s(&south, INT64_MIN), 39600);
}

static void t_a_setting_that_is_not_valid_counts_as_utc(ctest_t *test) {
    static const posting_zone_setting bad[] = {
        {64801, 64801, 0, 0, 0, 0, {0}},   {0, -64801, 3, 1, 10, 1, {0}}, {0, 3600, 0, 0, 0, 0, {0}},
        {3600, 3600, 0, 1, 0, 0, {0}},     {3600, 3600, 0, 0, 0, 1, {0}}, {0, 3600, 13, 1, 10, 1, {0}},
        {0, 3600, 3, 24, 10, 1, {0}},      {0, 3600, 3, 1, 3, 1, {0}},    {0, 3600, 3, 1, 0, 0, {0}},
        {3600, 3600, 0, 0, 0, 0, {0, 0, 0, 1}}};
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        CHECK(test, !posting_zone_valid(&bad[index]));
        CHECK_EQ_I64(test, posting_zone_offset_s(&bad[index], 1774746000), 0);
        CHECK(test, !posting_zone_is_dst(&bad[index], 1774746000));
    }
    CHECK(test, !posting_zone_valid(NULL));
    CHECK(test, posting_zone_valid(&(posting_zone_setting){64800, -64800, 12, 23, 1, 0, {0}}));
}

static void t_calendar_days_months_and_week_days(ctest_t *test) {
    int32_t year = 0;
    uint8_t month = 0;
    uint8_t day = 0;
    posting_zone_civil_from_day(84005, &year, &month, &day);
    CHECK(test, year == 2199 && month == 12 && day == 31);
    CHECK_EQ_I64(test, posting_zone_day_from_civil(2199, 12, 31), 84005);
    CHECK_EQ_U64(test, posting_zone_month_days(2000, 2), 29);
    CHECK_EQ_U64(test, posting_zone_month_days(2100, 2), 28);
    CHECK_EQ_U64(test, posting_zone_month_days(2026, 0), 31);
    CHECK_EQ_U64(test, posting_zone_month_days(2026, 13), 31);
    CHECK_EQ_U64(test, posting_zone_weekday(0), 3);
    CHECK_EQ_U64(test, posting_zone_weekday(-4), 6);
    CHECK_EQ_I64(test, posting_zone_floor_div(-1, 86400), -1);
    CHECK_EQ_I64(test, posting_zone_floor_div(86400, 86400), 1);
}

CTEST_SUITE("posting_zone",
            {"every_hour_of_eight_years_east_of_utc", t_every_hour_of_eight_years_east_of_utc},
            {"every_hour_of_eight_years_west_of_utc", t_every_hour_of_eight_years_west_of_utc},
            {"every_hour_of_eight_years_with_summer_over_new_year", t_every_hour_of_eight_years_with_summer_over_new_year},
            {"every_hour_of_eight_years_without_summer_time", t_every_hour_of_eight_years_without_summer_time},
            {"offset_changes_at_both_switch_instants", t_offset_changes_at_both_switch_instants},
            {"limits_of_the_supported_years", t_limits_of_the_supported_years},
            {"limits_of_the_time_type", t_limits_of_the_time_type},
            {"a_setting_that_is_not_valid_counts_as_utc", t_a_setting_that_is_not_valid_counts_as_utc},
            {"calendar_days_months_and_week_days", t_calendar_days_months_and_week_days})
