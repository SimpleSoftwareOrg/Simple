#include <string.h>

#include "systems/inbox/sources/reviews_answer/reviews_answer.h"

static bool reviews_answer_is_digit(unsigned char byte) {
    return byte >= '0' && byte <= '9';
}

static bool reviews_answer_parse_fixed_digits(core_str_t text, size_t start, size_t count,
                                              uint32_t *out_value) {
    uint32_t acc = 0;
    if (start > text.len || count > text.len - start) return false;
    for (size_t offset = 0; offset < count; offset++) {
        unsigned char byte = (unsigned char)text.ptr[start + offset];
        if (!reviews_answer_is_digit(byte)) return false;
        acc = acc * 10U + (uint32_t)(byte - '0');
    }
    *out_value = acc;
    return true;
}

static bool reviews_answer_is_leap_year(uint32_t year) {
    if ((year % 4U) != 0U) return false;
    if ((year % 100U) != 0U) return true;
    return (year % 400U) == 0U;
}

static uint32_t reviews_answer_month_days(uint32_t year, uint32_t month) {
    static const uint8_t days[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month == 2U && reviews_answer_is_leap_year(year)) return 29U;
    if (month < 1U || month > 12U) return 0U;
    return days[month - 1U];
}

static bool reviews_answer_civil_to_days(uint32_t year, uint32_t month, uint32_t day, int64_t *out_days) {
    int64_t adj_year = (int64_t)year - (month <= 2U ? 1 : 0);
    int64_t era = adj_year >= 0 ? adj_year / 400 : (adj_year - 399) / 400;
    int64_t year_diff = adj_year - era * 400;
    uint32_t year_of_era = 0;
    uint32_t shifted = month > 2U ? month - 3U : month + 9U;
    if (year_diff < 0 || year_diff > 399) return false;
    memcpy(&year_of_era, &year_diff, sizeof year_of_era);
    uint32_t day_of_year = (153U * shifted + 2U) / 5U + day - 1U;
    uint32_t day_of_era = year_of_era * 365U + year_of_era / 4U - year_of_era / 100U + day_of_year;
    if (month < 1U || month > 12U || day < 1U || day > reviews_answer_month_days(year, month)) return false;
    *out_days = era * 146097 + (int64_t)day_of_era - 719468;
    return true;
}

static bool reviews_answer_parse_date_part(core_str_t text, int64_t *out_days) {
    uint32_t year = 0;
    uint32_t month = 0;
    uint32_t day = 0;
    if (text.len < 20 || text.ptr[4] != '-' || text.ptr[7] != '-') return false;
    if (text.ptr[10] != 'T' && text.ptr[10] != 't') return false;
    if (!reviews_answer_parse_fixed_digits(text, 0, 4, &year)) return false;
    if (!reviews_answer_parse_fixed_digits(text, 5, 2, &month)) return false;
    if (!reviews_answer_parse_fixed_digits(text, 8, 2, &day)) return false;
    return reviews_answer_civil_to_days(year, month, day, out_days);
}

static bool reviews_answer_parse_clock_part(core_str_t text, int64_t *out_seconds) {
    uint32_t hour = 0;
    uint32_t minute = 0;
    uint32_t second = 0;
    if (text.ptr[13] != ':' || text.ptr[16] != ':') return false;
    if (!reviews_answer_parse_fixed_digits(text, 11, 2, &hour)) return false;
    if (!reviews_answer_parse_fixed_digits(text, 14, 2, &minute)) return false;
    if (!reviews_answer_parse_fixed_digits(text, 17, 2, &second)) return false;
    if (hour > 23U || minute > 59U || second > 59U) return false;
    *out_seconds = (int64_t)hour * 3600 + (int64_t)minute * 60 + (int64_t)second;
    return true;
}

static bool reviews_answer_parse_fraction(core_str_t text, size_t *cursor, uint32_t *out_nanos) {
    uint32_t nanos = 0;
    uint32_t scale = 100000000U;
    size_t digits = 0;
    *out_nanos = 0;
    if (*cursor >= text.len || text.ptr[*cursor] != '.') return true;
    *cursor += 1U;
    while (*cursor < text.len && reviews_answer_is_digit((unsigned char)text.ptr[*cursor])) {
        uint32_t digit = (uint32_t)((unsigned char)text.ptr[*cursor] - '0');
        if (scale > 0U) nanos += digit * scale;
        scale /= 10U;
        digits += 1U;
        *cursor += 1U;
    }
    *out_nanos = nanos;
    return digits > 0U;
}

static bool reviews_answer_parse_zone_offset(core_str_t text, size_t cursor, int64_t sign_mul,
                                             int64_t *out_offset) {
    uint32_t hour = 0;
    uint32_t minute = 0;
    if (cursor + 6U != text.len || text.ptr[cursor + 3U] != ':') return false;
    if (!reviews_answer_parse_fixed_digits(text, cursor + 1U, 2, &hour)) return false;
    if (!reviews_answer_parse_fixed_digits(text, cursor + 4U, 2, &minute)) return false;
    if (hour > 23U || minute > 59U) return false;
    *out_offset = ((int64_t)hour * 3600 + (int64_t)minute * 60) * sign_mul;
    return true;
}

static bool reviews_answer_parse_zone(core_str_t text, size_t cursor, int64_t *out_offset) {
    char sign;
    if (cursor >= text.len) return false;
    sign = text.ptr[cursor];
    if (sign == 'Z' || sign == 'z') {
        *out_offset = 0;
        return cursor + 1U == text.len;
    }
    if (sign == '+') return reviews_answer_parse_zone_offset(text, cursor, 1, out_offset);
    if (sign == '-') return reviews_answer_parse_zone_offset(text, cursor, -1, out_offset);
    return false;
}

bool reviews_answer_parse_rfc3339(core_str_t text, reviews_answer_stamp *out_stamp) {
    int64_t days = 0;
    int64_t clock_s = 0;
    int64_t zone_s = 0;
    uint32_t nanos = 0;
    size_t cursor = 19U;
    if (text.ptr == NULL || out_stamp == NULL) return false;
    if (!reviews_answer_parse_date_part(text, &days) ||
        !reviews_answer_parse_clock_part(text, &clock_s)) return false;
    if (!reviews_answer_parse_fraction(text, &cursor, &nanos) ||
        !reviews_answer_parse_zone(text, cursor, &zone_s)) return false;
    if (days < 0 || days > (INT64_MAX - 172800) / REVIEWS_ANSWER_SECONDS_PER_DAY) return false;
    int64_t total = days * REVIEWS_ANSWER_SECONDS_PER_DAY + clock_s - zone_s;
    if (total < 0) return false;
    out_stamp->utc = total;
    out_stamp->nanos = nanos;
    out_stamp->reserved = 0;
    return true;
}

static bool reviews_answer_add_rating_fraction(core_str_t text, size_t cursor, uint32_t *milli) {
    uint32_t scale = 100U;
    size_t digits = 0;
    if (cursor >= text.len) return true;
    if (text.ptr[cursor] != '.') return false;
    cursor += 1U;
    while (cursor < text.len) {
        unsigned char byte = (unsigned char)text.ptr[cursor];
        if (!reviews_answer_is_digit(byte)) return false;
        if (scale > 0U) {
            *milli += (uint32_t)(byte - '0') * scale;
            scale /= 10U;
        }
        digits += 1U;
        cursor += 1U;
    }
    return digits > 0U;
}

bool reviews_answer_parse_rating(core_str_t text, uint16_t *out_milli) {
    uint32_t milli;
    uint16_t narrow = 0;
    if (text.ptr == NULL || text.len == 0 || out_milli == NULL) return false;
    if (!reviews_answer_is_digit((unsigned char)text.ptr[0])) return false;
    milli = (uint32_t)((unsigned char)text.ptr[0] - '0') * 1000U;
    if (!reviews_answer_add_rating_fraction(text, 1U, &milli)) return false;
    if (milli > SOURCES_REVIEWS_RATING_MILLI_MAX) return false;
    memcpy(&narrow, &milli, sizeof narrow);
    *out_milli = narrow;
    return true;
}

int32_t reviews_answer_stamp_cmp(const reviews_answer_stamp *left, const reviews_answer_stamp *right) {
    if (left->utc < right->utc) return -1;
    if (left->utc > right->utc) return 1;
    if (left->nanos < right->nanos) return -1;
    if (left->nanos > right->nanos) return 1;
    return 0;
}
