#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/fmt/jutf8/jutf8.h"

static size_t jutf8_blank_encode(uint32_t point, unsigned char *bytes) {
    size_t len = point < 0x80u ? 1u : (point < 0x800u ? 2u : (point < 0x10000u ? 3u : 4u));
    uint32_t value = point;
    for (size_t idx = len; idx > 1u; idx--) {
        bytes[idx - 1u] = (unsigned char)(0x80u | (value & 0x3Fu));
        value >>= 6;
    }
    bytes[0] = (unsigned char)(len == 1u ? value : ((0xF00u >> len) | value));
    return len;
}

static json_utf8_blank_kind jutf8_listed_blank(uint32_t point) {
    static const uint32_t wide[] = {
        0x09, 0x0A, 0x0D, 0x20, 0xA0, 0x1680, 0x2000, 0x2001, 0x2002, 0x2003, 0x2004, 0x2007, 0x3000};
    static const uint32_t narrow[] = {
        0x2005, 0x2006, 0x2008, 0x2009, 0x200A, 0x202F, 0x205F, 0x2800};
    for (size_t idx = 0; idx < sizeof wide / sizeof wide[0]; idx++) {
        if (wide[idx] == point) {
            return JSON_UTF8_BLANK_WIDE;
        }
    }
    for (size_t idx = 0; idx < sizeof narrow / sizeof narrow[0]; idx++) {
        if (narrow[idx] == point) {
            return JSON_UTF8_BLANK_NARROW;
        }
    }
    return JSON_UTF8_NOT_BLANK;
}

static void jutf8_test_blank_characters(ctest_t *test) {
    unsigned char bytes[4] = {0, 0, 0, 0};
    uint32_t wrong = 0;
    for (uint32_t point = 0; point <= 0x10FFFFu; point++) {
        size_t len;
        if (point >= 0xD800u && point <= 0xDFFFu) {
            continue;
        }
        len = jutf8_blank_encode(point, bytes);
        if (json_utf8_blank(bytes, len) != jutf8_listed_blank(point)) {
            wrong += 1u;
        }
    }
    CHECK_EQ_U64(test, wrong, 0);
    CHECK_EQ_U64(test, json_utf8_blank(bytes, 0), JSON_UTF8_NOT_BLANK);
    CHECK_EQ_U64(test, json_utf8_blank((const unsigned char *)"\xE2\x80\x8B", 3), JSON_UTF8_NOT_BLANK);
    CHECK_EQ_U64(test, json_utf8_blank((const unsigned char *)"\xE2\x80\x89", 3), JSON_UTF8_BLANK_NARROW);
    CHECK_EQ_U64(test, json_utf8_blank((const unsigned char *)"\xE2\x80\xAF", 3), JSON_UTF8_BLANK_NARROW);
    CHECK_EQ_U64(test, json_utf8_blank((const unsigned char *)"\xC2\xA0", 2), JSON_UTF8_BLANK_WIDE);
}

static void jutf8_test_blank_disjoint_from_hidden(ctest_t *test) {
    unsigned char bytes[4];
    uint32_t overlap = 0;
    for (uint32_t point = 0; point <= 0x10FFFFu; point++) {
        size_t len;
        if (point >= 0xD800u && point <= 0xDFFFu) {
            continue;
        }
        len = jutf8_blank_encode(point, bytes);
        if (json_utf8_blank(bytes, len) != JSON_UTF8_NOT_BLANK && json_utf8_hidden(bytes, len)) {
            overlap += 1u;
        }
    }
    CHECK_EQ_U64(test, overlap, 0);
}

CTEST_SUITE("jutf8_blank",
            {"blank_characters", jutf8_test_blank_characters},
            {"blank_disjoint_from_hidden", jutf8_test_blank_disjoint_from_hidden})
