#include "lib/base/core/narrow.h"
#include "lib/base/core/parse.h"
#include "lib/base/core/units.h"
#include "lib/fmt/eutime/eutime.h"

enum {
    SECONDS_PER_DAY = 86400,
    SUMMER_SHIFT_S = 3600,
    TRANSITION_UTC_S = 3600,
    FIRST_YEAR = 1970,
    LAST_YEAR = 2199,
    FIRST_DAY = 0,
    LAST_DAY = 84005,
    BASE_LIMIT_S = 64800,
    DAYS_FROM_YEAR_ZERO_TO_1970 = 719468,
    DAYS_PER_ERA = 146097,
    EPOCH_WEEKDAY_FROM_SUNDAY = 4,
    DAYS_PER_WEEK = 7,
    EPOCH_WEEKDAY_FROM_MONDAY = 3,
    FIRST_DAY_OF_2000 = 10957,
    LAST_DAY_OF_2099 = 47481,
    FIRST_MONTH_YEAR = 2000,
    LAST_MONTH_YEAR = 2099,
    MONTH_TEXT_BYTES = 7,
    FEBRUARY = 2,
    MARCH = 3,
    OCTOBER = 10,
    MONTHS_PER_YEAR = 12,
    MONTHS_FROM_MARCH_TO_DECEMBER = MONTHS_PER_YEAR - FEBRUARY,
    MARCH_BASED_JANUARY = MONTHS_PER_YEAR - MARCH,
    DAYS_IN_LONG_MONTH = 31,
    DAYS_IN_LEAP_FEBRUARY = 29,
    YEARS_PER_LEAP_CYCLE = 4,
    YEARS_PER_CENTURY = 100,
    YEARS_PER_ERA = 400,
    DAYS_PER_COMMON_YEAR = 365,
    DAYS_PER_FOUR_COMMON_YEARS = YEARS_PER_LEAP_CYCLE * DAYS_PER_COMMON_YEAR,
    DAYS_PER_COMMON_CENTURY = 36524,
    LAST_DAY_OF_ERA = DAYS_PER_ERA - 1,
    DAYS_PER_MONTH_CYCLE = 153,
    MONTHS_PER_CYCLE = 5,
    MONTH_CYCLE_ROUNDING = 2,
    DECIMAL_BASE = 10,
    YEAR_DIGITS = 4,
    MONTH_DIGITS = 2,
    DAY_DIGITS = 2,
    MONTH_DASH_AT = YEAR_DIGITS,
    MONTH_AT = MONTH_DASH_AT + 1,
    DAY_DASH_AT = MONTH_AT + MONTH_DIGITS,
    DAY_AT = DAY_DASH_AT + 1,
    CLOCK_DIGITS = 2,
    CLOCK_MINUTE_COLON_AT = CLOCK_DIGITS,
    CLOCK_MINUTE_AT = CLOCK_MINUTE_COLON_AT + 1,
    CLOCK_SECOND_COLON_AT = CLOCK_MINUTE_AT + CLOCK_DIGITS,
    CLOCK_SECOND_AT = CLOCK_SECOND_COLON_AT + 1,
    HOUR_AT = EUTIME_DAY_TEXT_BYTES + 1,
    MINUTE_COLON_AT = HOUR_AT + CLOCK_DIGITS,
    MINUTE_AT = MINUTE_COLON_AT + 1,
    SECOND_COLON_AT = MINUTE_AT + CLOCK_DIGITS,
    SECOND_AT = SECOND_COLON_AT + 1,
    ZONE_HOUR_AT = 1,
    ZONE_COLON_AT = ZONE_HOUR_AT + CLOCK_DIGITS,
    ZONE_BYTES = ZONE_COLON_AT + CLOCK_DIGITS,
    ZONE_WITH_COLON_BYTES = ZONE_BYTES + 1,
    LAST_WRITTEN_YEAR = 9999,
    FIRST_DAY_OF_YEAR_1 = -719162,
    LAST_DAY_OF_YEAR_9999 = 2932896
};

static const int64_t LAST_UTC = ((int64_t)LAST_DAY + 1) * SECONDS_PER_DAY - 1;

static int64_t floor_div(int64_t a, int64_t b) {
    int64_t q = a / b;
    return (a % b != 0 && a < 0) ? q - 1 : q;
}

static int64_t clamp_utc(int64_t utc) {
    if (utc < 0) {
        return 0;
    }
    return utc > LAST_UTC ? LAST_UTC : utc;
}

static int32_t clamp_day(int32_t day) {
    if (day < FIRST_DAY) {
        return FIRST_DAY;
    }
    return day > LAST_DAY ? LAST_DAY : day;
}

static int32_t clamp_base(int32_t base) {
    if (base < -BASE_LIMIT_S) {
        return -BASE_LIMIT_S;
    }
    return base > BASE_LIMIT_S ? BASE_LIMIT_S : base;
}

static int32_t day_from_civil(eutime_date c) {
    int32_t y = c.month <= FEBRUARY ? c.year - 1 : c.year;
    int32_t era = y / YEARS_PER_ERA;
    int32_t year_of_era = y - era * YEARS_PER_ERA;
    int32_t shifted_month = c.month > FEBRUARY ? c.month - MARCH : c.month + MARCH_BASED_JANUARY;
    int32_t day_of_year = (DAYS_PER_MONTH_CYCLE * shifted_month + MONTH_CYCLE_ROUNDING) / MONTHS_PER_CYCLE + c.day - 1;
    int32_t day_of_era =
        year_of_era * DAYS_PER_COMMON_YEAR + year_of_era / YEARS_PER_LEAP_CYCLE - year_of_era / YEARS_PER_CENTURY + day_of_year;
    return era * DAYS_PER_ERA + day_of_era - DAYS_FROM_YEAR_ZERO_TO_1970;
}

static eutime_date civil_from_day(int32_t day) {
    int32_t z = day + DAYS_FROM_YEAR_ZERO_TO_1970;
    int32_t era = z / DAYS_PER_ERA;
    int32_t doe = z - era * DAYS_PER_ERA;
    int32_t yoe = (doe - doe / DAYS_PER_FOUR_COMMON_YEARS + doe / DAYS_PER_COMMON_CENTURY - doe / LAST_DAY_OF_ERA) / DAYS_PER_COMMON_YEAR;
    int32_t doy = doe - (DAYS_PER_COMMON_YEAR * yoe + yoe / YEARS_PER_LEAP_CYCLE - yoe / YEARS_PER_CENTURY);
    int32_t mp = (MONTHS_PER_CYCLE * doy + MONTH_CYCLE_ROUNDING) / DAYS_PER_MONTH_CYCLE;
    eutime_date c;
    c.day = doy - (DAYS_PER_MONTH_CYCLE * mp + MONTH_CYCLE_ROUNDING) / MONTHS_PER_CYCLE + 1;
    c.month = mp < MONTHS_FROM_MARCH_TO_DECEMBER ? mp + MARCH : mp - MARCH_BASED_JANUARY;
    c.year = yoe + era * YEARS_PER_ERA + (c.month <= FEBRUARY ? 1 : 0);
    return c;
}

static int64_t last_sunday_transition_utc(int32_t year, int32_t month) {
    eutime_date last = {year, month, DAYS_IN_LONG_MONTH};
    int32_t day = day_from_civil(last);
    int32_t weekday = (day + EPOCH_WEEKDAY_FROM_SUNDAY) % DAYS_PER_WEEK;
    return (int64_t)(day - weekday) * SECONDS_PER_DAY + TRANSITION_UTC_S;
}

static bool summer_in_force(int64_t utc) {
    int64_t at = clamp_utc(utc);
    int32_t year = civil_from_day(core_clamp_i32(at / SECONDS_PER_DAY)).year;
    return at >= last_sunday_transition_utc(year, MARCH) && at < last_sunday_transition_utc(year, OCTOBER);
}

int32_t eutime_offset_s(int64_t utc, int32_t base_offset_s) {
    int32_t base = clamp_base(base_offset_s);
    return summer_in_force(utc) ? base + SUMMER_SHIFT_S : base;
}

static int64_t local_seconds(int64_t utc, int32_t base_offset_s) {
    int64_t at = clamp_utc(utc);
    return at + eutime_offset_s(at, base_offset_s);
}

int32_t eutime_local_day(int64_t utc, int32_t base_offset_s) {
    return core_clamp_i32(floor_div(local_seconds(utc, base_offset_s), SECONDS_PER_DAY));
}

int32_t eutime_night(int64_t utc, int32_t base_offset_s) {
    int64_t shifted = local_seconds(utc, base_offset_s) - EUTIME_NIGHT_STARTS_AT_S;
    return core_clamp_i32(floor_div(shifted, SECONDS_PER_DAY));
}

int64_t eutime_night_start_utc(int32_t night, int32_t base_offset_s) {
    return eutime_local_to_utc(night, EUTIME_NIGHT_STARTS_AT_S, base_offset_s);
}

int64_t eutime_local_to_utc(int32_t day, int32_t second_of_day, int32_t base_offset_s) {
    int32_t base = clamp_base(base_offset_s);
    int64_t wall = (int64_t)clamp_day(day) * SECONDS_PER_DAY + second_of_day;
    int64_t as_summer = wall - base - SUMMER_SHIFT_S;
    return summer_in_force(as_summer) ? as_summer : wall - base;
}

static bool is_leap(int32_t year) {
    return (year % YEARS_PER_LEAP_CYCLE == 0 && year % YEARS_PER_CENTURY != 0) || year % YEARS_PER_ERA == 0;
}

int32_t eutime_days_in_month(int32_t year, int32_t month) {
    static const int32_t lengths[MONTHS_PER_YEAR] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month < 1 || month > MONTHS_PER_YEAR) {
        return 0;
    }
    return month == FEBRUARY && is_leap(year) ? DAYS_IN_LEAP_FEBRUARY : lengths[month - 1];
}

static bool read_digits(const char *p, size_t n, int32_t *value) {
    int32_t v = 0;
    size_t i;
    for (i = 0; i < n; i++) {
        unsigned char symbol = (unsigned char)p[i];
        if (!core_ascii_digit(symbol)) {
            return false;
        }
        v = v * DECIMAL_BASE + (symbol - '0');
    }
    *value = v;
    return true;
}

static bool read_civil(const char *p, eutime_date *c) {
    if (p[MONTH_DASH_AT] != '-' || p[DAY_DASH_AT] != '-') {
        return false;
    }
    return read_digits(p, YEAR_DIGITS, &c->year) && read_digits(p + MONTH_AT, MONTH_DIGITS, &c->month) &&
           read_digits(p + DAY_AT, DAY_DIGITS, &c->day);
}

static bool is_date(eutime_date c) {
    return c.day >= 1 && c.day <= eutime_days_in_month(c.year, c.month);
}

static bool civil_supported(eutime_date c) {
    return c.year >= FIRST_YEAR && c.year <= LAST_YEAR && is_date(c);
}

eutime_date eutime_date_of_day(int32_t day) {
    if (day < FIRST_DAY_OF_YEAR_1) {
        return civil_from_day(FIRST_DAY_OF_YEAR_1);
    }
    return civil_from_day(day > LAST_DAY_OF_YEAR_9999 ? LAST_DAY_OF_YEAR_9999 : day);
}

bool eutime_day_of_date(eutime_date date, int32_t *day) {
    if (day == NULL || date.year < 1 || date.year > LAST_WRITTEN_YEAR || !is_date(date)) {
        return false;
    }
    *day = day_from_civil(date);
    return true;
}

bool eutime_stamp_read(core_str_t text, eutime_stamp *stamp) {
    if (stamp == NULL || text.ptr == NULL || text.len < EUTIME_STAMP_TEXT_BYTES) {
        return false;
    }
    if (text.ptr[MINUTE_COLON_AT] != ':' || text.ptr[SECOND_COLON_AT] != ':' || !read_civil(text.ptr, &stamp->date)) {
        return false;
    }
    return read_digits(text.ptr + HOUR_AT, CLOCK_DIGITS, &stamp->hour) && read_digits(text.ptr + MINUTE_AT, CLOCK_DIGITS, &stamp->minute) &&
           read_digits(text.ptr + SECOND_AT, CLOCK_DIGITS, &stamp->second);
}

static bool read_zone_offset(core_str_t zone, int32_t *offset_s) {
    size_t minute_at = zone.len == ZONE_BYTES ? ZONE_COLON_AT : ZONE_COLON_AT + 1;
    int32_t hour;
    int32_t minute;
    if (zone.len != ZONE_BYTES && (zone.len != ZONE_WITH_COLON_BYTES || zone.ptr[ZONE_COLON_AT] != ':')) {
        return false;
    }
    if (!read_digits(zone.ptr + ZONE_HOUR_AT, CLOCK_DIGITS, &hour) || !read_digits(zone.ptr + minute_at, CLOCK_DIGITS, &minute)) {
        return false;
    }
    if (hour >= CORE_HOURS_PER_DAY || minute >= CORE_MINUTES_PER_HOUR) {
        return false;
    }
    *offset_s = hour * CORE_SECONDS_PER_HOUR + minute * CORE_SECONDS_PER_MINUTE;
    return true;
}

static bool read_zone(core_str_t zone, int32_t *east_s) {
    int32_t offset_s;
    if (zone.len == 1 && zone.ptr[0] == 'Z') {
        *east_s = 0;
        return true;
    }
    if (zone.len == 0 || (zone.ptr[0] != '+' && zone.ptr[0] != '-') || !read_zone_offset(zone, &offset_s)) {
        return false;
    }
    *east_s = zone.ptr[0] == '-' ? -offset_s : offset_s;
    return true;
}

static bool is_clock(const eutime_stamp *stamp) {
    return stamp->hour < CORE_HOURS_PER_DAY && stamp->minute < CORE_MINUTES_PER_HOUR && stamp->second < CORE_SECONDS_PER_MINUTE;
}

bool eutime_day_second_read(core_str_t text, int32_t *day, int32_t *second_of_day) {
    eutime_stamp stamp;
    if (day == NULL || second_of_day == NULL || !eutime_stamp_read(text, &stamp) || !civil_supported(stamp.date) || !is_clock(&stamp)) {
        return false;
    }
    *day = day_from_civil(stamp.date);
    *second_of_day = stamp.hour * CORE_SECONDS_PER_HOUR + stamp.minute * CORE_SECONDS_PER_MINUTE + stamp.second;
    return true;
}

bool eutime_utc_read(core_str_t text, int64_t *utc) {
    int32_t day;
    int32_t second_of_day;
    int32_t east_s;
    if (utc == NULL || !eutime_day_second_read(text, &day, &second_of_day) || text.ptr[EUTIME_DAY_TEXT_BYTES] != 'T') {
        return false;
    }
    if (!read_zone((core_str_t){text.ptr + EUTIME_STAMP_TEXT_BYTES, text.len - EUTIME_STAMP_TEXT_BYTES}, &east_s)) {
        return false;
    }
    *utc = (int64_t)day * SECONDS_PER_DAY + second_of_day - east_s;
    return true;
}

bool eutime_day_from_text(core_str_t text, int32_t *day) {
    eutime_date c;
    if (day == NULL || text.ptr == NULL || text.len != EUTIME_DAY_TEXT_BYTES) {
        return false;
    }
    if (!read_civil(text.ptr, &c) || !civil_supported(c)) {
        return false;
    }
    *day = day_from_civil(c);
    return true;
}

static void write_digits(char *out, size_t n, int32_t value) {
    int32_t v = value;
    size_t i;
    for (i = n; i > 0; i--) {
        out[i - 1] = '0' + v % DECIMAL_BASE;
        v /= DECIMAL_BASE;
    }
}

size_t eutime_day_to_text(int32_t day, char *out, size_t cap) {
    eutime_date c;
    if (out == NULL || cap < EUTIME_DAY_TEXT_BYTES || day < FIRST_DAY || day > LAST_DAY) {
        return 0;
    }
    c = civil_from_day(day);
    write_digits(out, YEAR_DIGITS, c.year);
    out[MONTH_DASH_AT] = '-';
    write_digits(out + MONTH_AT, MONTH_DIGITS, c.month);
    out[DAY_DASH_AT] = '-';
    write_digits(out + DAY_AT, DAY_DIGITS, c.day);
    return EUTIME_DAY_TEXT_BYTES;
}

size_t eutime_clock_to_text(int32_t second_of_day, char *out, size_t cap) {
    if (out == NULL || cap < EUTIME_CLOCK_TEXT_BYTES || second_of_day < 0 || second_of_day >= SECONDS_PER_DAY) {
        return 0;
    }
    write_digits(out, CLOCK_DIGITS, second_of_day / CORE_SECONDS_PER_HOUR);
    out[CLOCK_MINUTE_COLON_AT] = ':';
    write_digits(out + CLOCK_MINUTE_AT, CLOCK_DIGITS, second_of_day / CORE_SECONDS_PER_MINUTE % CORE_MINUTES_PER_HOUR);
    out[CLOCK_SECOND_COLON_AT] = ':';
    write_digits(out + CLOCK_SECOND_AT, CLOCK_DIGITS, second_of_day % CORE_SECONDS_PER_MINUTE);
    return EUTIME_CLOCK_TEXT_BYTES;
}

static bool in_2000_to_2099(int32_t day) {
    return day >= FIRST_DAY_OF_2000 && day <= LAST_DAY_OF_2099;
}

int32_t eutime_month_first(int32_t day) {
    if (!in_2000_to_2099(day)) {
        return 0;
    }
    return day - civil_from_day(day).day + 1;
}

int32_t eutime_month_days(int32_t month_first) {
    eutime_date date;
    if (!in_2000_to_2099(month_first)) {
        return 0;
    }
    date = civil_from_day(month_first);
    return eutime_days_in_month(date.year, date.month);
}

int32_t eutime_month_next(int32_t month_first) {
    int32_t first = eutime_month_first(month_first);
    if (first == 0) {
        return 0;
    }
    return first + eutime_month_days(first);
}

int32_t eutime_weekday(int32_t day) {
    if (!in_2000_to_2099(day)) {
        return 0;
    }
    return (day + EPOCH_WEEKDAY_FROM_MONDAY) % DAYS_PER_WEEK;
}

int32_t eutime_week_monday(int32_t day) {
    if (!in_2000_to_2099(day)) {
        return 0;
    }
    return day - eutime_weekday(day);
}

static bool month_supported(const eutime_date *month) {
    return month->year >= FIRST_MONTH_YEAR && month->year <= LAST_MONTH_YEAR && month->month >= 1 &&
           month->month <= MONTHS_PER_YEAR;
}

bool eutime_month_from_text(core_str_t text, int32_t *month_first) {
    eutime_date month = {0, 0, 1};
    if (month_first == NULL || text.ptr == NULL || text.len != MONTH_TEXT_BYTES || text.ptr[MONTH_DASH_AT] != '-') {
        return false;
    }
    if (!read_digits(text.ptr, YEAR_DIGITS, &month.year) || !read_digits(text.ptr + MONTH_AT, MONTH_DIGITS, &month.month)) {
        return false;
    }
    if (!month_supported(&month)) {
        return false;
    }
    *month_first = day_from_civil(month);
    return true;
}

size_t eutime_month_to_text(int32_t month_first, char *out, size_t cap) {
    eutime_date month;
    if (out == NULL || cap < MONTH_TEXT_BYTES || !in_2000_to_2099(month_first)) {
        return 0;
    }
    month = civil_from_day(month_first);
    write_digits(out, YEAR_DIGITS, month.year);
    out[MONTH_DASH_AT] = '-';
    write_digits(out + MONTH_AT, MONTH_DIGITS, month.month);
    return MONTH_TEXT_BYTES;
}
