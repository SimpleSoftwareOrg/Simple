#include <string.h>

#include "systems/posting/channels/gbp/gbp_common.h"

enum {
    GBP_SECONDS_PER_DAY = 86400,
    GBP_SECONDS_PER_HOUR = 3600,
    GBP_SECONDS_PER_MIN = 60,
    GBP_CIVIL_YEAR_BASE = 400,
    GBP_DAYS_PER_400Y = 146097,
    GBP_EPOCH_SHIFT_DAYS = 719468,
    GBP_RFC3339_BASE_LEN = 19,
    GBP_RFC3339_OFFSET_LEN = 6
};

bool gbp_utc_valid(int64_t utc_s) {
    return utc_s > 0 && utc_s < GBP_UTC_MAX;
}

bool gbp_offset_valid(int32_t offset_s) {
    return offset_s >= GBP_UTC_OFFSET_MIN_S && offset_s <= GBP_UTC_OFFSET_MAX_S;
}

static bool is_leap_year(int64_t year) {
    return (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
}

static uint32_t days_in_month(int64_t year, uint32_t month) {
    static const uint32_t table[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month < 1 || month > 12) return 0;
    if (month == 2 && is_leap_year(year)) return 29;
    return table[month - 1];
}

static uint8_t narrow_u8(int64_t value) {
    uint8_t result = 0;
    if (value < 0 || value > 255) return 0;
    memcpy(&result, &value, sizeof result);
    return result;
}

static int32_t narrow_i32(int64_t value) {
    int32_t result = 0;
    if (value < INT32_MIN || value > INT32_MAX) return 0;
    memcpy(&result, &value, sizeof result);
    return result;
}

static void civil_from_days(int64_t days, gbp_civil *civil) {
    int64_t shifted = days + GBP_EPOCH_SHIFT_DAYS;
    int64_t era = (shifted >= 0 ? shifted : shifted - (GBP_DAYS_PER_400Y - 1)) / GBP_DAYS_PER_400Y;
    int64_t doe = shifted - era * GBP_DAYS_PER_400Y;
    int64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    int64_t year = yoe + era * GBP_CIVIL_YEAR_BASE;
    int64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    int64_t mp_val = (5 * doy + 2) / 153;
    int64_t day = doy - (153 * mp_val + 2) / 5 + 1;
    int64_t month = mp_val + (mp_val < 10 ? 3 : -9);
    civil->year = narrow_i32(year + (month <= 2 ? 1 : 0));
    civil->month = narrow_u8(month);
    civil->day = narrow_u8(day);
}

static void store_civil_time(int64_t sec_of_day, gbp_civil *civil) {
    civil->hours = narrow_u8(sec_of_day / GBP_SECONDS_PER_HOUR);
    civil->minutes = narrow_u8((sec_of_day % GBP_SECONDS_PER_HOUR) / GBP_SECONDS_PER_MIN);
    civil->seconds = narrow_u8(sec_of_day % GBP_SECONDS_PER_MIN);
    civil->reserved[0] = 0;
    civil->reserved[1] = 0;
    civil->reserved[2] = 0;
}

bool gbp_utc_to_civil(int64_t utc_s, int32_t offset_s, gbp_civil *out) {
    int64_t local_s;
    int64_t days;
    int64_t sec_of_day;
    if (out == NULL || !gbp_utc_valid(utc_s) || !gbp_offset_valid(offset_s)) return false;
    local_s = utc_s + (int64_t)offset_s;
    days = local_s / GBP_SECONDS_PER_DAY;
    sec_of_day = local_s % GBP_SECONDS_PER_DAY;
    if (sec_of_day < 0) {
        days -= 1;
        sec_of_day += GBP_SECONDS_PER_DAY;
    }
    civil_from_days(days, out);
    store_civil_time(sec_of_day, out);
    return true;
}

static bool parse_digits(const char *ptr, size_t count, uint32_t *out) {
    uint32_t value = 0;
    for (size_t idx = 0; idx < count; idx++) {
        unsigned char ch_val = (unsigned char)ptr[idx];
        if (ch_val < '0' || ch_val > '9') return false;
        value = value * 10u + (uint32_t)(ch_val - '0');
    }
    *out = value;
    return true;
}

static int64_t days_from_civil(int64_t year, uint32_t month, uint32_t day) {
    int64_t adj_year = year - (month <= 2 ? 1 : 0);
    int64_t era = (adj_year >= 0 ? adj_year : adj_year - 399) / GBP_CIVIL_YEAR_BASE;
    int64_t yoe = adj_year - era * GBP_CIVIL_YEAR_BASE;
    int64_t adj_mon = (int64_t)month + (month > 2 ? -3 : 9);
    int64_t doy = (153 * adj_mon + 2) / 5 + (int64_t)day - 1;
    int64_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * GBP_DAYS_PER_400Y + doe - GBP_EPOCH_SHIFT_DAYS;
}

static bool valid_dt_seps(core_str_t text) {
    if (text.len < GBP_RFC3339_BASE_LEN) return false;
    if (text.ptr[4] != '-' || text.ptr[7] != '-' || text.ptr[10] != 'T') return false;
    return text.ptr[13] == ':' && text.ptr[16] == ':';
}

static bool parse_date_part(const char *ptr, gbp_civil *civil) {
    uint32_t year = 0;
    uint32_t month = 0;
    uint32_t day = 0;
    if (!parse_digits(ptr, 4, &year) || !parse_digits(ptr + 5, 2, &month)) return false;
    if (!parse_digits(ptr + 8, 2, &day)) return false;
    if (year < 1970 || year > 2199 || month < 1 || month > 12) return false;
    if (day < 1 || day > days_in_month(year, month)) return false;
    civil->year = narrow_i32((int64_t)year);
    civil->month = narrow_u8((int64_t)month);
    civil->day = narrow_u8((int64_t)day);
    return true;
}

static bool parse_time_part(const char *ptr, gbp_civil *civil) {
    uint32_t hours = 0;
    uint32_t minutes = 0;
    uint32_t seconds = 0;
    if (!parse_digits(ptr + 11, 2, &hours) || !parse_digits(ptr + 14, 2, &minutes)) return false;
    if (!parse_digits(ptr + 17, 2, &seconds)) return false;
    if (hours > 23 || minutes > 59 || seconds > 59) return false;
    civil->hours = narrow_u8((int64_t)hours);
    civil->minutes = narrow_u8((int64_t)minutes);
    civil->seconds = narrow_u8((int64_t)seconds);
    return true;
}

static bool parse_offset_hm(core_str_t tail, int32_t *out_offset) {
    uint32_t hours = 0;
    uint32_t minutes = 0;
    int32_t total;
    if (!parse_digits(tail.ptr + 1, 2, &hours) || !parse_digits(tail.ptr + 4, 2, &minutes)) return false;
    if (hours > 14 || minutes > 59) return false;
    total = narrow_i32((int64_t)hours * GBP_SECONDS_PER_HOUR + (int64_t)minutes * GBP_SECONDS_PER_MIN);
    if (tail.ptr[0] == '-') total = -total;
    if (!gbp_offset_valid(total)) return false;
    *out_offset = total;
    return true;
}

static bool parse_zone_offset(core_str_t tail, int32_t *out_offset) {
    if (tail.len == 1 && tail.ptr[0] == 'Z') {
        *out_offset = 0;
        return true;
    }
    if (tail.len != GBP_RFC3339_OFFSET_LEN || tail.ptr[3] != ':') return false;
    if (tail.ptr[0] != '+' && tail.ptr[0] != '-') return false;
    return parse_offset_hm(tail, out_offset);
}

static bool skip_fraction(core_str_t text, size_t *pos) {
    size_t start;
    if (*pos >= text.len || text.ptr[*pos] != '.') return true;
    *pos += 1;
    start = *pos;
    while (*pos < text.len) {
        unsigned char ch_val = (unsigned char)text.ptr[*pos];
        if (ch_val < '0' || ch_val > '9') break;
        *pos += 1;
    }
    return *pos > start;
}

bool gbp_parse_rfc3339_utc(core_str_t text, int64_t *out_utc) {
    gbp_civil civil;
    size_t pos = GBP_RFC3339_BASE_LEN;
    int32_t offset = 0;
    int64_t days;
    int64_t utc_s;
    if (out_utc == NULL || text.ptr == NULL || !valid_dt_seps(text)) return false;
    if (!parse_date_part(text.ptr, &civil) || !parse_time_part(text.ptr, &civil)) return false;
    if (!skip_fraction(text, &pos)) return false;
    if (!parse_zone_offset((core_str_t){text.ptr + pos, text.len - pos}, &offset)) return false;
    days = days_from_civil(civil.year, civil.month, civil.day);
    utc_s = days * GBP_SECONDS_PER_DAY + (int64_t)civil.hours * GBP_SECONDS_PER_HOUR +
            (int64_t)civil.minutes * GBP_SECONDS_PER_MIN + (int64_t)civil.seconds - (int64_t)offset;
    if (!gbp_utc_valid(utc_s)) return false;
    *out_utc = utc_s;
    return true;
}
