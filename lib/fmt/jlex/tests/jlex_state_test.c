#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/jlex/jlex.h"

#define NELEM(a) (sizeof(a) / sizeof((a)[0]))
#define BIG SIZE_MAX
#define SCR 64u
#define GUARD 0x5A
#define GMAX 12u

static unsigned char g_scr[SCR];
static char g_doc[2 * SCR];
static unsigned char g_want[SCR];

typedef struct tail_t {
    const char *in;
    const char *out;
    size_t dec;
} tail_t;

typedef struct fill_case_t {
    size_t length;
    size_t capacity;
    size_t max_string;
    jlex_res_t expected;
} fill_case_t;

static const tail_t k_tails[] = {
    {"z", "z", 1},
    {"\\n", "\n", 1},
    {"\\u0041", "A", 1},
    {"\xc3\xa9", "\xc3\xa9", 2},
    {"\\u00e9", "\xc3\xa9", 2},
    {"\xe2\x82\xac", "\xe2\x82\xac", 3},
    {"\\u20ac", "\xe2\x82\xac", 3},
    {"\xf0\x9f\x98\x80", "\xf0\x9f\x98\x80", 4},
    {"\\ud83d\\ude00", "\xf0\x9f\x98\x80", 4},
};

static void begin_unit(jlex_t *lx, const char *doc, uint64_t base, jlex_res_t *r) {
    unsigned char c = (unsigned char)doc[0];
    *r = JLEX_MORE;
    if (c == '"') {
        jlex_str(lx, base);
    } else if (c == '-' || (c >= '0' && c <= '9')) {
        *r = jlex_num(lx, c, base);
    } else {
        jlex_lit(lx, c, base);
    }
}

static void check_more_str(ctest_t *t, jlex_t *lx) {
    jlex_str(lx, 5);
    CHECK(t, jlex_active(lx));
    CHECK_EQ_I64(t, jlex_byte(lx, 'a', 6), JLEX_MORE);
    CHECK(t, jlex_active(lx));
    CHECK_EQ_I64(t, jlex_byte(lx, '\\', 7), JLEX_MORE);
    CHECK_EQ_I64(t, jlex_byte(lx, 'u', 8), JLEX_MORE);
    CHECK_EQ_I64(t, jlex_byte(lx, '0', 9), JLEX_MORE);
    CHECK_EQ_I64(t, jlex_byte(lx, '0', 10), JLEX_MORE);
    CHECK_EQ_I64(t, jlex_byte(lx, '4', 11), JLEX_MORE);
    CHECK(t, jlex_active(lx));
    CHECK_EQ_I64(t, jlex_byte(lx, '2', 12), JLEX_MORE);
    CHECK_EQ_I64(t, jlex_byte(lx, '"', 13), JLEX_STR);
    CHECK(t, !jlex_active(lx));
    CHECK_EQ_U64(t, jlex_text(lx).len, 2);
    CHECK_EQ_MEM(t, jlex_text(lx).ptr, 2, "aB", 2);
    CHECK_EQ_U64(t, jlex_off(lx), 5);
}

static void check_more_num(ctest_t *t, jlex_t *lx) {
    CHECK_EQ_I64(t, jlex_num(lx, '1', 20), JLEX_MORE);
    CHECK(t, jlex_active(lx));
    CHECK_EQ_I64(t, jlex_byte(lx, '2', 21), JLEX_MORE);
    CHECK(t, jlex_active(lx));
    CHECK_EQ_I64(t, jlex_byte(lx, ']', 22), JLEX_NUM);
    CHECK(t, !jlex_active(lx));
    CHECK_EQ_U64(t, jlex_off(lx), 20);
    CHECK_EQ_U64(t, jlex_text(lx).len, 2);
    CHECK_EQ_MEM(t, jlex_text(lx).ptr, 2, "12", 2);
}

static void check_more_lit(ctest_t *t, jlex_t *lx) {
    jlex_lit(lx, 't', 30);
    CHECK(t, jlex_active(lx));
    CHECK_EQ_I64(t, jlex_byte(lx, 'r', 31), JLEX_MORE);
    CHECK_EQ_I64(t, jlex_byte(lx, 'u', 32), JLEX_MORE);
    CHECK(t, jlex_active(lx));
    CHECK_EQ_I64(t, jlex_byte(lx, 'e', 33), JLEX_TRUE);
    CHECK(t, !jlex_active(lx));
    CHECK_EQ_U64(t, jlex_off(lx), 30);
}

static void t_more_and_active(ctest_t *t) {
    jlex_t lx;
    jlex_init(&lx, g_scr, SCR, BIG);
    CHECK(t, !jlex_active(&lx));
    check_more_str(t, &lx);
    check_more_num(t, &lx);
    check_more_lit(t, &lx);
}

static void check_reused_strings(ctest_t *t, jlex_t *lx) {
    jlex_str(lx, 0);
    CHECK_EQ_I64(t, jlex_byte(lx, 'a', 1), JLEX_MORE);
    CHECK_EQ_I64(t, jlex_byte(lx, 'b', 2), JLEX_MORE);
    CHECK_EQ_I64(t, jlex_byte(lx, '"', 3), JLEX_STR);
    CHECK_EQ_U64(t, jlex_text(lx).len, 2);
    jlex_str(lx, 10);
    CHECK_EQ_I64(t, jlex_byte(lx, 'c', 11), JLEX_MORE);
    CHECK_EQ_I64(t, jlex_byte(lx, 'd', 12), JLEX_MORE);
    CHECK_EQ_I64(t, jlex_byte(lx, 'e', 13), JLEX_MORE);
    CHECK_EQ_I64(t, jlex_byte(lx, 'f', 14), JLEX_MORE);
    CHECK_EQ_I64(t, jlex_byte(lx, '"', 15), JLEX_STR);
    CHECK_EQ_U64(t, jlex_text(lx).len, 4);
    CHECK_EQ_MEM(t, jlex_text(lx).ptr, 4, "cdef", 4);
    CHECK_EQ_U64(t, jlex_off(lx), 10);
}

static void check_reused_num_and_lits(ctest_t *t, jlex_t *lx) {
    jlex_res_t r = jlex_num(lx, '-', 20);
    CHECK_EQ_I64(t, r, JLEX_MORE);
    CHECK_EQ_I64(t, jlex_byte(lx, '7', 21), JLEX_MORE);
    CHECK_EQ_I64(t, jlex_end(lx, 22), JLEX_NUM);
    CHECK_EQ_U64(t, jlex_text(lx).len, 2);
    CHECK_EQ_MEM(t, jlex_text(lx).ptr, 2, "-7", 2);
    CHECK_EQ_U64(t, jlex_off(lx), 20);
    jlex_lit(lx, 'n', 30);
    CHECK_EQ_I64(t, jlex_byte(lx, 'u', 31), JLEX_MORE);
    CHECK_EQ_I64(t, jlex_byte(lx, 'l', 32), JLEX_MORE);
    CHECK_EQ_I64(t, jlex_byte(lx, 'l', 33), JLEX_NULL);
    jlex_lit(lx, 'f', 40);
    CHECK_EQ_I64(t, jlex_byte(lx, 'a', 41), JLEX_MORE);
    CHECK_EQ_I64(t, jlex_byte(lx, 'l', 42), JLEX_MORE);
    CHECK_EQ_I64(t, jlex_byte(lx, 's', 43), JLEX_MORE);
    CHECK_EQ_I64(t, jlex_byte(lx, 'e', 44), JLEX_FALSE);
    CHECK_EQ_U64(t, jlex_off(lx), 40);
    jlex_str(lx, 50);
    CHECK_EQ_I64(t, jlex_byte(lx, '"', 51), JLEX_STR);
    CHECK_EQ_U64(t, jlex_text(lx).len, 0);
    CHECK_EQ_U64(t, jlex_off(lx), 50);
}

static void t_one_scanner_many_units(ctest_t *t) {
    jlex_t lx;
    jlex_init(&lx, g_scr, 4, BIG);
    check_reused_strings(t, &lx);
    check_reused_num_and_lits(t, &lx);
}

static void t_reinit_after_an_error(ctest_t *t) {
    jlex_t lx;
    jlex_init(&lx, g_scr, 2, BIG);
    jlex_str(&lx, 0);
    CHECK_EQ_I64(t, jlex_byte(&lx, 'a', 1), JLEX_MORE);
    CHECK_EQ_I64(t, jlex_byte(&lx, 'b', 2), JLEX_MORE);
    CHECK_EQ_I64(t, jlex_byte(&lx, 'c', 3), JLEX_ERR);
    CHECK_EQ_I64(t, jlex_err(&lx), JLEX_E_NOMEM);
    CHECK_EQ_U64(t, jlex_off(&lx), 0);
    jlex_init(&lx, g_scr, SCR, 3);
    CHECK(t, !jlex_active(&lx));
    jlex_str(&lx, 7);
    CHECK_EQ_I64(t, jlex_byte(&lx, 'a', 8), JLEX_MORE);
    CHECK_EQ_I64(t, jlex_byte(&lx, 'b', 9), JLEX_MORE);
    CHECK_EQ_I64(t, jlex_byte(&lx, 'c', 10), JLEX_MORE);
    CHECK_EQ_I64(t, jlex_byte(&lx, 'd', 11), JLEX_ERR);
    CHECK_EQ_I64(t, jlex_err(&lx), JLEX_E_LIMIT);
    CHECK_EQ_U64(t, jlex_off(&lx), 7);
    jlex_init(&lx, g_scr, SCR, BIG);
    jlex_str(&lx, 0);
    CHECK_EQ_I64(t, jlex_byte(&lx, 'z', 1), JLEX_MORE);
    CHECK_EQ_I64(t, jlex_byte(&lx, '"', 2), JLEX_STR);
    CHECK_EQ_U64(t, jlex_text(&lx).len, 1);
    CHECK_EQ_MEM(t, jlex_text(&lx).ptr, 1, "z", 1);
}

static void t_text_is_the_decoded_bytes(ctest_t *t) {
    jlex_t lx;
    core_str_t s;
    static const char in[] = "a\\u0000b\\n\xc3\xa9\"";
    size_t i;
    jlex_res_t r = JLEX_MORE;
    jlex_init(&lx, g_scr, SCR, BIG);
    jlex_str(&lx, 0);
    for (i = 0; i < sizeof in - 1 && r == JLEX_MORE; i++) {
        r = jlex_byte(&lx, (unsigned char)in[i], i + 1);
    }
    CHECK_EQ_I64(t, r, JLEX_STR);
    s = jlex_text(&lx);
    CHECK_EQ_U64(t, s.len, 6);
    CHECK_EQ_MEM(t, s.ptr, 6, "a\0b\n\xc3\xa9", 6);
}

static jlex_res_t feed_doc(jlex_t *lx, size_t n) {
    jlex_res_t r;
    size_t i;
    begin_unit(lx, g_doc, 0, &r);
    for (i = 1; r == JLEX_MORE && jlex_active(lx) && i < n; i++) {
        r = jlex_byte(lx, (unsigned char)g_doc[i], i);
    }
    if (r == JLEX_MORE && jlex_active(lx)) {
        r = jlex_end(lx, n);
    }
    return r;
}

static bool guard_from(size_t from) {
    size_t i;
    for (i = from; i < SCR; i++) {
        if (g_scr[i] != GUARD) return false;
    }
    return true;
}

static size_t build_str(const tail_t *tl, size_t k) {
    size_t pos = 0, i, tn = strlen(tl->in);
    g_doc[pos++] = '"';
    for (i = 0; i + tl->dec < k; i++) {
        g_doc[pos++] = 'a';
        g_want[i] = 'a';
    }
    memcpy(g_doc + pos, tl->in, tn);
    memcpy(g_want + i, tl->out, tl->dec);
    pos += tn;
    g_doc[pos++] = '"';
    return pos;
}

static void check_fill(ctest_t *t, fill_case_t item) {
    jlex_t lx;
    jlex_res_t r;
    memset(g_scr, GUARD, SCR);
    jlex_init(&lx, g_scr, item.capacity, item.max_string);
    r = feed_doc(&lx, item.length);
    CHECK_EQ_I64(t, r, item.expected);
    if (r == item.expected && item.expected != JLEX_ERR) {
        CHECK_EQ_U64(t, jlex_text(&lx).len, item.capacity);
        CHECK_EQ_MEM(t, jlex_text(&lx).ptr, item.capacity, g_want, item.capacity);
        CHECK(t, !jlex_active(&lx));
    }
    if (r == JLEX_ERR) {
        CHECK_EQ_I64(t, jlex_err(&lx), JLEX_E_NOMEM);
        CHECK_EQ_U64(t, jlex_off(&lx), 0);
    }
    CHECK(t, guard_from(item.capacity));
}

static void t_string_fills_the_scratch(ctest_t *t) {
    size_t i, k, n;
    for (i = 0; i < NELEM(k_tails); i++) {
        for (k = k_tails[i].dec; k <= GMAX; k++) {
            n = build_str(&k_tails[i], k);
            check_fill(t, (fill_case_t){n, k, k, JLEX_STR});
            check_fill(t, (fill_case_t){n, k, BIG, JLEX_STR});
            check_fill(t, (fill_case_t){n, k - 1, BIG, JLEX_ERR});
            check_fill(t, (fill_case_t){n, k - 1, k, JLEX_ERR});
        }
    }
}

static void t_number_fills_the_scratch(ctest_t *t) {
    size_t i, k;
    for (k = 1; k <= GMAX; k++) {
        for (i = 0; i < k; i++) {
            g_doc[i] = (char)('1' + i % 9u);
            g_want[i] = (unsigned char)g_doc[i];
        }
        g_doc[k] = ',';
        check_fill(t, (fill_case_t){k + 1, k, BIG, JLEX_NUM});
        check_fill(t, (fill_case_t){k, k, BIG, JLEX_NUM});
        g_doc[k] = '0';
        g_doc[k + 1] = ',';
        check_fill(t, (fill_case_t){k + 2, k, BIG, JLEX_ERR});
        check_fill(t, (fill_case_t){k + 1, k, BIG, JLEX_ERR});
    }
}

CTEST_SUITE("jlex_state",
    {"more_and_active", t_more_and_active},
    {"one_scanner_many_units", t_one_scanner_many_units},
    {"reinit_after_an_error", t_reinit_after_an_error},
    {"text_is_the_decoded_bytes", t_text_is_the_decoded_bytes},
    {"string_fills_the_scratch", t_string_fills_the_scratch},
    {"number_fills_the_scratch", t_number_fills_the_scratch})
