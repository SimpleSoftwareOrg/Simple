#include "lib/fmt/jutf8/jutf8.h"

#include <stdbool.h>
#include <stdint.h>

enum {
    NOT_OVERLONG_THREE_BYTE_SECOND_FIRST = 0xA0,
    NOT_SURROGATE_SECOND_LAST = 0x9F,
    NOT_OVERLONG_FOUR_BYTE_SECOND_FIRST = 0x90,
    UNICODE_MAX_SECOND_LAST = 0x8F,
    UTF8_LEAD_PAYLOAD = 0x7F
};

static bool cont(unsigned char c, unsigned char lo, unsigned char hi) { return c >= lo && c <= hi; }

/* Required length and the allowed range of the second byte for lead byte c; len 0 when c cannot lead. */
static size_t lead_info(unsigned char c, unsigned char *lo, unsigned char *hi) {
    *lo = UTF8_CONTINUATION;
    *hi = UTF8_CONTINUATION_LAST;
    if (c < UTF8_ONE_BYTE_LIMIT) {
        return 1;
    }
    if (c >= UTF8_TWO_BYTE_LEAD_FIRST && c <= UTF8_TWO_BYTE_LEAD_LAST) {
        return UTF8_MULTIBYTE_MIN_LENGTH;
    }
    if (c >= UTF8_THREE_BYTE_LEAD && c <= UTF8_THREE_BYTE_LEAD_LAST) {
        *lo = (c == UTF8_THREE_BYTE_LEAD) ? NOT_OVERLONG_THREE_BYTE_SECOND_FIRST : UTF8_CONTINUATION;
        *hi = (c == UTF8_SURROGATE_LEAD) ? NOT_SURROGATE_SECOND_LAST : UTF8_CONTINUATION_LAST;
        return UTF8_BMP_MAX_LENGTH;
    }
    if (c >= UTF8_FOUR_BYTE_LEAD && c <= UTF8_FOUR_BYTE_LEAD_LAST) {
        *lo = (c == UTF8_FOUR_BYTE_LEAD) ? NOT_OVERLONG_FOUR_BYTE_SECOND_FIRST : UTF8_CONTINUATION;
        *hi = (c == UTF8_FOUR_BYTE_LEAD_LAST) ? UNICODE_MAX_SECOND_LAST : UTF8_CONTINUATION_LAST;
        return UTF8_MAX_LENGTH;
    }
    return 0;
}

size_t json_utf8_seq_len(const unsigned char *p, size_t n) {
    unsigned char lo, hi;
    size_t len, k;
    len = lead_info(p[0], &lo, &hi);
    if (len == 0 || len > n) {
        return 0;
    }
    if (len >= UTF8_MULTIBYTE_MIN_LENGTH && !cont(p[1], lo, hi)) {
        return 0;
    }
    for (k = UTF8_MULTIBYTE_MIN_LENGTH; k < len; k++) {
        if (!cont(p[k], UTF8_CONTINUATION, UTF8_CONTINUATION_LAST)) {
            return 0;
        }
    }
    return len;
}

typedef struct code_range {
    uint32_t first;
    uint32_t last;
} code_range;

static const code_range hidden[] = {{0x80, 0x9F},     {0xAD, 0xAD},     {0x61C, 0x61C},   {0x180E, 0x180E},
                                    {0x200B, 0x200F}, {0x2028, 0x202E}, {0x2060, 0x206F}, {0xFEFF, 0xFEFF},
                                    {0xFFF9, 0xFFFB}, {0xE0000, 0xE007F}};

static const code_range wide_blanks[] = {{0x09, 0x0A},   {0x0D, 0x0D},     {0x20, 0x20},     {0xA0, 0xA0},
                                         {0x1680, 0x1680}, {0x2000, 0x2004}, {0x2007, 0x2007}, {0x3000, 0x3000}};
static const code_range narrow_blanks[] = {{0x2005, 0x2006}, {0x2008, 0x200A}, {0x202F, 0x202F}, {0x205F, 0x205F},
                                           {0x2800, 0x2800}};

static bool in_ranges(uint32_t point, const code_range *ranges, size_t count) {
    for (size_t k = 0; k < count; k++) {
        if (point >= ranges[k].first && point <= ranges[k].last) {
            return true;
        }
    }
    return false;
}

static uint32_t code_point(const unsigned char *p, size_t len) {
    uint32_t point = p[0] & (UTF8_LEAD_PAYLOAD >> len);
    for (size_t k = 1; k < len; k++) {
        point = (point << UTF8_CONTINUATION_BITS) | (p[k] & UTF8_CONTINUATION_MASK);
    }
    return point;
}

bool json_utf8_hidden(const unsigned char *p, size_t len) {
    if (len < UTF8_MULTIBYTE_MIN_LENGTH) {
        return false;
    }
    return in_ranges(code_point(p, len), hidden, sizeof hidden / sizeof hidden[0]);
}

json_utf8_blank_kind json_utf8_blank(const unsigned char *p, size_t len) {
    if (len == 0) {
        return JSON_UTF8_NOT_BLANK;
    }
    uint32_t point = len < UTF8_MULTIBYTE_MIN_LENGTH ? p[0] : code_point(p, len);
    if (in_ranges(point, wide_blanks, sizeof wide_blanks / sizeof wide_blanks[0])) {
        return JSON_UTF8_BLANK_WIDE;
    }
    if (in_ranges(point, narrow_blanks, sizeof narrow_blanks / sizeof narrow_blanks[0])) {
        return JSON_UTF8_BLANK_NARROW;
    }
    return JSON_UTF8_NOT_BLANK;
}
