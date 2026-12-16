#include "ctest/ctest.h"
#include "systems/venue/staff/worktime/tests/worktime_kit.h"

static const char *const k_holidays_2026[] = {
    "2026-01-01", "2026-03-03", "2026-04-10", "2026-04-11", "2026-04-12", "2026-04-13",
    "2026-05-01", "2026-05-06", "2026-05-24", "2026-05-25", "2026-09-06", "2026-09-07",
    "2026-09-22", "2026-12-24", "2026-12-25", "2026-12-26", "2026-12-28",
};

static const char *const k_holidays_2027[] = {
    "2027-01-01", "2027-03-03", "2027-04-30", "2027-05-01", "2027-05-02", "2027-05-03",
    "2027-05-04", "2027-05-06", "2027-05-24", "2027-09-06", "2027-09-22", "2027-12-24",
    "2027-12-25", "2027-12-26", "2027-12-27", "2027-12-28",
};

typedef struct holiday_list {
    const char *const *days;
    size_t count;
} holiday_list;

static bool listed(const holiday_list *list, int32_t day) {
    size_t index;
    for (index = 0; index < list->count; index++) {
        if (worktime_kit_day(list->days[index]) == day) return true;
    }
    return false;
}

static size_t holidays_in(const char *first, const char *last, const holiday_list *list, size_t *disagree) {
    int32_t day;
    size_t found = 0;
    *disagree = 0;
    for (day = worktime_kit_day(first); day <= worktime_kit_day(last); day++) {
        bool holiday = worktime_public_holiday(day);
        if (holiday) found++;
        if (holiday != listed(list, day)) (*disagree)++;
    }
    return found;
}

static void t_the_2026_holidays_are_the_published_ones(ctest_t *test) {
    size_t disagree = 1;
    holiday_list list = {k_holidays_2026, sizeof k_holidays_2026 / sizeof k_holidays_2026[0]};
    CHECK_EQ_U64(test, holidays_in("2026-01-01", "2026-12-31", &list, &disagree), list.count);
    CHECK_EQ_U64(test, disagree, 0);
}

static void t_the_2027_holidays_are_the_published_ones(ctest_t *test) {
    size_t disagree = 1;
    holiday_list list = {k_holidays_2027, sizeof k_holidays_2027 / sizeof k_holidays_2027[0]};
    CHECK_EQ_U64(test, holidays_in("2027-01-01", "2027-12-31", &list, &disagree), list.count);
    CHECK_EQ_U64(test, disagree, 0);
}

static void t_a_holiday_on_a_weekend_moves_to_the_next_free_working_day(ctest_t *test) {
    CHECK(test, worktime_public_holiday(worktime_kit_day("2026-05-25")));
    CHECK(test, worktime_public_holiday(worktime_kit_day("2026-12-28")));
    CHECK(test, !worktime_public_holiday(worktime_kit_day("2026-12-27")));
    CHECK(test, worktime_public_holiday(worktime_kit_day("2027-05-04")));
    CHECK(test, !worktime_public_holiday(worktime_kit_day("2027-05-05")));
    CHECK(test, worktime_public_holiday(worktime_kit_day("2027-12-27")));
    CHECK(test, worktime_public_holiday(worktime_kit_day("2027-12-28")));
    CHECK(test, !worktime_public_holiday(worktime_kit_day("2027-12-29")));
    CHECK(test, !worktime_public_holiday(5));
}

static worktime_minutes minutes_of(int64_t start_utc, int64_t end_utc, uint8_t break_minutes, bool *ready) {
    worktime_minutes minutes;
    *ready = worktime_shift_minutes(start_utc, end_utc, break_minutes, &minutes);
    return minutes;
}

static void t_a_night_shift_across_midnight_converts_its_night_hours(ctest_t *test) {
    bool ready = false;
    worktime_minutes minutes = minutes_of(worktime_kit_at("2026-11-06", 1320), worktime_kit_at("2026-11-07", 360), 30, &ready);
    CHECK(test, ready);
    CHECK_EQ_I64(test, minutes.worked, 450);
    CHECK_EQ_I64(test, minutes.night, 450);
    CHECK_EQ_I64(test, minutes.converted, 514);
    CHECK_EQ_I64(test, minutes.reserved, 0);
}

static void t_the_autumn_clock_change_makes_the_night_nine_hours(ctest_t *test) {
    bool ready = false;
    worktime_minutes minutes = minutes_of(worktime_kit_at("2026-10-24", 1320), worktime_kit_at("2026-10-25", 360), 30, &ready);
    CHECK(test, ready);
    CHECK_EQ_I64(test, minutes.worked, 510);
    CHECK_EQ_I64(test, minutes.night, 510);
    CHECK_EQ_I64(test, minutes.converted, 583);
}

static void t_the_spring_clock_change_makes_the_night_seven_hours(ctest_t *test) {
    bool ready = false;
    worktime_minutes minutes = minutes_of(worktime_kit_at("2027-03-27", 1320), worktime_kit_at("2027-03-28", 360), 30, &ready);
    CHECK(test, ready);
    CHECK_EQ_I64(test, minutes.worked, 390);
    CHECK_EQ_I64(test, minutes.night, 390);
    CHECK_EQ_I64(test, minutes.converted, 446);
}

static void t_the_break_is_deducted_only_after_six_hours(ctest_t *test) {
    bool ready = false;
    worktime_minutes six = minutes_of(worktime_kit_at("2026-11-06", 720), worktime_kit_at("2026-11-06", 1080), 30, &ready);
    worktime_minutes longer = minutes_of(worktime_kit_at("2026-11-06", 720), worktime_kit_at("2026-11-06", 1081), 30, &ready);
    CHECK(test, ready);
    CHECK_EQ_I64(test, six.worked, 360);
    CHECK_EQ_I64(test, six.night, 0);
    CHECK_EQ_I64(test, longer.worked, 331);
    CHECK_EQ_I64(test, longer.converted, 331);
}

static void t_conversion_starts_at_240_night_minutes(ctest_t *test) {
    bool ready = false;
    worktime_minutes short_night = minutes_of(worktime_kit_at("2026-11-07", 121), worktime_kit_at("2026-11-07", 360), 0, &ready);
    worktime_minutes long_night = minutes_of(worktime_kit_at("2026-11-07", 120), worktime_kit_at("2026-11-07", 360), 0, &ready);
    CHECK(test, ready);
    CHECK_EQ_I64(test, short_night.night, 239);
    CHECK_EQ_I64(test, short_night.converted, 239);
    CHECK_EQ_I64(test, long_night.night, 240);
    CHECK_EQ_I64(test, long_night.converted, 274);
}

static void t_a_shift_over_a_day_or_backwards_has_no_minutes(ctest_t *test) {
    bool ready = true;
    int64_t start = worktime_kit_at("2026-11-06", 1200);
    minutes_of(start, start + WORKTIME_KIT_DAY_S + 60, 0, &ready);
    CHECK(test, !ready);
    minutes_of(start, start - 60, 0, &ready);
    CHECK(test, !ready);
    minutes_of(start, start + 3600, STAFF_BREAK_MAX + 1, &ready);
    CHECK(test, !ready);
    minutes_of(start, start + WORKTIME_KIT_DAY_S, 0, &ready);
    CHECK(test, ready);
}

static void t_every_length_up_to_a_day_is_its_whole_minutes(ctest_t *test) {
    int64_t start = worktime_kit_at("2026-11-06", 0);
    int64_t wrong = 0;
    for (int64_t seconds = 1; seconds <= WORKTIME_KIT_DAY_S; seconds++) {
        bool ready = false;
        worktime_minutes minutes = minutes_of(start, start + seconds, 0, &ready);
        int64_t night = seconds < 21600 ? seconds : 21600;
        if (seconds > 79200) night += seconds - 79200;
        if (!ready || minutes.worked != seconds / 60 || minutes.night != night / 60) wrong++;
    }
    CHECK_EQ_I64(test, wrong, 0);
}

static void t_a_reader_without_a_place_to_write_is_refused(ctest_t *test) {
    worktime_range range = {0, 0};
    CHECK(test, !worktime_shift_minutes(0, 60, 0, NULL));
    CHECK_EQ_I64(test, worktime_norm_minutes(NULL, worktime_kit_day("2026-11-01"), worktime_kit_day("2026-11-30")), 0);
    CHECK(test, !worktime_period(NULL, worktime_kit_day("2026-11-02"), &range));
}

static void t_the_norm_counts_working_days_without_holidays(ctest_t *test) {
    staff_contract contract = worktime_kit_summarised("2026-10-15", "2026-11-01");
    CHECK_EQ_I64(test, worktime_norm_minutes(&contract, worktime_kit_day("2026-11-01"), worktime_kit_day("2026-11-30")), 21 * 240);
    CHECK_EQ_I64(test, worktime_norm_minutes(&contract, worktime_kit_day("2026-12-01"), worktime_kit_day("2026-12-31")), 20 * 240);
}

static void t_the_norm_of_a_contract_starting_mid_period_counts_from_its_start(ctest_t *test) {
    staff_contract contract = worktime_kit_summarised("2026-11-16", "2026-11-01");
    CHECK_EQ_I64(test, worktime_norm_minutes(&contract, worktime_kit_day("2026-11-01"), worktime_kit_day("2026-11-30")), 11 * 240);
    contract.end_day = worktime_kit_day("2026-11-20");
    CHECK_EQ_I64(test, worktime_norm_minutes(&contract, worktime_kit_day("2026-11-01"), worktime_kit_day("2026-11-30")), 5 * 240);
}

static void t_a_reference_period_follows_every_reference_months(ctest_t *test) {
    staff_contract contract = worktime_kit_summarised("2026-10-15", "2026-11-01");
    worktime_range range = {0, 0};
    CHECK(test, worktime_period(&contract, worktime_kit_day("2026-11-17"), &range));
    CHECK_EQ_I64(test, range.from_day, worktime_kit_day("2026-11-01"));
    CHECK_EQ_I64(test, range.to_day, worktime_kit_day("2026-11-30"));
    contract.reference_months = 3;
    CHECK(test, worktime_period(&contract, worktime_kit_day("2027-02-10"), &range));
    CHECK_EQ_I64(test, range.from_day, worktime_kit_day("2027-02-01"));
    CHECK_EQ_I64(test, range.to_day, worktime_kit_day("2027-04-30"));
}

static void t_without_summarised_time_the_period_is_the_week(ctest_t *test) {
    staff_contract contract = worktime_kit_contract("2026-10-15");
    staff_contract later = worktime_kit_summarised("2026-10-15", "2026-11-01");
    worktime_range range = {0, 0};
    CHECK(test, worktime_period(&contract, worktime_kit_day("2026-12-31"), &range));
    CHECK_EQ_I64(test, range.from_day, worktime_kit_day("2026-12-28"));
    CHECK_EQ_I64(test, range.to_day, worktime_kit_day("2027-01-03"));
    CHECK(test, worktime_period(&later, worktime_kit_day("2026-10-20"), &range));
    CHECK_EQ_I64(test, range.from_day, worktime_kit_day("2026-10-19"));
    CHECK_EQ_I64(test, range.to_day, worktime_kit_day("2026-10-25"));
}

CTEST_SUITE("worktime",
    {"the_2026_holidays_are_the_published_ones", t_the_2026_holidays_are_the_published_ones},
    {"the_2027_holidays_are_the_published_ones", t_the_2027_holidays_are_the_published_ones},
    {"a_holiday_on_a_weekend_moves_to_the_next_free_working_day",
     t_a_holiday_on_a_weekend_moves_to_the_next_free_working_day},
    {"a_night_shift_across_midnight_converts_its_night_hours",
     t_a_night_shift_across_midnight_converts_its_night_hours},
    {"the_autumn_clock_change_makes_the_night_nine_hours", t_the_autumn_clock_change_makes_the_night_nine_hours},
    {"the_spring_clock_change_makes_the_night_seven_hours", t_the_spring_clock_change_makes_the_night_seven_hours},
    {"the_break_is_deducted_only_after_six_hours", t_the_break_is_deducted_only_after_six_hours},
    {"conversion_starts_at_240_night_minutes", t_conversion_starts_at_240_night_minutes},
    {"a_shift_over_a_day_or_backwards_has_no_minutes", t_a_shift_over_a_day_or_backwards_has_no_minutes},
    {"every_length_up_to_a_day_is_its_whole_minutes", t_every_length_up_to_a_day_is_its_whole_minutes},
    {"a_reader_without_a_place_to_write_is_refused", t_a_reader_without_a_place_to_write_is_refused},
    {"the_norm_counts_working_days_without_holidays", t_the_norm_counts_working_days_without_holidays},
    {"the_norm_of_a_contract_starting_mid_period_counts_from_its_start",
     t_the_norm_of_a_contract_starting_mid_period_counts_from_its_start},
    {"a_reference_period_follows_every_reference_months", t_a_reference_period_follows_every_reference_months},
    {"without_summarised_time_the_period_is_the_week", t_without_summarised_time_the_period_is_the_week})
