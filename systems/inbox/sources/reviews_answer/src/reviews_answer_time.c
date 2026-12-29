#include <string.h>

#include "lib/base/core/units.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/inbox/sources/reviews_answer/reviews_answer.h"

enum {
    REVIEWS_ANSWER_STAMP_BYTES_MIN = EUTIME_STAMP_TEXT_BYTES + sizeof "Z" - 1,
    REVIEWS_ANSWER_LEAP_SECOND = 60,
    REVIEWS_ANSWER_ZONE_DIGITS = 2,
    REVIEWS_ANSWER_ZONE_HOUR_AT = 1,
    REVIEWS_ANSWER_ZONE_COLON_AT = REVIEWS_ANSWER_ZONE_HOUR_AT + REVIEWS_ANSWER_ZONE_DIGITS,
    REVIEWS_ANSWER_ZONE_MINUTE_AT = REVIEWS_ANSWER_ZONE_COLON_AT + 1,
    REVIEWS_ANSWER_ZONE_BYTES = REVIEWS_ANSWER_ZONE_MINUTE_AT + REVIEWS_ANSWER_ZONE_DIGITS,
    REVIEWS_ANSWER_TENTH_IN_NANOS = 100000000,
    REVIEWS_ANSWER_STAR_IN_MILLI = 1000,
    REVIEWS_ANSWER_TENTH_IN_MILLI = 100
};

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
        acc = acc * CORE_DECIMAL_BASE + (uint32_t)(byte - '0');
    }
    *out_value = acc;
    return true;
}

static bool reviews_answer_parse_moment(core_str_t text, int64_t *out_seconds) {
    eutime_stamp stamp;
    int32_t days;
    if (text.len < REVIEWS_ANSWER_STAMP_BYTES_MIN || !eutime_stamp_read(text, &stamp)) return false;
    if (text.ptr[EUTIME_DAY_TEXT_BYTES] != 'T' && text.ptr[EUTIME_DAY_TEXT_BYTES] != 't') return false;
    if (!eutime_day_of_date(stamp.date, &days) || days < 0) return false;
    if (stamp.hour >= CORE_HOURS_PER_DAY || stamp.minute >= CORE_MINUTES_PER_HOUR ||
        stamp.second > REVIEWS_ANSWER_LEAP_SECOND) return false;
    *out_seconds = (int64_t)days * CORE_SECONDS_PER_DAY + (int64_t)stamp.hour * CORE_SECONDS_PER_HOUR +
                   (int64_t)stamp.minute * CORE_SECONDS_PER_MINUTE + stamp.second;
    return true;
}

static bool reviews_answer_parse_fraction(core_str_t text, size_t *cursor, uint32_t *out_nanos) {
    uint32_t nanos = 0;
    uint32_t scale = REVIEWS_ANSWER_TENTH_IN_NANOS;
    size_t digits = 0;
    *out_nanos = 0;
    if (*cursor >= text.len || text.ptr[*cursor] != '.') return true;
    *cursor += 1U;
    while (*cursor < text.len && reviews_answer_is_digit((unsigned char)text.ptr[*cursor])) {
        uint32_t digit = (uint32_t)((unsigned char)text.ptr[*cursor] - '0');
        if (scale > 0U) nanos += digit * scale;
        scale /= CORE_DECIMAL_BASE;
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
    if (cursor + REVIEWS_ANSWER_ZONE_BYTES != text.len || text.ptr[cursor + REVIEWS_ANSWER_ZONE_COLON_AT] != ':') return false;
    if (!reviews_answer_parse_fixed_digits(text, cursor + REVIEWS_ANSWER_ZONE_HOUR_AT, REVIEWS_ANSWER_ZONE_DIGITS, &hour)) return false;
    if (!reviews_answer_parse_fixed_digits(text, cursor + REVIEWS_ANSWER_ZONE_MINUTE_AT, REVIEWS_ANSWER_ZONE_DIGITS, &minute)) return false;
    if (hour >= CORE_HOURS_PER_DAY || minute >= CORE_MINUTES_PER_HOUR) return false;
    *out_offset = ((int64_t)hour * CORE_SECONDS_PER_HOUR + (int64_t)minute * CORE_SECONDS_PER_MINUTE) * sign_mul;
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
    int64_t local_s = 0;
    int64_t zone_s = 0;
    uint32_t nanos = 0;
    size_t cursor = EUTIME_STAMP_TEXT_BYTES;
    if (out_stamp == NULL || !reviews_answer_parse_moment(text, &local_s)) return false;
    if (!reviews_answer_parse_fraction(text, &cursor, &nanos) ||
        !reviews_answer_parse_zone(text, cursor, &zone_s)) return false;
    int64_t total = local_s - zone_s;
    if (total < 0) return false;
    out_stamp->utc = total;
    out_stamp->nanos = nanos;
    out_stamp->reserved = 0;
    return true;
}

static bool reviews_answer_add_rating_fraction(core_str_t text, size_t cursor, uint32_t *milli) {
    uint32_t scale = REVIEWS_ANSWER_TENTH_IN_MILLI;
    size_t digits = 0;
    if (cursor >= text.len) return true;
    if (text.ptr[cursor] != '.') return false;
    cursor += 1U;
    while (cursor < text.len) {
        unsigned char byte = (unsigned char)text.ptr[cursor];
        if (!reviews_answer_is_digit(byte)) return false;
        if (scale > 0U) {
            *milli += (uint32_t)(byte - '0') * scale;
            scale /= CORE_DECIMAL_BASE;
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
    milli = (uint32_t)((unsigned char)text.ptr[0] - '0') * REVIEWS_ANSWER_STAR_IN_MILLI;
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
