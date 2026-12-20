#include "systems/posting/editorial/editorial_rules/rules.h"
#include "tools/postshadow/src/postshadow_internal.h"

enum {
    UTC_TEXT_BYTES = 20,
    UTC_INVALID_DIGIT = 255,
    UTC_SECONDS_PER_DAY = 86400,
    UTC_SECONDS_PER_HOUR = 3600,
    UTC_SECONDS_PER_MIN = 60,
    UTC_HOUR_MAX = 23,
    UTC_MIN_MAX = 59,
    UTC_SEC_MAX = 59
};

uint8_t postshadow_digit_value(unsigned char byte) {
    if (byte < (unsigned char)'0' || byte > (unsigned char)'9') return UTC_INVALID_DIGIT;
    return (uint8_t)(byte - (unsigned char)'0');
}

static bool parse_digits(const char *text, size_t count, uint32_t *out) {
    uint32_t total = 0;
    for (size_t index = 0; index < count; index++) {
        unsigned char raw = (unsigned char)text[index];
        uint8_t digit = postshadow_digit_value(raw);
        if (digit == UTC_INVALID_DIGIT) return false;
        total = total * 10u + digit;
    }
    *out = total;
    return true;
}

static bool valid_separators(const char *text) {
    if (text[4] != '-' || text[7] != '-' || text[10] != 'T') return false;
    return text[13] == ':' && text[16] == ':' && text[19] == 'Z';
}

static bool parse_date_part(const char *text, int32_t *out_day) {
    uint32_t year = 0;
    uint32_t month = 0;
    uint32_t day = 0;
    if (!parse_digits(text, 4, &year)) return false;
    if (!parse_digits(text + 5, 2, &month)) return false;
    if (!parse_digits(text + 8, 2, &day)) return false;
    if (year < RULES_FIRST_YEAR || year > RULES_LAST_YEAR) return false;
    if (month < 1 || month > 12 || day < 1 || day > 31) return false;
    return rules_day_from_ymd((int32_t)year, (uint8_t)month, (uint8_t)day, out_day);
}

static bool parse_clock_part(const char *text, uint32_t *out_secs) {
    uint32_t hour = 0;
    uint32_t minute = 0;
    uint32_t second = 0;
    if (!parse_digits(text + 11, 2, &hour)) return false;
    if (!parse_digits(text + 14, 2, &minute)) return false;
    if (!parse_digits(text + 17, 2, &second)) return false;
    if (hour > UTC_HOUR_MAX || minute > UTC_MIN_MAX || second > UTC_SEC_MAX) return false;
    *out_secs = hour * UTC_SECONDS_PER_HOUR + minute * UTC_SECONDS_PER_MIN + second;
    return true;
}

bool postshadow_parse_utc(core_str_t text, int64_t *out_utc) {
    int32_t local_day = 0;
    uint32_t clock_s = 0;
    if (out_utc == NULL || text.ptr == NULL || text.len != UTC_TEXT_BYTES) return false;
    if (!valid_separators(text.ptr)) return false;
    if (!parse_date_part(text.ptr, &local_day)) return false;
    if (!parse_clock_part(text.ptr, &clock_s)) return false;
    *out_utc = (int64_t)local_day * UTC_SECONDS_PER_DAY + (int64_t)clock_s;
    return true;
}
