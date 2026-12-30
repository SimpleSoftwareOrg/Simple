#include "lib/fmt/jutf8/jutf8.h"

#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/jutf8/src/jutf8_emoji.h"

enum {
    NOT_OVERLONG_THREE_BYTE_SECOND_FIRST = 0xA0,
    NOT_SURROGATE_SECOND_LAST = 0x9F,
    NOT_OVERLONG_FOUR_BYTE_SECOND_FIRST = 0x90,
    UNICODE_MAX_SECOND_LAST = 0x8F,
    UTF8_LEAD_PAYLOAD = 0x7F,
    KEY_CAP = 0x20E3,
    EMOJI_JOINER = 0x200D,
    EMOJI_LOOK = 0xFE0F
};

static bool cont(unsigned char c, unsigned char lo, unsigned char hi) { return c >= lo && c <= hi; }

static size_t lead_three(unsigned char c, unsigned char *lo, unsigned char *hi) {
    *lo = (c == UTF8_THREE_BYTE_LEAD) ? NOT_OVERLONG_THREE_BYTE_SECOND_FIRST : UTF8_CONTINUATION;
    *hi = (c == UTF8_SURROGATE_LEAD) ? NOT_SURROGATE_SECOND_LAST : UTF8_CONTINUATION_LAST;
    return UTF8_BMP_MAX_LENGTH;
}

static size_t lead_four(unsigned char c, unsigned char *lo, unsigned char *hi) {
    *lo = (c == UTF8_FOUR_BYTE_LEAD) ? NOT_OVERLONG_FOUR_BYTE_SECOND_FIRST : UTF8_CONTINUATION;
    *hi = (c == UTF8_FOUR_BYTE_LEAD_LAST) ? UNICODE_MAX_SECOND_LAST : UTF8_CONTINUATION_LAST;
    return UTF8_MAX_LENGTH;
}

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
        return lead_three(c, lo, hi);
    }
    if (c >= UTF8_FOUR_BYTE_LEAD && c <= UTF8_FOUR_BYTE_LEAD_LAST) {
        return lead_four(c, lo, hi);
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

static const code_range hidden[] = {
    {0x80, 0x9F},     {0xAD, 0xAD},       {0x34F, 0x34F},       {0x61C, 0x61C},       {0x115F, 0x1160},  {0x17B4, 0x17B5},
    {0x180B, 0x180F}, {0x200B, 0x200F},   {0x2028, 0x202E},     {0x2060, 0x206F},     {0x3164, 0x3164},  {0xFE00, 0xFE0F},
    {0xFEFF, 0xFEFF}, {0xFFA0, 0xFFA0},   {0xFFF0, 0xFFFB},     {0x1BCA0, 0x1BCA3},   {0x1D173, 0x1D17A}, {0xE0000, 0xE0FFF}};

static const code_range jutf8_wide_blanks[] = {
    {0x09, 0x0A}, {0x0D, 0x0D}, {0x20, 0x20}, {0xA0, 0xA0},
    {0x1680, 0x1680}, {0x2000, 0x2004}, {0x2007, 0x2007}, {0x3000, 0x3000}};

static const code_range jutf8_narrow_blanks[] = {
    {0x2005, 0x2006}, {0x2008, 0x200A}, {0x202F, 0x202F}, {0x205F, 0x205F}, {0x2800, 0x2800}};

static bool jutf8_in_ranges(uint32_t point, const code_range *ranges, size_t count) {
    for (size_t idx = 0; idx < count; idx++) {
        if (point >= ranges[idx].first && point <= ranges[idx].last) {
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
    return jutf8_in_ranges(code_point(p, len), hidden, sizeof hidden / sizeof hidden[0]);
}

uint32_t json_utf8_character(const unsigned char *p, size_t len) {
    return len < UTF8_MULTIBYTE_MIN_LENGTH ? p[0] : code_point(p, len);
}

json_utf8_blank_kind json_utf8_blank(const unsigned char *bytes, size_t len) {
    uint32_t point;
    if (len == 0) {
        return JSON_UTF8_NOT_BLANK;
    }
    point = json_utf8_character(bytes, len);
    if (jutf8_in_ranges(point, jutf8_wide_blanks, sizeof jutf8_wide_blanks / sizeof jutf8_wide_blanks[0])) {
        return JSON_UTF8_BLANK_WIDE;
    }
    if (jutf8_in_ranges(point, jutf8_narrow_blanks, sizeof jutf8_narrow_blanks / sizeof jutf8_narrow_blanks[0])) {
        return JSON_UTF8_BLANK_NARROW;
    }
    return JSON_UTF8_NOT_BLANK;
}

static uint32_t point_at(const unsigned char *text, size_t len, size_t place) {
    size_t size = place < len ? json_utf8_seq_len(text + place, len - place) : 0;
    return size < UTF8_MULTIBYTE_MIN_LENGTH ? 0 : code_point(text + place, size);
}

static size_t start_before(const unsigned char *text, size_t place) {
    for (size_t size = UTF8_MULTIBYTE_MIN_LENGTH; size <= UTF8_MAX_LENGTH && size <= place; size++) {
        if (json_utf8_seq_len(text + place - size, size) == size) {
            return place - size;
        }
    }
    return place;
}

static bool is_key(unsigned char byte) { return (byte >= '0' && byte <= '9') || byte == '#' || byte == '*'; }

static bool look_stands(const unsigned char *text, size_t len, size_t place) {
    if (place > 0 && is_key(text[place - 1])) {
        return point_at(text, len, place + UTF8_BMP_MAX_LENGTH) == KEY_CAP;
    }
    return jutf8_takes_look(point_at(text, place, start_before(text, place)));
}

static bool joiner_stands(const unsigned char *text, size_t len, size_t place) {
    size_t before = start_before(text, place);
    if (!jutf8_joins_the_one_before(point_at(text, len, place + UTF8_BMP_MAX_LENGTH))) {
        return false;
    }
    if (point_at(text, place, before) == EMOJI_LOOK) {
        before = start_before(text, before);
    }
    return jutf8_joins_the_next(point_at(text, place, before));
}

bool json_utf8_in_emoji(const unsigned char *text, size_t len, size_t place) {
    uint32_t point = point_at(text, len, place);
    if (point == EMOJI_LOOK) {
        return look_stands(text, len, place);
    }
    return point == EMOJI_JOINER && joiner_stands(text, len, place);
}
