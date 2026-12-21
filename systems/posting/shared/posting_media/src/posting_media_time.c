#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/shared/posting_media/posting_media.h"

enum {
    ISO_BASE_BYTES = 19,
    ISO_OFFSET_SHORT = 5,
    ISO_OFFSET_LONG = 6,
    ISO_YEAR_MIN = 1970,
    ISO_YEAR_MAX = 2199,
    SECONDS_PER_MINUTE = 60,
    SECONDS_PER_HOUR = 3600,
    SECONDS_PER_DAY = 86400
};

static bool parse_digits(const char *ptr, size_t count, uint32_t *out) {
    uint32_t total = 0;
    for (size_t pos = 0; pos < count; pos++) {
        unsigned char byte = (unsigned char)ptr[pos];
        if (byte < '0' || byte > '9') return false;
        total = total * 10u + (uint32_t)(byte - '0');
    }
    *out = total;
    return true;
}

static bool is_leap_year(uint32_t year) {
    return (year % 4u == 0u && year % 100u != 0u) || (year % 400u == 0u);
}

static uint32_t days_in_month(uint32_t year, uint32_t month) {
    static const uint8_t month_days[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month < 1u || month > 12u) return 0u;
    if (month == 2u && is_leap_year(year)) return 29u;
    return month_days[month - 1u];
}

static int64_t days_from_civil(uint32_t year, uint32_t month, uint32_t day) {
    int64_t adj_year = (int64_t)year - (month <= 2u ? 1 : 0);
    int64_t era = (adj_year >= 0 ? adj_year : adj_year - 399) / 400;
    int64_t year_of_era = adj_year - era * 400;
    int64_t adj_month = (int64_t)month + (month > 2u ? -3 : 9);
    int64_t day_of_year = (153 * adj_month + 2) / 5 + (int64_t)day - 1;
    int64_t day_of_era = year_of_era * 365 + year_of_era / 4 - year_of_era / 100 + day_of_year;
    return era * 146097 + day_of_era - 719468;
}

static bool parse_offset_parts(core_str_t tail, uint32_t *hours, uint32_t *mins) {
    size_t min_pos = tail.len == ISO_OFFSET_LONG ? 4 : 3;
    if (tail.len != ISO_OFFSET_SHORT && tail.len != ISO_OFFSET_LONG) return false;
    if (tail.len == ISO_OFFSET_LONG && tail.ptr[3] != ':') return false;
    if (!parse_digits(tail.ptr + 1, 2, hours) || !parse_digits(tail.ptr + min_pos, 2, mins)) return false;
    return *hours <= 23u && *mins <= 59u;
}

static bool parse_offset(core_str_t tail, int64_t *offset_s) {
    uint32_t hours = 0;
    uint32_t mins = 0;
    int64_t sign = 1;
    if (tail.len == 1 && tail.ptr[0] == 'Z') { *offset_s = 0; return true; }
    if (tail.len == 0) return false;
    if (tail.ptr[0] == '-') sign = -1;
    else if (tail.ptr[0] != '+') return false;
    if (!parse_offset_parts(tail, &hours, &mins)) return false;
    *offset_s = sign * ((int64_t)hours * SECONDS_PER_HOUR + (int64_t)mins * SECONDS_PER_MINUTE);
    return true;
}

static bool parse_date_part(const char *ptr, uint32_t parts[3]) {
    if (ptr[4] != '-' || ptr[7] != '-' || ptr[10] != 'T') return false;
    if (!parse_digits(ptr, 4, &parts[0]) || !parse_digits(ptr + 5, 2, &parts[1])) return false;
    if (!parse_digits(ptr + 8, 2, &parts[2])) return false;
    if (parts[0] < ISO_YEAR_MIN || parts[0] > ISO_YEAR_MAX) return false;
    return parts[2] >= 1u && parts[2] <= days_in_month(parts[0], parts[1]);
}

static bool parse_clock_part(const char *ptr, uint32_t parts[3]) {
    if (ptr[13] != ':' || ptr[16] != ':') return false;
    if (!parse_digits(ptr + 11, 2, &parts[0]) || !parse_digits(ptr + 14, 2, &parts[1])) return false;
    if (!parse_digits(ptr + 17, 2, &parts[2])) return false;
    return parts[0] <= 23u && parts[1] <= 59u && parts[2] <= 59u;
}

bool posting_media_parse_iso_utc(core_str_t text, int64_t *utc_dest) {
    uint32_t date_part[3] = {0, 0, 0};
    uint32_t time_part[3] = {0, 0, 0};
    int64_t offset_s = 0;
    int64_t days;
    core_str_t tail;
    if (utc_dest == NULL || text.ptr == NULL || text.len <= ISO_BASE_BYTES) return false;
    if (!parse_date_part(text.ptr, date_part) || !parse_clock_part(text.ptr, time_part)) return false;
    tail = (core_str_t){.ptr = text.ptr + ISO_BASE_BYTES, .len = text.len - ISO_BASE_BYTES};
    if (!parse_offset(tail, &offset_s)) return false;
    days = days_from_civil(date_part[0], date_part[1], date_part[2]);
    *utc_dest = days * SECONDS_PER_DAY + (int64_t)time_part[0] * SECONDS_PER_HOUR +
                (int64_t)time_part[1] * SECONDS_PER_MINUTE + (int64_t)time_part[2] - offset_s;
    return true;
}
