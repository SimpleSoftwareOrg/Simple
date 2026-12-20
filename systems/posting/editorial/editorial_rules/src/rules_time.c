#include "systems/posting/editorial/editorial_rules/src/rules_internal.h"

enum {
    SECONDS_PER_MINUTE = 60,
    SECONDS_PER_HOUR = 3600,
    SECONDS_PER_DAY = 86400,
    DAYS_PER_WEEK = 7,
    EPOCH_SUNDAY_OFFSET = 4,
    EPOCH_MONDAY_OFFSET = 3,
    DAYS_TO_EPOCH = 719468,
    DAYS_PER_ERA = 146097,
    DAYS_PER_YEAR = 365,
    DAYS_PER_FOUR_YEARS = 1460,
    DAYS_PER_CENTURY = 36524,
    LAST_DAY_OF_ERA = 146096,
    MONTHS_PER_YEAR = 12,
    FEBRUARY = 2,
    MARCH = 3,
    LEAP_FEBRUARY_DAYS = 29,
    MONTH_CYCLE_DAYS = 153,
    MONTH_CYCLE_COUNT = 5,
    MONTH_CYCLE_ROUND = 2,
    LAST_HOUR = 23,
    LAST_MINUTE = 59,
    LAST_SECOND = 59
};

static const int64_t MAX_SUPPORTED_UTC = ((int64_t)RULES_LAST_DAY + 1) * SECONDS_PER_DAY - 1;

bool rules_all_zero(const uint8_t *bytes, size_t count) {
    for (size_t index = 0; index < count; index++) {
        if (bytes[index] != 0) {
            return false;
        }
    }
    return true;
}

uint8_t rules_to_u8(int64_t value) {
    uint64_t safe = value < 0 ? 0u : (value > UINT8_MAX ? (uint64_t)UINT8_MAX : (uint64_t)value);
    return safe & UINT8_MAX;
}

uint16_t rules_to_u16(int64_t value) {
    uint64_t safe = value < 0 ? 0u : (value > UINT16_MAX ? (uint64_t)UINT16_MAX : (uint64_t)value);
    return safe & UINT16_MAX;
}

int32_t rules_to_i32(int64_t value) {
    int64_t safe = value < INT32_MIN ? INT32_MIN : (value > INT32_MAX ? INT32_MAX : value);
    uint32_t mag = 0;
    int32_t answer = 0;
    if (safe == INT32_MIN) {
        return INT32_MIN;
    }
    mag = (safe >= 0 ? (uint64_t)safe : (uint64_t)(-safe)) & UINT32_MAX;
    answer = (int32_t)mag;
    return safe >= 0 ? answer : -answer;
}

uint8_t rules_size_to_u8(size_t value) {
    size_t safe = value > UINT8_MAX ? (size_t)UINT8_MAX : value;
    return safe & UINT8_MAX;
}

uint32_t rules_size_to_u32(size_t value) {
    size_t safe = value > UINT32_MAX ? (size_t)UINT32_MAX : value;
    return safe & UINT32_MAX;
}

int64_t rules_floor_div(int64_t numerator, int64_t denominator) {
    int64_t quotient = numerator / denominator;
    int64_t remainder = numerator % denominator;
    if (remainder != 0 && (remainder < 0) != (denominator < 0)) {
        return quotient - 1;
    }
    return quotient;
}

bool rules_add_i64_checked(int64_t left, int64_t right, int64_t *answer) {
    if (right > 0 && left > INT64_MAX - right) {
        return false;
    }
    if (right < 0 && left < INT64_MIN - right) {
        return false;
    }
    *answer = left + right;
    return true;
}

bool rules_sub_i64_checked(int64_t left, int64_t right, int64_t *answer) {
    if (right < 0 && left > INT64_MAX + right) {
        return false;
    }
    if (right > 0 && left < INT64_MIN + right) {
        return false;
    }
    *answer = left - right;
    return true;
}

static bool is_leap_year(int32_t year) {
    if (year % 400 == 0) {
        return true;
    }
    if (year % 100 == 0) {
        return false;
    }
    return (year % 4) == 0;
}

static uint8_t month_days(int32_t year, uint8_t month) {
    static const uint8_t lengths[MONTHS_PER_YEAR] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month == FEBRUARY && is_leap_year(year)) {
        return LEAP_FEBRUARY_DAYS;
    }
    return lengths[month - 1u];
}

static int32_t day_from_civil(int32_t year, uint8_t month, uint8_t day) {
    int32_t adj_year = month <= FEBRUARY ? year - 1 : year;
    int32_t era = adj_year / 400;
    int32_t year_of_era = adj_year - era * 400;
    int32_t shifted = month > FEBRUARY ? (int32_t)month - MARCH : (int32_t)month + 9;
    int32_t day_of_year = (MONTH_CYCLE_DAYS * shifted + MONTH_CYCLE_ROUND) / MONTH_CYCLE_COUNT + (int32_t)day - 1;
    int32_t day_of_era = year_of_era * DAYS_PER_YEAR + year_of_era / 4 - year_of_era / 100 + day_of_year;
    return era * DAYS_PER_ERA + day_of_era - DAYS_TO_EPOCH;
}

static void civil_from_day(int32_t local_day, int32_t *year, uint8_t *month, uint8_t *day) {
    int32_t zero_day = local_day + DAYS_TO_EPOCH;
    int32_t era = zero_day / DAYS_PER_ERA;
    int32_t day_of_era = zero_day - era * DAYS_PER_ERA;
    int32_t year_of_era = (day_of_era - day_of_era / DAYS_PER_FOUR_YEARS + day_of_era / DAYS_PER_CENTURY -
                           day_of_era / LAST_DAY_OF_ERA) / DAYS_PER_YEAR;
    int32_t day_of_year = day_of_era - (DAYS_PER_YEAR * year_of_era + year_of_era / 4 - year_of_era / 100);
    int32_t shifted = (MONTH_CYCLE_COUNT * day_of_year + MONTH_CYCLE_ROUND) / MONTH_CYCLE_DAYS;
    int32_t civil_day = day_of_year - (MONTH_CYCLE_DAYS * shifted + MONTH_CYCLE_ROUND) / MONTH_CYCLE_COUNT + 1;
    int32_t civil_month = shifted < 10 ? shifted + MARCH : shifted - 9;
    *day = rules_to_u8(civil_day);
    *month = rules_to_u8(civil_month);
    *year = year_of_era + era * 400 + (civil_month <= FEBRUARY ? 1 : 0);
}

static bool offset_in_range(int32_t offset_s) {
    return offset_s >= -RULES_OFFSET_LIMIT_S && offset_s <= RULES_OFFSET_LIMIT_S;
}

static bool switch_rule_valid(const rules_dst_switch *rule) {
    if (rule->month < 1 || rule->month > MONTHS_PER_YEAR || rule->hour_utc > LAST_HOUR) {
        return false;
    }
    return rules_all_zero(rule->reserved, sizeof rule->reserved);
}

static bool fixed_zone_valid(const rules_zone_set *zone) {
    if (zone->std_offset_s != zone->dst_offset_s) {
        return false;
    }
    if (zone->dst_start.hour_utc != 0 || zone->dst_end.hour_utc != 0) {
        return false;
    }
    return rules_all_zero(zone->dst_start.reserved, sizeof zone->dst_start.reserved) &&
           rules_all_zero(zone->dst_end.reserved, sizeof zone->dst_end.reserved);
}

bool rules_zone_valid(const rules_zone_set *zone) {
    if (zone == NULL || !offset_in_range(zone->std_offset_s) || !offset_in_range(zone->dst_offset_s)) {
        return false;
    }
    if (zone->dst_start.month == 0 && zone->dst_end.month == 0) {
        return fixed_zone_valid(zone);
    }
    if (!switch_rule_valid(&zone->dst_start) || !switch_rule_valid(&zone->dst_end)) {
        return false;
    }
    return zone->dst_start.month != zone->dst_end.month;
}

bool rules_day_from_ymd(int32_t year, uint8_t month, uint8_t day, int32_t *out_day) {
    if (out_day == NULL || year < RULES_FIRST_YEAR || year > RULES_LAST_YEAR) {
        return false;
    }
    if (month < 1 || month > MONTHS_PER_YEAR || day < 1 || day > month_days(year, month)) {
        return false;
    }
    *out_day = day_from_civil(year, month, day);
    return true;
}

bool rules_ymd_from_day(int32_t local_day, int32_t *year, uint8_t *month, uint8_t *day) {
    if (year == NULL || month == NULL || day == NULL) {
        return false;
    }
    if (local_day < RULES_FIRST_DAY || local_day > RULES_LAST_DAY) {
        return false;
    }
    civil_from_day(local_day, year, month, day);
    return true;
}

uint8_t rules_weekday(int32_t local_day) {
    int64_t shifted = (int64_t)local_day + EPOCH_MONDAY_OFFSET;
    int64_t rem = shifted % DAYS_PER_WEEK;
    if (rem < 0) {
        rem += DAYS_PER_WEEK;
    }
    return rules_to_u8(rem);
}

static int64_t last_sunday_utc(int32_t year, const rules_dst_switch *rule) {
    uint8_t last_date = month_days(year, rule->month);
    int32_t last_day = day_from_civil(year, rule->month, last_date);
    int32_t sunday_offset = (last_day + EPOCH_SUNDAY_OFFSET) % DAYS_PER_WEEK;
    int32_t sunday_day = last_day - sunday_offset;
    return (int64_t)sunday_day * SECONDS_PER_DAY + (int64_t)rule->hour_utc * SECONDS_PER_HOUR;
}

bool rules_is_dst_at(const rules_zone_set *zone, int64_t utc) {
    int64_t clamped = utc < 0 ? 0 : (utc > MAX_SUPPORTED_UTC ? MAX_SUPPORTED_UTC : utc);
    int32_t year = 0;
    uint8_t month = 0;
    uint8_t day = 0;
    int64_t start_utc = 0;
    int64_t end_utc = 0;
    if (zone->std_offset_s == zone->dst_offset_s || zone->dst_start.month == 0) {
        return false;
    }
    civil_from_day(rules_to_i32(clamped / SECONDS_PER_DAY), &year, &month, &day);
    start_utc = last_sunday_utc(year, &zone->dst_start);
    end_utc = last_sunday_utc(year, &zone->dst_end);
    if (start_utc < end_utc) {
        return clamped >= start_utc && clamped < end_utc;
    }
    return clamped >= start_utc || clamped < end_utc;
}

int32_t rules_offset_s(const rules_zone_set *zone, int64_t utc) {
    if (zone == NULL || !rules_zone_valid(zone)) {
        return 0;
    }
    return rules_is_dst_at(zone, utc) ? zone->dst_offset_s : zone->std_offset_s;
}

int32_t rules_local_day(const rules_zone_set *zone, int64_t utc) {
    int32_t offset = rules_offset_s(zone, utc);
    int64_t shifted = 0;
    if (!rules_add_i64_checked(utc, offset, &shifted)) {
        return utc < 0 ? RULES_FIRST_DAY : RULES_LAST_DAY;
    }
    return rules_to_i32(rules_floor_div(shifted, SECONDS_PER_DAY));
}

static void fill_local_time(int64_t local_sec, int32_t offset, bool is_dst, rules_local_time *answer) {
    int32_t local_day = rules_to_i32(rules_floor_div(local_sec, SECONDS_PER_DAY));
    int64_t sec_of_day = local_sec - (int64_t)local_day * SECONDS_PER_DAY;
    int32_t year = 0;
    civil_from_day(local_day, &year, &answer->month, &answer->day);
    answer->local_day = local_day;
    answer->offset_s = offset;
    answer->year = rules_to_u16(year);
    answer->hour = rules_to_u8(sec_of_day / SECONDS_PER_HOUR);
    answer->minute = rules_to_u8((sec_of_day % SECONDS_PER_HOUR) / SECONDS_PER_MINUTE);
    answer->second = rules_to_u8(sec_of_day % SECONDS_PER_MINUTE);
    answer->weekday = rules_weekday(local_day);
    answer->is_dst = is_dst ? 1u : 0u;
    answer->reserved[0] = 0;
    answer->reserved[1] = 0;
    answer->reserved[2] = 0;
}

bool rules_utc_to_local(const rules_zone_set *zone, int64_t utc, rules_local_time *answer) {
    bool is_dst = false;
    int32_t offset = 0;
    int64_t local_sec = 0;
    int64_t local_day = 0;
    if (zone == NULL || answer == NULL || !rules_zone_valid(zone)) {
        return false;
    }
    is_dst = rules_is_dst_at(zone, utc);
    offset = is_dst ? zone->dst_offset_s : zone->std_offset_s;
    if (!rules_add_i64_checked(utc, offset, &local_sec)) {
        return false;
    }
    local_day = rules_floor_div(local_sec, SECONDS_PER_DAY);
    if (local_day < RULES_FIRST_DAY || local_day > RULES_LAST_DAY) {
        return false;
    }
    fill_local_time(local_sec, offset, is_dst, answer);
    return true;
}

static bool local_fields_valid(const rules_local_time *local, int32_t *out_day) {
    if (local == NULL || local->hour > LAST_HOUR || local->minute > LAST_MINUTE || local->second > LAST_SECOND) {
        return false;
    }
    return rules_day_from_ymd((int32_t)local->year, local->month, local->day, out_day);
}

static void set_utc_match(rules_utc_match *answer, int64_t utc, int64_t alt_utc, int32_t offset_s) {
    answer->utc = utc;
    answer->alt_utc = alt_utc;
    answer->offset_s = offset_s;
    answer->reserved[0] = 0;
    answer->reserved[1] = 0;
    answer->reserved[2] = 0;
}

static uint8_t resolve_overlap(const rules_zone_set *zone, int64_t cand_std, int64_t cand_dst, rules_utc_match *answer) {
    bool dst_first = cand_dst < cand_std;
    int64_t first_utc = dst_first ? cand_dst : cand_std;
    int64_t second_utc = dst_first ? cand_std : cand_dst;
    int32_t first_off = dst_first ? zone->dst_offset_s : zone->std_offset_s;
    set_utc_match(answer, first_utc, second_utc, first_off);
    return RULES_TIME_AMBIGUOUS;
}

static uint8_t resolve_dst_match(const rules_zone_set *zone, int64_t wall, rules_utc_match *answer) {
    int64_t cand_std = wall - zone->std_offset_s;
    int64_t cand_dst = wall - zone->dst_offset_s;
    bool std_ok = !rules_is_dst_at(zone, cand_std);
    bool dst_ok = rules_is_dst_at(zone, cand_dst);
    if (std_ok && !dst_ok) {
        set_utc_match(answer, cand_std, cand_std, zone->std_offset_s);
        return RULES_TIME_UNIQUE;
    }
    if (!std_ok && dst_ok) {
        set_utc_match(answer, cand_dst, cand_dst, zone->dst_offset_s);
        return RULES_TIME_UNIQUE;
    }
    if (std_ok && dst_ok) {
        return resolve_overlap(zone, cand_std, cand_dst, answer);
    }
    set_utc_match(answer, cand_std, cand_dst, zone->std_offset_s);
    return RULES_TIME_NONEXISTENT;
}

uint8_t rules_local_to_utc(const rules_zone_set *zone, const rules_local_time *local, rules_utc_match *answer) {
    int32_t local_day = 0;
    int64_t wall = 0;
    if (answer == NULL) {
        return RULES_TIME_INVALID;
    }
    set_utc_match(answer, 0, 0, 0);
    answer->kind = RULES_TIME_INVALID;
    if (zone == NULL || !rules_zone_valid(zone) || !local_fields_valid(local, &local_day)) {
        return RULES_TIME_INVALID;
    }
    wall = (int64_t)local_day * SECONDS_PER_DAY + (int64_t)local->hour * SECONDS_PER_HOUR +
           (int64_t)local->minute * SECONDS_PER_MINUTE + (int64_t)local->second;
    answer->kind = zone->std_offset_s == zone->dst_offset_s ? RULES_TIME_UNIQUE : resolve_dst_match(zone, wall, answer);
    if (zone->std_offset_s == zone->dst_offset_s) {
        set_utc_match(answer, wall - zone->std_offset_s, wall - zone->std_offset_s, zone->std_offset_s);
    }
    return answer->kind;
}
