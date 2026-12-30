#include <string.h>

#include "lib/base/core/units.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/posting/channels/gbp_common/gbp_common.h"

enum {
    GBP_FIRST_YEAR = 1970,
    GBP_LAST_YEAR = 2199,
    GBP_CLOCK_DIGITS = 2,
    GBP_OFFSET_HOURS_MAX = 14,
    GBP_OFFSET_HOURS_AT = 1,
    GBP_OFFSET_COLON_AT = GBP_OFFSET_HOURS_AT + GBP_CLOCK_DIGITS,
    GBP_OFFSET_MINUTES_AT = GBP_OFFSET_COLON_AT + 1,
    GBP_OFFSET_BYTES = GBP_OFFSET_MINUTES_AT + GBP_CLOCK_DIGITS
};

bool gbp_utc_valid(int64_t utc_s) {
    return utc_s > 0 && utc_s < GBP_UTC_MAX;
}

bool gbp_offset_valid(int32_t offset_s) {
    return offset_s >= GBP_UTC_OFFSET_MIN_S && offset_s <= GBP_UTC_OFFSET_MAX_S;
}

static uint8_t narrow_u8(int64_t value) {
    uint8_t result = 0; if (value < 0 || value > UINT8_MAX) return 0;
    memcpy(&result, &value, sizeof result); return result;
}

static int32_t narrow_i32(int64_t value) {
    int32_t result = 0; if (value < INT32_MIN || value > INT32_MAX) return 0;
    memcpy(&result, &value, sizeof result); return result;
}

static void civil_from_days(int64_t days, gbp_civil *civil) {
    eutime_date date = eutime_date_of_day(narrow_i32(days));
    civil->year = date.year;
    civil->month = narrow_u8(date.month);
    civil->day = narrow_u8(date.day);
}

static void store_civil_time(int64_t sec_of_day, gbp_civil *civil) {
    civil->hours = narrow_u8(sec_of_day / CORE_SECONDS_PER_HOUR); civil->minutes = narrow_u8((sec_of_day % CORE_SECONDS_PER_HOUR) / CORE_SECONDS_PER_MINUTE);
    civil->seconds = narrow_u8(sec_of_day % CORE_SECONDS_PER_MINUTE);
    memset(civil->reserved, 0, sizeof civil->reserved);
}

bool gbp_utc_to_civil(int64_t utc_s, int32_t offset_s, gbp_civil *out) {
    int64_t local_s; int64_t days;
    int64_t sec_of_day; if (out == NULL || !gbp_utc_valid(utc_s) || !gbp_offset_valid(offset_s)) return false;
    local_s = utc_s + (int64_t)offset_s; days = local_s / CORE_SECONDS_PER_DAY;
    sec_of_day = local_s % CORE_SECONDS_PER_DAY;
    if (sec_of_day < 0) {
        days -= 1; sec_of_day += CORE_SECONDS_PER_DAY;
    }
    civil_from_days(days, out); store_civil_time(sec_of_day, out);
    return true;
}

static bool parse_digits(const char *ptr, size_t count, uint32_t *out) {
    uint32_t value = 0;
    for (size_t idx = 0; idx < count; idx++) {
        unsigned char ch_val = (unsigned char)ptr[idx]; if (ch_val < '0' || ch_val > '9') return false;
        value = value * CORE_DECIMAL_BASE + (uint32_t)(ch_val - '0');
    }
    *out = value;
    return true;
}

static bool stamp_ok(const eutime_stamp *stamp) {
    if (stamp->date.year < GBP_FIRST_YEAR || stamp->date.year > GBP_LAST_YEAR) return false;
    return stamp->hour < CORE_HOURS_PER_DAY && stamp->minute < CORE_MINUTES_PER_HOUR && stamp->second < CORE_SECONDS_PER_MINUTE;
}

static bool parse_offset_hm(core_str_t tail, int32_t *out_offset) {
    uint32_t hours = 0; uint32_t minutes = 0;
    int32_t total;
    if (!parse_digits(tail.ptr + GBP_OFFSET_HOURS_AT, GBP_CLOCK_DIGITS, &hours)) return false;
    if (!parse_digits(tail.ptr + GBP_OFFSET_MINUTES_AT, GBP_CLOCK_DIGITS, &minutes)) return false;
    if (hours > GBP_OFFSET_HOURS_MAX || minutes >= CORE_MINUTES_PER_HOUR) return false;
    total = narrow_i32((int64_t)hours * CORE_SECONDS_PER_HOUR + (int64_t)minutes * CORE_SECONDS_PER_MINUTE);
    if (tail.ptr[0] == '-') total = -total; if (!gbp_offset_valid(total)) return false;
    *out_offset = total;
    return true;
}

static bool parse_zone_offset(core_str_t tail, int32_t *out_offset) {
    if (tail.len == 1 && tail.ptr[0] == 'Z') {
        *out_offset = 0;
        return true;
    }
    if (tail.len != GBP_OFFSET_BYTES || tail.ptr[GBP_OFFSET_COLON_AT] != ':') return false; if (tail.ptr[0] != '+' && tail.ptr[0] != '-') return false;
    return parse_offset_hm(tail, out_offset);
}

static bool skip_fraction(core_str_t text, size_t *pos) {
    size_t start; if (*pos >= text.len || text.ptr[*pos] != '.') return true;
    *pos += 1;
    start = *pos;
    while (*pos < text.len) {
        unsigned char ch_val = (unsigned char)text.ptr[*pos]; if (ch_val < '0' || ch_val > '9') break;
        *pos += 1;
    }
    return *pos > start;
}

bool gbp_parse_rfc3339_utc(core_str_t text, int64_t *out_utc) {
    eutime_stamp stamp; size_t pos = EUTIME_STAMP_TEXT_BYTES;
    int32_t offset = 0; int32_t days;
    int64_t utc_s;
    if (out_utc == NULL || !eutime_stamp_read(text, &stamp) || text.ptr[EUTIME_DAY_TEXT_BYTES] != 'T') return false;
    if (!stamp_ok(&stamp) || !eutime_day_of_date(stamp.date, &days) || !skip_fraction(text, &pos)) return false;
    if (!parse_zone_offset((core_str_t){text.ptr + pos, text.len - pos}, &offset)) return false;
    utc_s = (int64_t)days * CORE_SECONDS_PER_DAY + (int64_t)stamp.hour * CORE_SECONDS_PER_HOUR +
            (int64_t)stamp.minute * CORE_SECONDS_PER_MINUTE + (int64_t)stamp.second - (int64_t)offset;
    if (!gbp_utc_valid(utc_s)) return false;
    *out_utc = utc_s;
    return true;
}
