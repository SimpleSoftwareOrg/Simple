/* Tests for jutf8.h: json_utf8_seq_len returns the length (1..4) of the valid UTF-8 sequence at p[0] within n bytes,
 * and 0 for a malformed, truncated, overlong, surrogate (U+D800..DFFF) or above-U+10FFFF sequence. Checked by named
 * cases for every class and against a test-local reference decoder (exhaustive for 1- and 2-byte inputs, a large
 * deterministic sample for 3- and 4-byte inputs). Public header only. */
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/jutf8/jutf8.h"
#include "ctest/ctest.h"

/* Reference: decode the code point the standard way (RFC 3629) from the first `n` bytes of b. */
static size_t ref_len(const unsigned char *b, size_t n) {
    uint32_t cp, min;
    size_t len, i;
    if (b[0] < 0x80u) {
        return 1;
    } else if ((b[0] & 0xE0u) == 0xC0u) {
        len = 2;
        cp = b[0] & 0x1Fu;
        min = 0x80u;
    } else if ((b[0] & 0xF0u) == 0xE0u) {
        len = 3;
        cp = b[0] & 0x0Fu;
        min = 0x800u;
    } else if ((b[0] & 0xF8u) == 0xF0u) {
        len = 4;
        cp = b[0] & 0x07u;
        min = 0x10000u;
    } else {
        return 0;
    }
    if (n < len) {
        return 0;
    }
    for (i = 1; i < len; i++) {
        if ((b[i] & 0xC0u) != 0x80u) {
            return 0;
        }
        cp = (cp << 6) | (b[i] & 0x3Fu);
    }
    if (cp < min || cp > 0x10FFFFu || (cp >= 0xD800u && cp <= 0xDFFFu)) {
        return 0;
    }
    return len;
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

static void t_continuation_positions(ctest_t *t) {
    /* For each length, every position past the lead takes every byte value in turn; only 0x80..0xBF keeps a
     * sequence valid, and the ranges 0xA0..0xBF (after E0), 0x80..0x9F (after ED), 0x90..0xBF (after F0) and
     * 0x80..0x8F (after F4) are checked in the second position. */
    static const unsigned char base[3][4] = {{0xC2, 0x80, 0, 0}, {0xE1, 0x80, 0x80, 0}, {0xF1, 0x80, 0x80, 0x80}};
    unsigned len, pos, v;
    for (len = 2; len <= 4; len++) {
        for (pos = 1; pos < len; pos++) {
            for (v = 0; v < 0x100u; v++) {
                unsigned char b[4];
                memcpy(b, base[len - 2], 4);
                b[pos] = (unsigned char)v;
                CHECK_EQ_U64(t, json_utf8_seq_len(b, len), (v >= 0x80u && v <= 0xBFu) ? len : 0);
            }
        }
    }
    for (v = 0; v < 0x100u; v++) {
        unsigned char e0[3] = {0xE0, (unsigned char)v, 0x80}, ed[3] = {0xED, (unsigned char)v, 0x80};
        unsigned char f0[4] = {0xF0, (unsigned char)v, 0x80, 0x80}, f4[4] = {0xF4, (unsigned char)v, 0x80, 0x80};
        CHECK_EQ_U64(t, json_utf8_seq_len(e0, 3), (v >= 0xA0u && v <= 0xBFu) ? 3 : 0);
        CHECK_EQ_U64(t, json_utf8_seq_len(ed, 3), (v >= 0x80u && v <= 0x9Fu) ? 3 : 0);
        CHECK_EQ_U64(t, json_utf8_seq_len(f0, 4), (v >= 0x90u && v <= 0xBFu) ? 4 : 0);
        CHECK_EQ_U64(t, json_utf8_seq_len(f4, 4), (v >= 0x80u && v <= 0x8Fu) ? 4 : 0);
    }
}

static void t_every_codepoint(ctest_t *t) {
    /* Encode each scalar value and check the length; encode non-scalars and check rejection. */
    uint32_t cp;
    unsigned bad_cnt = 0;
    for (cp = 0; cp <= 0x10FFFFu; cp++) {
        unsigned char b[4];
        size_t len;
        if (cp < 0x80u) {
            b[0] = (unsigned char)cp;
            len = 1;
        } else if (cp < 0x800u) {
            b[0] = (unsigned char)(0xC0u | (cp >> 6));
            b[1] = (unsigned char)(0x80u | (cp & 0x3Fu));
            len = 2;
        } else if (cp < 0x10000u) {
            b[0] = (unsigned char)(0xE0u | (cp >> 12));
            b[1] = (unsigned char)(0x80u | ((cp >> 6) & 0x3Fu));
            b[2] = (unsigned char)(0x80u | (cp & 0x3Fu));
            len = 3;
        } else {
            b[0] = (unsigned char)(0xF0u | (cp >> 18));
            b[1] = (unsigned char)(0x80u | ((cp >> 12) & 0x3Fu));
            b[2] = (unsigned char)(0x80u | ((cp >> 6) & 0x3Fu));
            b[3] = (unsigned char)(0x80u | (cp & 0x3Fu));
            len = 4;
        }
        if (cp >= 0xD800u && cp <= 0xDFFFu) {
            if (json_utf8_seq_len(b, len) != 0) bad_cnt++;
        } else {
            if (json_utf8_seq_len(b, len) != len) bad_cnt++;
            if (len > 1 && json_utf8_seq_len(b, len - 1) != 0) bad_cnt++;
        }
    }
    CHECK_EQ_U64(t, bad_cnt, 0);
}

static void t_exhaustive_1_2(ctest_t *t) {
    unsigned a, b, n;
    unsigned long bad_cnt = 0;
    for (a = 0; a < 0x100u; a++) {
        for (b = 0; b < 0x100u; b++) {
            unsigned char s[2];
            s[0] = (unsigned char)a;
            s[1] = (unsigned char)b;
            for (n = 1; n <= 2; n++) {
                if (json_utf8_seq_len(s, n) != ref_len(s, n)) bad_cnt++;
            }
        }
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

static void t_sample_3(ctest_t *t) {
    unsigned a, b, i, n;
    unsigned long bad_cnt = 0, cnt = 0;
    for (a = 0; a < 0x100u; a++) {
        for (b = 0; b < 0x100u; b++) {
            for (i = 0; i < sizeof edge; i++) {
                unsigned char s[3];
                s[0] = (unsigned char)a;
                s[1] = (unsigned char)b;
                s[2] = edge[i];
                for (n = 1; n <= 3; n++) {
                    cnt++;
                    if (json_utf8_seq_len(s, n) != ref_len(s, n)) bad_cnt++;
                }
            }
        }
    }
    g_rng = 3;
    for (i = 0; i < 200000u; i++) {
        unsigned char s[3];
        uint32_t r = rnd();
        s[0] = (unsigned char)(0xE0u | (r & 0x0Fu)); /* 3-byte leads, the interesting ones */
        s[1] = (unsigned char)(rnd() & 0xFFu);
        s[2] = (unsigned char)(rnd() & 0xFFu);
        if (((r >> 8) & 3u) == 0) s[0] = (unsigned char)(r >> 12);
        cnt++;
        if (json_utf8_seq_len(s, 3) != ref_len(s, 3)) bad_cnt++;
    }
    CHECK(t, cnt > 100000);
    CHECK_EQ_U64(t, bad_cnt, 0);
}

static void t_sample_4(ctest_t *t) {
    unsigned a, b, i, j, n;
    unsigned long bad_cnt = 0, cnt = 0;
    for (a = 0; a < 0x100u; a++) {
        for (b = 0; b < 0x100u; b += (b < 0x70u || b > 0xC8u) ? 7u : 1u) {
            for (i = 0; i < sizeof edge; i++) {
                for (j = 0; j < sizeof edge; j += 2) {
                    unsigned char s[4];
                    s[0] = (unsigned char)a;
                    s[1] = (unsigned char)b;
                    s[2] = edge[i];
                    s[3] = edge[j];
                    for (n = 1; n <= 4; n++) {
                        cnt++;
                        if (json_utf8_seq_len(s, n) != ref_len(s, n)) bad_cnt++;
                    }
                }
            }
        }
    }
    g_rng = 4;
    for (i = 0; i < 200000u; i++) {
        unsigned char s[4];
        uint32_t r = rnd();
        s[0] = (unsigned char)(0xF0u | (r & 0x07u));
        s[1] = (unsigned char)(rnd() & 0xFFu);
        s[2] = (unsigned char)(0x80u | (rnd() & 0x3Fu));
        s[3] = (unsigned char)(0x80u | (rnd() & 0x3Fu));
        if (((r >> 8) & 7u) == 0) s[2] = (unsigned char)rnd();
        if (((r >> 12) & 7u) == 0) s[3] = (unsigned char)rnd();
        if (((r >> 16) & 15u) == 0) s[0] = (unsigned char)(r >> 4);
        cnt++;
        if (json_utf8_seq_len(s, 4) != ref_len(s, 4)) bad_cnt++;
    }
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

static json_utf8_blank_kind listed_blank(uint32_t point) {
    static const uint32_t wide[] = {0x09, 0x0A, 0x0D, 0x20, 0xA0, 0x1680, 0x2000, 0x2001, 0x2002, 0x2003, 0x2004, 0x2007, 0x3000};
    static const uint32_t narrow[] = {0x2005, 0x2006, 0x2008, 0x2009, 0x200A, 0x202F, 0x205F, 0x2800};
    for (size_t k = 0; k < sizeof wide / sizeof wide[0]; k++) {
        if (wide[k] == point) return JSON_UTF8_BLANK_WIDE;
    }
    for (size_t k = 0; k < sizeof narrow / sizeof narrow[0]; k++) {
        if (narrow[k] == point) return JSON_UTF8_BLANK_NARROW;
    }
    return JSON_UTF8_NOT_BLANK;
}

static void t_blank_characters(ctest_t *t) {
    unsigned char bytes[4];
    uint32_t wrong = 0;
    for (uint32_t point = 0; point <= 0x10FFFFu; point++) {
        if (point >= 0xD800u && point <= 0xDFFFu) continue;
        size_t len = encode(point, bytes);
        if (json_utf8_blank(bytes, len) != listed_blank(point)) wrong++;
    }
    CHECK_EQ_U64(t, wrong, 0);
    CHECK_EQ_U64(t, json_utf8_blank(bytes, 0), JSON_UTF8_NOT_BLANK);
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
            {"emoji_cut_anywhere_reads_only_the_text", t_emoji_cut_anywhere_reads_only_the_text},
            {"blank_characters", t_blank_characters})
