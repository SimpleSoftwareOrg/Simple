#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/jutf8/jutf8.h"
#include "ctest/ctest.h"

typedef struct ref_lead {
    size_t len;
    uint32_t cp;
    uint32_t min;
} ref_lead;

static bool ref_decode_lead(unsigned char first, ref_lead *lead) {
    if (first < 0x80u) { *lead = (ref_lead){1, first, 0}; return true; }
    if ((first & 0xE0u) == 0xC0u) { *lead = (ref_lead){2, first & 0x1Fu, 0x80u}; return true; }
    if ((first & 0xF0u) == 0xE0u) { *lead = (ref_lead){3, first & 0x0Fu, 0x800u}; return true; }
    if ((first & 0xF8u) == 0xF0u) { *lead = (ref_lead){4, first & 0x07u, 0x10000u}; return true; }
    return false;
}

static size_t ref_len(const unsigned char *b, size_t n) {
    ref_lead lead;
    if (!ref_decode_lead(b[0], &lead) || n < lead.len) return 0;
    uint32_t cp = lead.cp;
    for (size_t i = 1; i < lead.len; i++) {
        if ((b[i] & 0xC0u) != 0x80u) return 0;
        cp = (cp << 6) | (b[i] & 0x3Fu);
    }
    if (cp < lead.min || cp > 0x10FFFFu || (cp >= 0xD800u && cp <= 0xDFFFu)) return 0;
    return lead.len;
}

static size_t seq(const char *s, size_t n) { return json_utf8_seq_len((const unsigned char *)s, n); }

static void t_ascii(ctest_t *t) {
    unsigned char b[1];
    unsigned c;
    for (c = 0; c < 0x80u; c++) {
        b[0] = (unsigned char)c;
        CHECK_EQ_U64(t, json_utf8_seq_len(b, 1), 1);
    }
    CHECK_EQ_U64(t, seq("A\xc3\xa9", 3), 1);
    CHECK_EQ_U64(t, seq("\0\xff", 2), 1);
}

static void t_lead_bytes_alone(ctest_t *t) {
    unsigned char b[1];
    unsigned c;
    for (c = 0x80u; c < 0x100u; c++) {
        b[0] = (unsigned char)c;
        CHECK_EQ_U64(t, json_utf8_seq_len(b, 1), 0);
    }
}

static void t_bad_leads(ctest_t *t) {
    unsigned char b[4] = {0, 0x80, 0x80, 0x80};
    unsigned c;
    for (c = 0x80u; c < 0x100u; c++) {
        if (c >= 0xC2u && c <= 0xF4u) {
            continue;
        }
        b[0] = (unsigned char)c;
        CHECK_EQ_U64(t, json_utf8_seq_len(b, 4), 0);
    }
    CHECK_EQ_U64(t, seq("\x80\x80", 2), 0);
    CHECK_EQ_U64(t, seq("\xbf\x80", 2), 0);
    CHECK_EQ_U64(t, seq("\xc0\x80", 2), 0);
    CHECK_EQ_U64(t, seq("\xc1\xbf", 2), 0);
    CHECK_EQ_U64(t, seq("\xf5\x80\x80\x80", 4), 0);
    CHECK_EQ_U64(t, seq("\xf8\x88\x80\x80\x80", 5), 0);
    CHECK_EQ_U64(t, seq("\xfe\x80", 2), 0);
    CHECK_EQ_U64(t, seq("\xff\x80", 2), 0);
}

static void t_two_byte(ctest_t *t) {
    CHECK_EQ_U64(t, seq("\xc2\x80", 2), 2);     /* U+0080, the smallest */
    CHECK_EQ_U64(t, seq("\xc3\xa9", 2), 2);     /* U+00E9 */
    CHECK_EQ_U64(t, seq("\xdf\xbf", 2), 2);     /* U+07FF, the largest */
    CHECK_EQ_U64(t, seq("\xc2\xbf", 2), 2);
    CHECK_EQ_U64(t, seq("\xc2\x80\x80", 3), 2); /* the tail beyond the sequence is not looked at */
    CHECK_EQ_U64(t, seq("\xc2\x80\xff", 3), 2);
    CHECK_EQ_U64(t, seq("\xc2\x7f", 2), 0);
    CHECK_EQ_U64(t, seq("\xc2\xc0", 2), 0);
    CHECK_EQ_U64(t, seq("\xc2\x00", 2), 0);
    CHECK_EQ_U64(t, seq("\xc2\xff", 2), 0);
    CHECK_EQ_U64(t, seq("\xc2" "A", 2), 0);
    CHECK_EQ_U64(t, seq("\xc2\xc2", 2), 0);
}

static void t_three_byte(ctest_t *t) {
    CHECK_EQ_U64(t, seq("\xe0\xa0\x80", 3), 3); /* U+0800, the smallest */
    CHECK_EQ_U64(t, seq("\xe2\x82\xac", 3), 3); /* U+20AC */
    CHECK_EQ_U64(t, seq("\xed\x9f\xbf", 3), 3); /* U+D7FF, before the surrogates */
    CHECK_EQ_U64(t, seq("\xee\x80\x80", 3), 3); /* U+E000, after the surrogates */
    CHECK_EQ_U64(t, seq("\xef\xbf\xbf", 3), 3); /* U+FFFF */
    CHECK_EQ_U64(t, seq("\xef\xbf\xbd\x80", 4), 3);
    CHECK_EQ_U64(t, seq("\xe1\x80\x80", 3), 3);
    CHECK_EQ_U64(t, seq("\xec\xbf\xbf", 3), 3);
    CHECK_EQ_U64(t, seq("\xe0\x9f\xbf", 3), 0); /* overlong (U+07FF) */
    CHECK_EQ_U64(t, seq("\xe0\x80\x80", 3), 0); /* overlong NUL */
    CHECK_EQ_U64(t, seq("\xe0\xa0\x7f", 3), 0);
    CHECK_EQ_U64(t, seq("\xe0\xa0\xc0", 3), 0);
    CHECK_EQ_U64(t, seq("\xe1\x7f\x80", 3), 0);
    CHECK_EQ_U64(t, seq("\xe1\xc0\x80", 3), 0);
    CHECK_EQ_U64(t, seq("\xe1\x80\x7f", 3), 0);
    CHECK_EQ_U64(t, seq("\xe1\x80\xc0", 3), 0);
    CHECK_EQ_U64(t, seq("\xe1\x80\xff", 3), 0);
    CHECK_EQ_U64(t, seq("\xef\xbf\x00", 3), 0);
}

static void t_surrogates(ctest_t *t) {
    CHECK_EQ_U64(t, seq("\xed\xa0\x80", 3), 0); /* U+D800 */
    CHECK_EQ_U64(t, seq("\xed\xaf\xbf", 3), 0); /* U+DBFF */
    CHECK_EQ_U64(t, seq("\xed\xb0\x80", 3), 0); /* U+DC00 */
    CHECK_EQ_U64(t, seq("\xed\xbf\xbf", 3), 0); /* U+DFFF */
    CHECK_EQ_U64(t, seq("\xed\xa0\x80\xed\xb0\x80", 6), 0); /* a CESU-8 pair */
    CHECK_EQ_U64(t, seq("\xed\x9f\xbf", 3), 3);
    CHECK_EQ_U64(t, seq("\xee\x80\x80", 3), 3);
}

static void t_four_byte(ctest_t *t) {
    CHECK_EQ_U64(t, seq("\xf0\x90\x80\x80", 4), 4); /* U+10000, the smallest */
    CHECK_EQ_U64(t, seq("\xf0\x9f\x98\x80", 4), 4); /* U+1F600 */
    CHECK_EQ_U64(t, seq("\xf1\x80\x80\x80", 4), 4);
    CHECK_EQ_U64(t, seq("\xf3\xbf\xbf\xbf", 4), 4);
    CHECK_EQ_U64(t, seq("\xf4\x80\x80\x80", 4), 4); /* U+100000 */
    CHECK_EQ_U64(t, seq("\xf4\x8f\xbf\xbf", 4), 4); /* U+10FFFF, the largest */
    CHECK_EQ_U64(t, seq("\xf4\x8f\xbf\xbf\x80", 5), 4);
    CHECK_EQ_U64(t, seq("\xf0\x8f\xbf\xbf", 4), 0); /* overlong (U+FFFF) */
    CHECK_EQ_U64(t, seq("\xf0\x80\x80\x80", 4), 0);
    CHECK_EQ_U64(t, seq("\xf4\x90\x80\x80", 4), 0); /* U+110000 */
    CHECK_EQ_U64(t, seq("\xf4\xbf\xbf\xbf", 4), 0);
    CHECK_EQ_U64(t, seq("\xf5\x80\x80\x80", 4), 0);
    CHECK_EQ_U64(t, seq("\xf7\xbf\xbf\xbf", 4), 0);
    CHECK_EQ_U64(t, seq("\xf0\x90\x80\x7f", 4), 0);
    CHECK_EQ_U64(t, seq("\xf0\x90\x80\xc0", 4), 0);
    CHECK_EQ_U64(t, seq("\xf0\x90\x7f\x80", 4), 0);
    CHECK_EQ_U64(t, seq("\xf0\x90\xc0\x80", 4), 0);
    CHECK_EQ_U64(t, seq("\xf0\x7f\x80\x80", 4), 0);
    CHECK_EQ_U64(t, seq("\xf0\xc0\x80\x80", 4), 0);
    CHECK_EQ_U64(t, seq("\xf1\x7f\x80\x80", 4), 0);
    CHECK_EQ_U64(t, seq("\xf1\xc0\x80\x80", 4), 0);
    CHECK_EQ_U64(t, seq("\xf1\x80\x7f\x80", 4), 0);
    CHECK_EQ_U64(t, seq("\xf1\x80\xc0\x80", 4), 0);
    CHECK_EQ_U64(t, seq("\xf1\x80\x80\x7f", 4), 0);
    CHECK_EQ_U64(t, seq("\xf1\x80\x80\xc0", 4), 0);
    CHECK_EQ_U64(t, seq("\xf1\x80\x80\xff", 4), 0);
}

static void t_truncated(ctest_t *t) {
    /* A valid sequence is rejected when n is shorter than its length. */
    CHECK_EQ_U64(t, seq("\xc3\xa9", 1), 0);
    CHECK_EQ_U64(t, seq("\xe2\x82\xac", 1), 0);
    CHECK_EQ_U64(t, seq("\xe2\x82\xac", 2), 0);
    CHECK_EQ_U64(t, seq("\xf0\x9f\x98\x80", 1), 0);
    CHECK_EQ_U64(t, seq("\xf0\x9f\x98\x80", 2), 0);
    CHECK_EQ_U64(t, seq("\xf0\x9f\x98\x80", 3), 0);
    CHECK_EQ_U64(t, seq("\xc3\xa9", 2), 2);
    CHECK_EQ_U64(t, seq("\xe2\x82\xac", 3), 3);
    CHECK_EQ_U64(t, seq("\xf0\x9f\x98\x80", 4), 4);
    CHECK_EQ_U64(t, seq("\xf4\x8f\xbf\xbf", 3), 0);
}

static void t_n_limits(ctest_t *t) {
    CHECK_EQ_U64(t, seq("a", 1), 1);
    CHECK_EQ_U64(t, seq("abc", 1), 1);
    CHECK_EQ_U64(t, seq("\xc3\xa9", 100), 2);
    CHECK_EQ_U64(t, seq("\xe2\x82\xac", 100), 3);
    CHECK_EQ_U64(t, seq("\xf0\x9f\x98\x80", 100), 4);
    CHECK_EQ_U64(t, seq("\xf0\x9f\x98\x80", SIZE_MAX), 4);
    CHECK_EQ_U64(t, seq("\x80", SIZE_MAX), 0);
}

/* Exact-size arrays: a read beyond n would be a stack overflow under the sanitizer build. */
static void t_no_read_beyond_n(ctest_t *t) {
    const unsigned char one[1] = {0xE2};
    const unsigned char two[2] = {0xE2, 0x82};
    const unsigned char three[3] = {0xF0, 0x9F, 0x98};
    const unsigned char fine[2] = {0xC3, 0xA9};
    CHECK_EQ_U64(t, json_utf8_seq_len(one, 1), 0);
    CHECK_EQ_U64(t, json_utf8_seq_len(two, 2), 0);
    CHECK_EQ_U64(t, json_utf8_seq_len(three, 3), 0);
    CHECK_EQ_U64(t, json_utf8_seq_len(fine, 2), 2);
    CHECK_EQ_U64(t, json_utf8_seq_len(&one[0], 1), 0);
}

static void check_second_range(ctest_t *t, unsigned lead, unsigned lo, unsigned hi) {
    unsigned char b[4] = {(unsigned char)lead, 0, 0x80, 0x80};
    size_t len = lead < 0xF0u ? 3 : 4;
    for (unsigned v = 0; v < 0x100u; v++) {
        b[1] = (unsigned char)v;
        CHECK_EQ_U64(t, json_utf8_seq_len(b, len), (v >= lo && v <= hi) ? len : 0);
    }
}

static void t_continuation_positions(ctest_t *t) {
    static const unsigned char base[3][4] = {{0xC2, 0x80, 0, 0}, {0xE1, 0x80, 0x80, 0}, {0xF1, 0x80, 0x80, 0x80}};
    for (unsigned len = 2; len <= 4; len++) {
        for (unsigned pos = 1; pos < len; pos++) {
            for (unsigned v = 0; v < 0x100u; v++) {
                unsigned char b[4];
                memcpy(b, base[len - 2], 4);
                b[pos] = (unsigned char)v;
                CHECK_EQ_U64(t, json_utf8_seq_len(b, len), (v >= 0x80u && v <= 0xBFu) ? len : 0);
            }
        }
    }
    check_second_range(t, 0xE0, 0xA0u, 0xBFu);
    check_second_range(t, 0xED, 0x80u, 0x9Fu);
    check_second_range(t, 0xF0, 0x90u, 0xBFu);
    check_second_range(t, 0xF4, 0x80u, 0x8Fu);
}

static size_t encode_utf8(uint32_t cp, unsigned char b[4]) {
    if (cp < 0x80u) { b[0] = (unsigned char)cp; return 1; }
    if (cp < 0x800u) {
        b[0] = (unsigned char)(0xC0u | (cp >> 6));
        b[1] = (unsigned char)(0x80u | (cp & 0x3Fu));
        return 2;
    }
    if (cp < 0x10000u) {
        b[0] = (unsigned char)(0xE0u | (cp >> 12));
        b[1] = (unsigned char)(0x80u | ((cp >> 6) & 0x3Fu));
        b[2] = (unsigned char)(0x80u | (cp & 0x3Fu));
        return 3;
    }
    b[0] = (unsigned char)(0xF0u | (cp >> 18));
    b[1] = (unsigned char)(0x80u | ((cp >> 12) & 0x3Fu));
    b[2] = (unsigned char)(0x80u | ((cp >> 6) & 0x3Fu));
    b[3] = (unsigned char)(0x80u | (cp & 0x3Fu));
    return 4;
}

static unsigned check_one_codepoint(uint32_t cp) {
    unsigned char b[4];
    size_t len = encode_utf8(cp, b);
    if (cp >= 0xD800u && cp <= 0xDFFFu) return json_utf8_seq_len(b, len) != 0 ? 1u : 0u;
    unsigned bad = json_utf8_seq_len(b, len) != len ? 1u : 0u;
    if (len > 1 && json_utf8_seq_len(b, len - 1) != 0) bad++;
    return bad;
}

static void t_every_codepoint(ctest_t *t) {
    unsigned bad_cnt = 0;
    for (uint32_t cp = 0; cp <= 0x10FFFFu; cp++) bad_cnt += check_one_codepoint(cp);
    CHECK_EQ_U64(t, bad_cnt, 0);
}

static unsigned long check_pair_lengths(unsigned a, unsigned b) {
    unsigned char s[2] = {(unsigned char)a, (unsigned char)b};
    unsigned long bad = 0;
    for (unsigned n = 1; n <= 2; n++) bad += json_utf8_seq_len(s, n) != ref_len(s, n) ? 1u : 0u;
    return bad;
}

static void t_exhaustive_1_2(ctest_t *t) {
    unsigned long bad_cnt = 0;
    for (unsigned a = 0; a < 0x100u; a++) {
        for (unsigned b = 0; b < 0x100u; b++) bad_cnt += check_pair_lengths(a, b);
    }
    CHECK_EQ_U64(t, bad_cnt, 0);
}

static uint64_t g_rng;
static uint32_t rnd(void) {
    uint64_t z = (g_rng += 0x9E3779B97F4A7C15ull);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return (uint32_t)((z ^ (z >> 31)) >> 16);
}

/* Boundary-heavy bytes for the positions past the second. */
static const unsigned char edge[] = {0x00, 0x41, 0x7F, 0x80, 0x81, 0x9F, 0xA0, 0xBE, 0xBF, 0xC0, 0xC2, 0xFF};

static unsigned long check_edge_3(unsigned a, unsigned b, unsigned long *cnt) {
    unsigned long bad = 0;
    for (size_t i = 0; i < sizeof edge; i++) {
        unsigned char s[3] = {(unsigned char)a, (unsigned char)b, edge[i]};
        for (unsigned n = 1; n <= 3; n++) {
            (*cnt)++;
            bad += json_utf8_seq_len(s, n) != ref_len(s, n) ? 1u : 0u;
        }
    }
    return bad;
}

static void t_sample_3(ctest_t *t) {
    unsigned long bad_cnt = 0, cnt = 0;
    for (unsigned a = 0; a < 0x100u; a++) {
        for (unsigned b = 0; b < 0x100u; b++) {
            bad_cnt += check_edge_3(a, b, &cnt);
        }
    }
    g_rng = 3;
    for (unsigned i = 0; i < 200000u; i++) {
        uint32_t r = rnd();
        unsigned char s[3] = {(unsigned char)(0xE0u | (r & 0x0Fu)), (unsigned char)(rnd() & 0xFFu),
                              (unsigned char)(rnd() & 0xFFu)};
        if (((r >> 8) & 3u) == 0) {
            s[0] = (unsigned char)(r >> 12);
        }
        cnt++;
        bad_cnt += json_utf8_seq_len(s, 3) != ref_len(s, 3) ? 1u : 0u;
    }
    CHECK(t, cnt > 100000);
    CHECK_EQ_U64(t, bad_cnt, 0);
}

static unsigned long check_edge_4_tail(unsigned char s[4], unsigned long *cnt) {
    unsigned long bad = 0;
    for (size_t j = 0; j < sizeof edge; j += 2) {
        s[3] = edge[j];
        for (unsigned n = 1; n <= 4; n++) {
            (*cnt)++;
            bad += json_utf8_seq_len(s, n) != ref_len(s, n) ? 1u : 0u;
        }
    }
    return bad;
}

static unsigned long check_edge_4(unsigned a, unsigned b, unsigned long *cnt) {
    unsigned long bad = 0;
    for (size_t i = 0; i < sizeof edge; i++) {
        unsigned char s[4] = {(unsigned char)a, (unsigned char)b, edge[i], 0};
        bad += check_edge_4_tail(s, cnt);
    }
    return bad;
}

static unsigned long check_rand_4(void) {
    uint32_t r = rnd();
    unsigned char s[4] = {(unsigned char)(0xF0u | (r & 0x07u)), (unsigned char)(rnd() & 0xFFu),
                          (unsigned char)(0x80u | (rnd() & 0x3Fu)), (unsigned char)(0x80u | (rnd() & 0x3Fu))};
    if (((r >> 8) & 7u) == 0) s[2] = (unsigned char)rnd();
    if (((r >> 12) & 7u) == 0) s[3] = (unsigned char)rnd();
    if (((r >> 16) & 15u) == 0) s[0] = (unsigned char)(r >> 4);
    return json_utf8_seq_len(s, 4) != ref_len(s, 4) ? 1u : 0u;
}

static void t_sample_4(ctest_t *t) {
    unsigned long bad_cnt = 0, cnt = 0;
    for (unsigned a = 0; a < 0x100u; a++) {
        for (unsigned b = 0; b < 0x100u; b += (b < 0x70u || b > 0xC8u) ? 7u : 1u) bad_cnt += check_edge_4(a, b, &cnt);
    }
    g_rng = 4;
    for (unsigned i = 0; i < 200000u; i++) { cnt++; bad_cnt += check_rand_4(); }
    CHECK(t, cnt > 100000);
    CHECK_EQ_U64(t, bad_cnt, 0);
}

static const uint32_t ignorable_ranges[][2] = {
    {0xAD, 0xAD}, {0x34F, 0x34F}, {0x61C, 0x61C}, {0x115F, 0x1160}, {0x17B4, 0x17B5}, {0x180B, 0x180D},
    {0x180E, 0x180E}, {0x180F, 0x180F}, {0x200B, 0x200F}, {0x202A, 0x202E}, {0x2060, 0x2064}, {0x2065, 0x2065},
    {0x2066, 0x206F}, {0x3164, 0x3164}, {0xFE00, 0xFE0F}, {0xFEFF, 0xFEFF}, {0xFFA0, 0xFFA0}, {0xFFF0, 0xFFF8},
    {0x1BCA0, 0x1BCA3}, {0x1D173, 0x1D17A}, {0xE0000, 0xE0000}, {0xE0001, 0xE0001}, {0xE0002, 0xE001F},
    {0xE0020, 0xE007F}, {0xE0080, 0xE00FF}, {0xE0100, 0xE01EF}, {0xE01F0, 0xE0FFF}};

static const uint32_t other_hidden_ranges[][2] = {{0x80, 0x9F}, {0x2028, 0x2029}, {0xFFF9, 0xFFFB}};

static size_t encode(uint32_t point, unsigned char *bytes) {
    size_t len = point < 0x80u ? 1u : point < 0x800u ? 2u : point < 0x10000u ? 3u : 4u;
    for (size_t k = len; k > 1u; k--) {
        bytes[k - 1u] = (unsigned char)(0x80u | (point & 0x3Fu));
        point >>= 6;
    }
    bytes[0] = (unsigned char)(len == 1u ? point : (0xF00u >> len) | point);
    return len;
}

static bool listed_in(const uint32_t ranges[][2], size_t count, uint32_t point) {
    for (size_t i = 0; i < count; i++) {
        if (point >= ranges[i][0] && point <= ranges[i][1]) return true;
    }
    return false;
}

static bool listed(uint32_t point) {
    return listed_in(ignorable_ranges, sizeof ignorable_ranges / sizeof ignorable_ranges[0], point) ||
           listed_in(other_hidden_ranges, sizeof other_hidden_ranges / sizeof other_hidden_ranges[0], point);
}

static void t_hidden_characters(ctest_t *t) {
    unsigned char bytes[4];
    uint32_t wrong = 0;
    uint32_t ignorable = 0;
    for (uint32_t point = 0; point <= 0x10FFFFu; point++) {
        if (point >= 0xD800u && point <= 0xDFFFu) continue;
        size_t len = encode(point, bytes);
        if (json_utf8_hidden(bytes, len) != listed(point)) wrong++;
        if (listed_in(ignorable_ranges, sizeof ignorable_ranges / sizeof ignorable_ranges[0], point)) ignorable++;
    }
    CHECK_EQ_U64(t, wrong, 0);
    CHECK_EQ_U64(t, ignorable, 4174);
    CHECK(t, !json_utf8_hidden(bytes, 0));
}

static const char *kept_of(const char *text) {
    static char kept[128];
    const unsigned char *bytes = (const unsigned char *)text;
    size_t len = strlen(text);
    size_t used = 0;
    for (size_t at = 0; at < len;) {
        size_t size = json_utf8_seq_len(bytes + at, len - at);
        if (size == 0u || size > sizeof kept - 1u - used) return "bad text";
        if (!json_utf8_hidden(bytes + at, size) || json_utf8_in_emoji(bytes, len, at)) {
            memcpy(kept + used, text + at, size);
            used += size;
        }
        at += size;
    }
    kept[used] = '\0';
    return kept;
}

static void t_emoji_stay_whole(ctest_t *t) {
    static const char *const whole[] = {
        "Party \u2764\uFE0F", "\u2764\uFE0F!", "\U0001F468\u200D\U0001F469\u200D\U0001F467", "\u2764\uFE0F\u200D\U0001F525",
        "\U0001F469\U0001F3FD\u200D\U0001F680", "\U0001F3F3\uFE0F\u200D\U0001F308 Night"};
    for (size_t i = 0; i < sizeof whole / sizeof whole[0]; i++) CHECK_EQ_STR(t, kept_of(whole[i]), whole[i]);
}

static void t_emoji_signs_elsewhere_stay_hidden(ctest_t *t) {
    static const char *const pairs[][2] = {
        {"a\uFE0Fb", "ab"}, {"\uFE0F", ""}, {"\u200D", ""}, {"1\uFE0F", "1"}, {"\u0416\uFE0F", "\u0416"}, {" \uFE0F", " "},
        {"\uFE0F\uFE0F\uFE0F\uFE0F\uFE0F\uFE0F\uFE0F\uFE0F\uFE0F\uFE0F", ""},
        {"\u2764\uFE0F\uFE0F\uFE0F\uFE0F\uFE0F\uFE0F\uFE0F\uFE0F\uFE0F\uFE0F", "\u2764\uFE0F"},
        {"\u2764\uFE0F\uFE0F\u200D\U0001F469", "\u2764\uFE0F\U0001F469"},
        {"\U0001F469\u200D\u200D\U0001F469", "\U0001F469\U0001F469"}, {"\U0001F469\u200D", "\U0001F469"},
        {"\U0001F469\u200Da", "\U0001F469a"}, {"a\u200D\U0001F469", "a\U0001F469"}, {"a\uFE0F\u200D\U0001F469", "a\U0001F469"},
        {"\u2764\u200B\uFE0F", "\u2764"}, {"\u2764\uFE0E", "\u2764"}, {"\u2764\U000E0041", "\u2764"}};
    for (size_t i = 0; i < sizeof pairs / sizeof pairs[0]; i++) CHECK_EQ_STR(t, kept_of(pairs[i][0]), pairs[i][1]);
}

static void t_emoji_cut_anywhere_reads_only_the_text(ctest_t *t) {
    static const char family[] = "\U0001F468\u200D\U0001F469\u200D\U0001F467";
    unsigned char room[sizeof family];
    uint32_t found = 0;
    for (size_t len = 0; len < sizeof family; len++) {
        for (size_t from = 0; from <= len; from++) {
            unsigned char *text = room + sizeof room - (len - from);
            memcpy(text, family + from, len - from);
            for (size_t at = 0; at <= len - from; at++) found += json_utf8_in_emoji(text, len - from, at) ? 1u : 0u;
        }
    }
    CHECK_EQ_U64(t, found, 16);
}

CTEST_SUITE("jutf8",
            {"ascii", t_ascii},
            {"lead_bytes_alone", t_lead_bytes_alone},
            {"bad_leads", t_bad_leads},
            {"two_byte", t_two_byte},
            {"three_byte", t_three_byte},
            {"surrogates", t_surrogates},
            {"four_byte", t_four_byte},
            {"truncated", t_truncated},
            {"n_limits", t_n_limits},
            {"no_read_beyond_n", t_no_read_beyond_n},
            {"continuation_positions", t_continuation_positions},
            {"every_codepoint", t_every_codepoint},
            {"exhaustive_1_2", t_exhaustive_1_2},
            {"sample_3", t_sample_3},
            {"sample_4", t_sample_4},
            {"hidden_characters", t_hidden_characters},
            {"emoji_stay_whole", t_emoji_stay_whole},
            {"emoji_signs_elsewhere_stay_hidden", t_emoji_signs_elsewhere_stay_hidden},
            {"emoji_cut_anywhere_reads_only_the_text", t_emoji_cut_anywhere_reads_only_the_text})
