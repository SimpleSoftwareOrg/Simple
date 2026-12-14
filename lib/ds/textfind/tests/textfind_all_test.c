#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/textfind/textfind.h"

static const uint32_t SENTINEL = 0xFFFFFFFFu;

enum { POOL_LIMIT = 4194304, OFFSETS_LIMIT = 4096, NEEDLE_LIMIT = 256, ROOM = 8 };

static char g_pool[POOL_LIMIT + 1];
static char g_needle[NEEDLE_LIMIT + 1];
static uint32_t g_offsets[OFFSETS_LIMIT + 1];

static core_str_t text(const char *literal) {
    return core_str_from_cstr(literal);
}

static uint32_t hits_of(const char *pool, const char *needle, uint32_t *offsets) {
    for (uint32_t index = 0; index < ROOM; index++) offsets[index] = SENTINEL;
    return textfind_all(text(pool), text(needle), offsets, ROOM);
}

static void t_latin_hits_ignore_case(ctest_t *test) {
    uint32_t offsets[ROOM];
    CHECK_EQ_U64(test, hits_of("Bar bar BAR", "bAr", offsets), 3);
    CHECK_EQ_U64(test, offsets[0], 0);
    CHECK_EQ_U64(test, offsets[1], 4);
    CHECK_EQ_U64(test, offsets[2], 8);
    CHECK_EQ_U64(test, offsets[3], SENTINEL);
}

static void t_cyrillic_hits_ignore_case_at_byte_offsets(ctest_t *test) {
    uint32_t offsets[ROOM];
    CHECK_EQ_U64(test, hits_of("\xD0\xB2\xD1\x85\xD0\xBE\xD0\xB4 \xD0\x92\xD0\xA5\xD0\x9E\xD0\x94", "\xD0\x92\xD1\x85\xD0\xBE\xD0\x94", offsets), 2);
    CHECK_EQ_U64(test, offsets[0], 0);
    CHECK_EQ_U64(test, offsets[1], 9);
}

static void t_mixed_text_and_yo_match(ctest_t *test) {
    uint32_t offsets[ROOM];
    CHECK_EQ_U64(test, hits_of("x\xD0\x81Z \xD1\x91z", "\xD1\x91z", offsets), 2);
    CHECK_EQ_U64(test, offsets[0], 1);
    CHECK_EQ_U64(test, offsets[1], 5);
    CHECK_EQ_U64(test, hits_of("\xD0\x95", "\xD1\x91", offsets), 0);
}

static void t_overlapping_hits_are_all_found(ctest_t *test) {
    uint32_t offsets[ROOM];
    CHECK_EQ_U64(test, hits_of("aAaA", "aa", offsets), 3);
    CHECK_EQ_U64(test, offsets[0], 0);
    CHECK_EQ_U64(test, offsets[1], 1);
    CHECK_EQ_U64(test, offsets[2], 2);
    CHECK_EQ_U64(test, hits_of("abababa", "ABA", offsets), 3);
    CHECK_EQ_U64(test, offsets[2], 4);
    CHECK_EQ_U64(test, hits_of("aabaab", "aab", offsets), 2);
    CHECK_EQ_U64(test, offsets[1], 3);
}

static void t_a_needle_at_the_end_of_the_pool_is_found(ctest_t *test) {
    uint32_t offsets[ROOM];
    CHECK_EQ_U64(test, hits_of("staff only \xD0\xAF", "\xD1\x8F", offsets), 1);
    CHECK_EQ_U64(test, offsets[0], 11);
    CHECK_EQ_U64(test, hits_of("abc", "abcd", offsets), 0);
    CHECK_EQ_U64(test, hits_of("abc", "abc", offsets), 1);
}

static void t_a_continuation_byte_never_starts_a_hit(ctest_t *test) {
    uint32_t offsets[ROOM];
    CHECK_EQ_U64(test, hits_of("\xD0\xB0\xD0\x90", "\xD0\xB0", offsets), 2);
    CHECK_EQ_U64(test, offsets[1], 2);
    CHECK_EQ_U64(test, hits_of("\xE2\x82\xAC", "\x82", offsets), 0);
}

static void t_invalid_input_gives_no_hits(ctest_t *test) {
    uint32_t offsets[ROOM];
    CHECK_EQ_U64(test, hits_of("abc\xFF", "abc", offsets), 0);
    CHECK_EQ_U64(test, hits_of("abc", "a\xC0\x80", offsets), 0);
    CHECK_EQ_U64(test, hits_of("abc", "", offsets), 0);
    CHECK_EQ_U64(test, offsets[0], SENTINEL);
    CHECK_EQ_U64(test, textfind_all(text("abc"), text("a"), NULL, ROOM), 0);
    CHECK_EQ_U64(test, textfind_all((core_str_t){NULL, 3}, text("a"), offsets, ROOM), 0);
    CHECK_EQ_U64(test, textfind_all((core_str_t){NULL, 0}, text("a"), offsets, ROOM), 0);
}

static void t_the_cap_bounds_the_hits(ctest_t *test) {
    uint32_t offsets[ROOM];
    offsets[1] = SENTINEL;
    CHECK_EQ_U64(test, textfind_all(text("aaaa"), text("a"), offsets, 1), 1);
    CHECK_EQ_U64(test, offsets[0], 0);
    CHECK_EQ_U64(test, offsets[1], SENTINEL);
    CHECK_EQ_U64(test, textfind_all(text("aaaa"), text("a"), offsets, 0), 0);
}

static void t_the_offsets_cap_is_four_thousand_ninety_six(ctest_t *test) {
    memset(g_pool, 'k', OFFSETS_LIMIT + 1);
    g_offsets[OFFSETS_LIMIT] = SENTINEL;
    CHECK_EQ_U64(test, textfind_all((core_str_t){g_pool, OFFSETS_LIMIT + 1}, text("K"), g_offsets, 4096), 4096);
    CHECK_EQ_U64(test, g_offsets[4095], 4095);
    CHECK_EQ_U64(test, g_offsets[4096], SENTINEL);
    CHECK_EQ_U64(test, textfind_all((core_str_t){g_pool, OFFSETS_LIMIT + 1}, text("K"), g_offsets, 4097), 0);
    CHECK_EQ_U64(test, TEXTFIND_OFFSETS_MAX, 4096);
}

static void t_the_needle_limit_is_two_hundred_fifty_six_bytes(ctest_t *test) {
    uint32_t offsets[ROOM];
    memset(g_pool, 'n', NEEDLE_LIMIT + 1);
    memset(g_needle, 'N', sizeof g_needle);
    CHECK_EQ_U64(test, textfind_all((core_str_t){g_pool, NEEDLE_LIMIT + 1}, (core_str_t){g_needle, 256}, offsets, ROOM), 2);
    CHECK_EQ_U64(test, textfind_all((core_str_t){g_pool, NEEDLE_LIMIT + 1}, (core_str_t){g_needle, 257}, offsets, ROOM), 0);
    CHECK_EQ_U64(test, TEXTFIND_NEEDLE_MAX, 256);
}

static void t_the_pool_limit_is_four_mebibytes(ctest_t *test) {
    uint32_t offsets[ROOM];
    memset(g_pool, 'p', sizeof g_pool);
    g_pool[POOL_LIMIT - 1] = 'Q';
    g_pool[POOL_LIMIT] = 'Q';
    CHECK_EQ_U64(test, textfind_all((core_str_t){g_pool, 4194304}, text("pq"), offsets, ROOM), 1);
    CHECK_EQ_U64(test, offsets[0], 4194302);
    CHECK_EQ_U64(test, textfind_all((core_str_t){g_pool, 4194305}, text("pq"), offsets, ROOM), 0);
}

static void t_contains_says_whether_any_hit_exists(ctest_t *test) {
    CHECK(test, textfind_contains(text("Gin \xD0\xA2\xD0\xBE\xD0\xBD\xD0\xB8\xD0\xBA"), text("\xD1\x82\xD0\x9E\xD0\x9D")));
    CHECK(test, !textfind_contains(text("Gin"), text("gins")));
    CHECK(test, !textfind_contains(text("Gin"), text("")));
    CHECK(test, !textfind_contains(text("Gin\x80"), text("gin")));
}

CTEST_SUITE("textfind_all",
    {"latin_hits_ignore_case", t_latin_hits_ignore_case},
    {"cyrillic_hits_ignore_case_at_byte_offsets", t_cyrillic_hits_ignore_case_at_byte_offsets},
    {"mixed_text_and_yo_match", t_mixed_text_and_yo_match},
    {"overlapping_hits_are_all_found", t_overlapping_hits_are_all_found},
    {"a_needle_at_the_end_of_the_pool_is_found", t_a_needle_at_the_end_of_the_pool_is_found},
    {"a_continuation_byte_never_starts_a_hit", t_a_continuation_byte_never_starts_a_hit},
    {"invalid_input_gives_no_hits", t_invalid_input_gives_no_hits},
    {"the_cap_bounds_the_hits", t_the_cap_bounds_the_hits},
    {"the_offsets_cap_is_four_thousand_ninety_six", t_the_offsets_cap_is_four_thousand_ninety_six},
    {"the_needle_limit_is_two_hundred_fifty_six_bytes", t_the_needle_limit_is_two_hundred_fifty_six_bytes},
    {"the_pool_limit_is_four_mebibytes", t_the_pool_limit_is_four_mebibytes},
    {"contains_says_whether_any_hit_exists", t_contains_says_whether_any_hit_exists})
