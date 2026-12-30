/* Tests for jlex.h: the byte-level JSON token scanner. Strings (escapes, surrogate pairs, strict UTF-8, controls,
 * the max_string and scratch limits and which of the two is reported), numbers (verbatim text, the byte that ends
 * one, malformed and cut-off ones, scratch), literals, the activity flag, reuse of one scanner, and the offsets (which
 * are the caller's, 64-bit). Public header only. Every unit is fed one byte at a time, as jpull does. */
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/jlex/jlex.h"

#define NELEM(a) (sizeof(a) / sizeof((a)[0]))
#define BIG SIZE_MAX
#define ALL ((size_t)-1) /* "used" = the whole input */
#define SCR 64u

static unsigned char g_scr[SCR];

typedef struct row_t {
    const char *doc;
    size_t n;
    size_t cap, maxs;
    jlex_res_t res;
    jlex_err_t err; /* when res is JLEX_ERR */
    uint64_t off;   /* jlex_off, relative to the first byte of the doc */
    const char *text;
    size_t tlen;
    size_t used; /* bytes taken from the doc: those consumed (a NUM ended by a byte does not consume it) */
} row_t;

/* doc, cap, maxs, result, error, offset, expected text, used */
#define R(doc, cap, maxs, res, err, off, text, used) \
    {(doc), sizeof(doc) - 1, (cap), (maxs), (res), (err), (off), (text), sizeof(text) - 1, (used)}
#define NOERR ((jlex_err_t)0)

typedef struct got_t {
    jlex_res_t res;
    jlex_err_t err;
    uint64_t off;
    char text[SCR + 1];
    size_t tlen;
    size_t used;
    bool active_after;
} got_t;

static void snap(const jlex_t *lx, jlex_res_t r, got_t *g) {
    core_str_t s = jlex_text(lx);
    g->res = r;
    g->err = r == JLEX_ERR ? jlex_err(lx) : NOERR;
    g->off = jlex_off(lx);
    g->tlen = 0;
    if (r == JLEX_STR || r == JLEX_NUM) {
        g->tlen = s.len < SCR ? s.len : SCR;
        if (g->tlen > 0) {
            memcpy(g->text, s.ptr, g->tlen);
        }
    }
    g->active_after = jlex_active(lx);
}

/* Starts the unit at doc[0] (offset base) and feeds the rest byte by byte until a result other than JLEX_MORE;
 * if the doc ends first, calls jlex_end(base + n). */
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

static void lex(const row_t *row, uint64_t base, got_t *g) {
    jlex_t lx;
    jlex_res_t r;
    size_t i = 1;
    jlex_init(&lx, row->cap == 0 ? NULL : g_scr, row->cap, row->maxs);
    begin_unit(&lx, row->doc, base, &r);
    g->used = 1;
    while (r == JLEX_MORE && jlex_active(&lx) && i < row->n) {
        r = jlex_byte(&lx, (unsigned char)row->doc[i], base + i);
        if (r == JLEX_NUM) {
            g->used = i;
        } else {
            g->used = i + 1;
        }
        i++;
    }
    if (r == JLEX_MORE && jlex_active(&lx)) {
        r = jlex_end(&lx, base + row->n);
        g->used = row->n;
    }
    snap(&lx, r, g);
}

static void check_row(ctest_t *t, const row_t *row, uint64_t base) {
    got_t g;
    lex(row, base, &g);
    CHECK_EQ_I64(t, g.res, row->res);
    if (row->res == JLEX_ERR) {
        CHECK_EQ_I64(t, g.err, row->err);
    }
    CHECK_EQ_U64(t, g.off, base + row->off);
    if (row->res == JLEX_STR || row->res == JLEX_NUM) {
        CHECK_EQ_U64(t, g.tlen, row->tlen);
        CHECK_EQ_MEM(t, g.text, g.tlen, row->text, row->tlen);
    }
    CHECK_EQ_U64(t, g.used, row->used == ALL ? row->n : row->used);
    if (row->res != JLEX_ERR) {
        CHECK(t, !g.active_after);   /* a finished unit leaves the scanner idle */
    }
}

static void run_rows(ctest_t *t, const row_t *rows, size_t n) {
    size_t i;
    for (i = 0; i < n; i++) {
        check_row(t, &rows[i], 0);
        check_row(t, &rows[i], 1000);
        check_row(t, &rows[i], 0x100000007ull);   /* offsets are 64-bit and the caller's */
    }
}

static void t_err_codes(ctest_t *t) {
    CHECK_EQ_I64(t, JLEX_E_SYNTAX, 1);
    CHECK_EQ_I64(t, JLEX_E_LIMIT, 3);
    CHECK_EQ_I64(t, JLEX_E_NOMEM, 4);
    CHECK_EQ_I64(t, JLEX_E_UTF8, 5);
    CHECK_EQ_I64(t, JLEX_E_NUMBER, 6);
}

static void t_string_basic(ctest_t *t) {
    static const row_t rows[] = {
        R("\"abc\"", SCR, BIG, JLEX_STR, NOERR, 0, "abc", ALL),
        R("\"\"", SCR, BIG, JLEX_STR, NOERR, 0, "", ALL),
        R("\"a b\"", SCR, BIG, JLEX_STR, NOERR, 0, "a b", ALL),
        R("\"abc\"xyz", SCR, BIG, JLEX_STR, NOERR, 0, "abc", 5),   /* the closing quote ends it: the rest is not read */
        R("\"\x7f\"", SCR, BIG, JLEX_STR, NOERR, 0, "\x7f", ALL),
        R("\" \"", SCR, BIG, JLEX_STR, NOERR, 0, " ", ALL),
        R("\"/'\"", SCR, BIG, JLEX_STR, NOERR, 0, "/'", ALL),
    };
    run_rows(t, rows, NELEM(rows));
}

static void t_string_simple_escapes(ctest_t *t) {
    static const row_t rows[] = {
        R("\"\\\"\"", SCR, BIG, JLEX_STR, NOERR, 0, "\"", ALL),
        R("\"\\\\\"", SCR, BIG, JLEX_STR, NOERR, 0, "\\", ALL),
        R("\"\\/\"", SCR, BIG, JLEX_STR, NOERR, 0, "/", ALL),
        R("\"\\b\"", SCR, BIG, JLEX_STR, NOERR, 0, "\b", ALL),
        R("\"\\f\"", SCR, BIG, JLEX_STR, NOERR, 0, "\f", ALL),
        R("\"\\n\"", SCR, BIG, JLEX_STR, NOERR, 0, "\n", ALL),
        R("\"\\r\"", SCR, BIG, JLEX_STR, NOERR, 0, "\r", ALL),
        R("\"\\t\"", SCR, BIG, JLEX_STR, NOERR, 0, "\t", ALL),
        R("\"a\\nb\\tc\"", SCR, BIG, JLEX_STR, NOERR, 0, "a\nb\tc", ALL),
        R("\"\\\"\\\\\\/\\b\\f\\n\\r\\t\"", SCR, BIG, JLEX_STR, NOERR, 0, "\"\\/\b\f\n\r\t", ALL),
        /* bad escapes: SYNTAX at the byte after the backslash */
        R("\"\\a\"", SCR, BIG, JLEX_ERR, JLEX_E_SYNTAX, 2, "", 3),
        R("\"\\x\"", SCR, BIG, JLEX_ERR, JLEX_E_SYNTAX, 2, "", 3),
        R("\"\\0\"", SCR, BIG, JLEX_ERR, JLEX_E_SYNTAX, 2, "", 3),
        R("\"\\B\"", SCR, BIG, JLEX_ERR, JLEX_E_SYNTAX, 2, "", 3),
        R("\"\\F\"", SCR, BIG, JLEX_ERR, JLEX_E_SYNTAX, 2, "", 3),
        R("\"\\N\"", SCR, BIG, JLEX_ERR, JLEX_E_SYNTAX, 2, "", 3),
        R("\"\\R\"", SCR, BIG, JLEX_ERR, JLEX_E_SYNTAX, 2, "", 3),
        R("\"\\T\"", SCR, BIG, JLEX_ERR, JLEX_E_SYNTAX, 2, "", 3),
        R("\"\\U0041\"", SCR, BIG, JLEX_ERR, JLEX_E_SYNTAX, 2, "", 3),
        R("\"\\'\"", SCR, BIG, JLEX_ERR, JLEX_E_SYNTAX, 2, "", 3),
        R("\"\\ \"", SCR, BIG, JLEX_ERR, JLEX_E_SYNTAX, 2, "", 3),
        R("\"ab\\x\"", SCR, BIG, JLEX_ERR, JLEX_E_SYNTAX, 4, "", 5),
        R("\"\\\n\"", SCR, BIG, JLEX_ERR, JLEX_E_SYNTAX, 2, "", 3),
    };
    run_rows(t, rows, NELEM(rows));
}

static const row_t k_unicode_rows[] = {
    R("\"\\u0041\"", SCR, BIG, JLEX_STR, NOERR, 0, "A", ALL),
    R("\"\\u0000\"", SCR, BIG, JLEX_STR, NOERR, 0, "\0", ALL),
    R("\"\\u001f\"", SCR, BIG, JLEX_STR, NOERR, 0, "\x1f", ALL),
    R("\"\\u0022\"", SCR, BIG, JLEX_STR, NOERR, 0, "\"", ALL),
    R("\"\\u007f\"", SCR, BIG, JLEX_STR, NOERR, 0, "\x7f", ALL),
    R("\"\\u0080\"", SCR, BIG, JLEX_STR, NOERR, 0, "\xc2\x80", ALL),
    R("\"\\u00e9\"", SCR, BIG, JLEX_STR, NOERR, 0, "\xc3\xa9", ALL),
    R("\"\\u00E9\"", SCR, BIG, JLEX_STR, NOERR, 0, "\xc3\xa9", ALL),
    R("\"\\u07ff\"", SCR, BIG, JLEX_STR, NOERR, 0, "\xdf\xbf", ALL),
    R("\"\\u0800\"", SCR, BIG, JLEX_STR, NOERR, 0, "\xe0\xa0\x80", ALL),
    R("\"\\u20ac\"", SCR, BIG, JLEX_STR, NOERR, 0, "\xe2\x82\xac", ALL),
    R("\"\\ud7ff\"", SCR, BIG, JLEX_STR, NOERR, 0, "\xed\x9f\xbf", ALL),
    R("\"\\ue000\"", SCR, BIG, JLEX_STR, NOERR, 0, "\xee\x80\x80", ALL),
    R("\"\\uffff\"", SCR, BIG, JLEX_STR, NOERR, 0, "\xef\xbf\xbf", ALL),
    R("\"\\u0030\\u0039\\u0061\\u0066\\u0041\\u0046\"", SCR, BIG, JLEX_STR, NOERR, 0, "09afAF", ALL),
    R("\"a\\u00e9b\"", SCR, BIG, JLEX_STR, NOERR, 0, "a\xc3\xa9" "b", ALL),
    R("\"\\ud800\\udc00\"", SCR, BIG, JLEX_STR, NOERR, 0, "\xf0\x90\x80\x80", ALL),
    R("\"\\udbff\\udfff\"", SCR, BIG, JLEX_STR, NOERR, 0, "\xf4\x8f\xbf\xbf", ALL),
    R("\"\\ud83d\\ude00\"", SCR, BIG, JLEX_STR, NOERR, 0, "\xf0\x9f\x98\x80", ALL),
    R("\"\\uD83D\\uDE00\"", SCR, BIG, JLEX_STR, NOERR, 0, "\xf0\x9f\x98\x80", ALL),
    R("\"\\ud800\\udfff\"", SCR, BIG, JLEX_STR, NOERR, 0, "\xf0\x90\x8f\xbf", ALL),
    R("\"\\udbff\\udc00\"", SCR, BIG, JLEX_STR, NOERR, 0, "\xf4\x8f\xb0\x80", ALL),
    R("\"\\ud801\\udc37\"", SCR, BIG, JLEX_STR, NOERR, 0, "\xf0\x90\x90\xb7", ALL),
    R("\"x\\ud83d\\ude00y\"", SCR, BIG, JLEX_STR, NOERR, 0, "x\xf0\x9f\x98\x80y", ALL),
    R("\"\\uG041\"", SCR, BIG, JLEX_ERR, JLEX_E_SYNTAX, 3, "", 4),
    R("\"\\u0G41\"", SCR, BIG, JLEX_ERR, JLEX_E_SYNTAX, 4, "", 5),
    R("\"\\u00G1\"", SCR, BIG, JLEX_ERR, JLEX_E_SYNTAX, 5, "", 6),
    R("\"\\u004G\"", SCR, BIG, JLEX_ERR, JLEX_E_SYNTAX, 6, "", 7),
    R("\"\\u 041\"", SCR, BIG, JLEX_ERR, JLEX_E_SYNTAX, 3, "", 4),
    R("\"\\u00g1\"", SCR, BIG, JLEX_ERR, JLEX_E_SYNTAX, 5, "", 6),
    R("\"\\u00/1\"", SCR, BIG, JLEX_ERR, JLEX_E_SYNTAX, 5, "", 6),
    R("\"\\u00:1\"", SCR, BIG, JLEX_ERR, JLEX_E_SYNTAX, 5, "", 6),
    R("\"\\u00@1\"", SCR, BIG, JLEX_ERR, JLEX_E_SYNTAX, 5, "", 6),
    R("\"\\u00`1\"", SCR, BIG, JLEX_ERR, JLEX_E_SYNTAX, 5, "", 6),
    R("\"\\u00\"", SCR, BIG, JLEX_ERR, JLEX_E_SYNTAX, 5, "", 6),
};

static void t_string_unicode_escapes(ctest_t *t) {
    run_rows(t, k_unicode_rows, NELEM(k_unicode_rows));
}

static void t_string_bad_surrogates(ctest_t *t) {
    static const row_t rows[] = {
        /* a lone low surrogate: UTF8 at its backslash, reported when its last digit is read */
        R("\"\\udc00\"", SCR, BIG, JLEX_ERR, JLEX_E_UTF8, 1, "", 7),
        R("\"\\udfff\"", SCR, BIG, JLEX_ERR, JLEX_E_UTF8, 1, "", 7),
        R("\"\\udc00\\ud800\"", SCR, BIG, JLEX_ERR, JLEX_E_UTF8, 1, "", 7),
        R("\"ab\\udc00cd\"", SCR, BIG, JLEX_ERR, JLEX_E_UTF8, 3, "", 9),
        R("\"\xc3\xa9\\udc00\"", SCR, BIG, JLEX_ERR, JLEX_E_UTF8, 3, "", 9),
        /* a high surrogate not followed by a low surrogate escape: UTF8 at the high escape's backslash */
        R("\"\\ud800\"", SCR, BIG, JLEX_ERR, JLEX_E_UTF8, 1, "", 8),
        R("\"\\ud800x\"", SCR, BIG, JLEX_ERR, JLEX_E_UTF8, 1, "", 8),
        R("\"\\ud800\\n\"", SCR, BIG, JLEX_ERR, JLEX_E_UTF8, 1, "", 9),
        R("\"\\ud800\\\\\"", SCR, BIG, JLEX_ERR, JLEX_E_UTF8, 1, "", 9),
        R("\"\\ud800u\"", SCR, BIG, JLEX_ERR, JLEX_E_UTF8, 1, "", 8),
        R("\"a\\ud800\"", SCR, BIG, JLEX_ERR, JLEX_E_UTF8, 2, "", 9),
        R("\"\\ud800\\u0041\"", SCR, BIG, JLEX_ERR, JLEX_E_UTF8, 1, "", 13),
        R("\"\\ud800\\ud800\"", SCR, BIG, JLEX_ERR, JLEX_E_UTF8, 1, "", 13),
        R("\"\\ud800\\udbff\"", SCR, BIG, JLEX_ERR, JLEX_E_UTF8, 1, "", 13),
        R("\"\\ud800\\ue000\"", SCR, BIG, JLEX_ERR, JLEX_E_UTF8, 1, "", 13),
        R("\"\\ud800\\uffff\"", SCR, BIG, JLEX_ERR, JLEX_E_UTF8, 1, "", 13),
        R("\"\\ud800\\u00zz\"", SCR, BIG, JLEX_ERR, JLEX_E_UTF8, 1, "", 12),
        R("\"\\ud800\\uzz00\"", SCR, BIG, JLEX_ERR, JLEX_E_UTF8, 1, "", 10),
        R("\"\\udbff\\udbff\"", SCR, BIG, JLEX_ERR, JLEX_E_UTF8, 1, "", 13),
        /* the input ends right after a high surrogate */
        R("\"\\ud800", SCR, BIG, JLEX_ERR, JLEX_E_UTF8, 1, "", ALL),
        R("\"ab\\udbff", SCR, BIG, JLEX_ERR, JLEX_E_UTF8, 3, "", ALL),
    };
    run_rows(t, rows, NELEM(rows));
}

static void t_string_controls_and_cut(ctest_t *t) {
    static const row_t rows[] = {
        R("\"\x01\"", SCR, BIG, JLEX_ERR, JLEX_E_SYNTAX, 1, "", 2),
        R("\"\x1f\"", SCR, BIG, JLEX_ERR, JLEX_E_SYNTAX, 1, "", 2),
        R("\"\n\"", SCR, BIG, JLEX_ERR, JLEX_E_SYNTAX, 1, "", 2),
        R("\"\t\"", SCR, BIG, JLEX_ERR, JLEX_E_SYNTAX, 1, "", 2),
        R("\"a\x00" "b\"", SCR, BIG, JLEX_ERR, JLEX_E_SYNTAX, 2, "", 3),
        R("\"abc\r\"", SCR, BIG, JLEX_ERR, JLEX_E_SYNTAX, 4, "", 5),
        /* cut off: SYNTAX at the total */
        R("\"", SCR, BIG, JLEX_ERR, JLEX_E_SYNTAX, 1, "", ALL),
        R("\"abc", SCR, BIG, JLEX_ERR, JLEX_E_SYNTAX, 4, "", ALL),
        R("\"\\", SCR, BIG, JLEX_ERR, JLEX_E_SYNTAX, 2, "", ALL),
        R("\"ab\\", SCR, BIG, JLEX_ERR, JLEX_E_SYNTAX, 4, "", ALL),
        R("\"\\u", SCR, BIG, JLEX_ERR, JLEX_E_SYNTAX, 3, "", ALL),
        R("\"\\u00", SCR, BIG, JLEX_ERR, JLEX_E_SYNTAX, 5, "", ALL),
        R("\"\\u004", SCR, BIG, JLEX_ERR, JLEX_E_SYNTAX, 6, "", ALL),
        R("\"\\\"", SCR, BIG, JLEX_ERR, JLEX_E_SYNTAX, 3, "", ALL),   /* an escaped quote does not close it */
    };
    run_rows(t, rows, NELEM(rows));
}

static const row_t k_utf8_rows[] = {
    R("\"\xc2\x80\"", SCR, BIG, JLEX_STR, NOERR, 0, "\xc2\x80", ALL),
    R("\"\xdf\xbf\"", SCR, BIG, JLEX_STR, NOERR, 0, "\xdf\xbf", ALL),
    R("\"\xc3\xa9\"", SCR, BIG, JLEX_STR, NOERR, 0, "\xc3\xa9", ALL),
    R("\"\xe0\xa0\x80\"", SCR, BIG, JLEX_STR, NOERR, 0, "\xe0\xa0\x80", ALL),
    R("\"\xed\x9f\xbf\"", SCR, BIG, JLEX_STR, NOERR, 0, "\xed\x9f\xbf", ALL),
    R("\"\xee\x80\x80\"", SCR, BIG, JLEX_STR, NOERR, 0, "\xee\x80\x80", ALL),
    R("\"\xef\xbf\xbf\"", SCR, BIG, JLEX_STR, NOERR, 0, "\xef\xbf\xbf", ALL),
    R("\"\xf0\x90\x80\x80\"", SCR, BIG, JLEX_STR, NOERR, 0, "\xf0\x90\x80\x80", ALL),
    R("\"\xf4\x8f\xbf\xbf\"", SCR, BIG, JLEX_STR, NOERR, 0, "\xf4\x8f\xbf\xbf", ALL),
    R("\"a\xc3\xa9z\xe2\x82\xac\"", SCR, BIG, JLEX_STR, NOERR, 0, "a\xc3\xa9z\xe2\x82\xac", ALL),
    R("\"\x80\"", SCR, BIG, JLEX_ERR, JLEX_E_UTF8, 1, "", 2),
    R("\"\xbf\"", SCR, BIG, JLEX_ERR, JLEX_E_UTF8, 1, "", 2),
    R("\"\xc0\x80\"", SCR, BIG, JLEX_ERR, JLEX_E_UTF8, 1, "", 2),
    R("\"\xc1\xbf\"", SCR, BIG, JLEX_ERR, JLEX_E_UTF8, 1, "", 2),
    R("\"\xc3\x28\"", SCR, BIG, JLEX_ERR, JLEX_E_UTF8, 1, "", 3),
    R("\"\xc3\xc3\"", SCR, BIG, JLEX_ERR, JLEX_E_UTF8, 1, "", 3),
    R("\"\xe0\x9f\xbf\"", SCR, BIG, JLEX_ERR, JLEX_E_UTF8, 1, "", 4),
    R("\"\xe0\x80\x80\"", SCR, BIG, JLEX_ERR, JLEX_E_UTF8, 1, "", 4),
    R("\"\xed\xa0\x80\"", SCR, BIG, JLEX_ERR, JLEX_E_UTF8, 1, "", 4),
    R("\"\xed\xbf\xbf\"", SCR, BIG, JLEX_ERR, JLEX_E_UTF8, 1, "", 4),
    R("\"\xe2\x82\x41\"", SCR, BIG, JLEX_ERR, JLEX_E_UTF8, 1, "", 4),
    R("\"\xe2\x41\x82\"", SCR, BIG, JLEX_ERR, JLEX_E_UTF8, 1, "", 4),
    R("\"\xf0\x8f\xbf\xbf\"", SCR, BIG, JLEX_ERR, JLEX_E_UTF8, 1, "", 5),
    R("\"\xf0\x80\x80\x80\"", SCR, BIG, JLEX_ERR, JLEX_E_UTF8, 1, "", 5),
    R("\"\xf4\x90\x80\x80\"", SCR, BIG, JLEX_ERR, JLEX_E_UTF8, 1, "", 5),
    R("\"\xf5\x80\x80\x80\"", SCR, BIG, JLEX_ERR, JLEX_E_UTF8, 1, "", 5),
    R("\"\xf0\x9f\x98\x41\"", SCR, BIG, JLEX_ERR, JLEX_E_UTF8, 1, "", 5),
    R("\"\xf8\x88\x80\x80\x80\"", SCR, BIG, JLEX_ERR, JLEX_E_UTF8, 1, "", 5),
    R("\"\xff\xff\xff\xff\"", SCR, BIG, JLEX_ERR, JLEX_E_UTF8, 1, "", 5),
    R("\"ab\xc3\x28\"", SCR, BIG, JLEX_ERR, JLEX_E_UTF8, 3, "", 5),
    R("\"\xc3\xa9\xff\"", SCR, BIG, JLEX_ERR, JLEX_E_UTF8, 3, "", 5),
    R("\"\xc3\"", SCR, BIG, JLEX_ERR, JLEX_E_UTF8, 1, "", 3),
    R("\"\xe2\x82\"", SCR, BIG, JLEX_ERR, JLEX_E_UTF8, 1, "", 4),
    R("\"\xf0\x9f\x98\"", SCR, BIG, JLEX_ERR, JLEX_E_UTF8, 1, "", 5),
    R("\"\xc3", SCR, BIG, JLEX_ERR, JLEX_E_UTF8, 1, "", ALL),
    R("\"\xe2\x82", SCR, BIG, JLEX_ERR, JLEX_E_UTF8, 1, "", ALL),
    R("\"\xf0\x9f\x98", SCR, BIG, JLEX_ERR, JLEX_E_UTF8, 1, "", ALL),
    R("\"abc\xe2\x82", SCR, BIG, JLEX_ERR, JLEX_E_UTF8, 4, "", ALL),
    R("\"\xf0", SCR, BIG, JLEX_ERR, JLEX_E_UTF8, 1, "", ALL),
};

static void t_string_utf8(ctest_t *t) {
    run_rows(t, k_utf8_rows, NELEM(k_utf8_rows));
}

static const row_t k_limit_rows[] = {
    R("\"abc\"", 16, 3, JLEX_STR, NOERR, 0, "abc", ALL),
    R("\"abcd\"", 16, 3, JLEX_ERR, JLEX_E_LIMIT, 0, "", 5),
    R("\"abcd\\x\"", 16, 3, JLEX_ERR, JLEX_E_LIMIT, 0, "", 5),
    R("\"abc\\x\"", 16, 3, JLEX_ERR, JLEX_E_SYNTAX, 5, "", 6),
    R("\"a\\u00e9\"", 16, 3, JLEX_STR, NOERR, 0, "a\xc3\xa9", ALL),
    R("\"ab\\u00e9\"", 16, 3, JLEX_ERR, JLEX_E_LIMIT, 0, "", 9),
    R("\"\\ud83d\\ude00\"", 16, 3, JLEX_ERR, JLEX_E_LIMIT, 0, "", 13),
    R("\"\\ud83d\\ude00\"", 16, 4, JLEX_STR, NOERR, 0, "\xf0\x9f\x98\x80", ALL),
    R("\"\xc3\xa9\xc3\xa9\"", 16, 3, JLEX_ERR, JLEX_E_LIMIT, 0, "", 5),
    R("\"\xc3\xa9\xc3\xa9\"", 16, 4, JLEX_STR, NOERR, 0, "\xc3\xa9\xc3\xa9", ALL),
    R("\"abc\\n\"", 16, 3, JLEX_ERR, JLEX_E_LIMIT, 0, "", 6),
    R("\"\"", 8, 0, JLEX_STR, NOERR, 0, "", ALL),
    R("\"a\"", 8, 0, JLEX_ERR, JLEX_E_LIMIT, 0, "", 2),
    R("\"abcd\"", 4, 3, JLEX_ERR, JLEX_E_LIMIT, 0, "", 5),
    R("\"abc\"", 4, 3, JLEX_STR, NOERR, 0, "abc", ALL),
    R("\"abc\"", 3, BIG, JLEX_STR, NOERR, 0, "abc", ALL),
    R("\"abcd\"", 3, BIG, JLEX_ERR, JLEX_E_NOMEM, 0, "", 5),
    R("\"abcde\"", 4, 4, JLEX_ERR, JLEX_E_NOMEM, 0, "", 6),
    R("\"abcd\"", 4, 4, JLEX_STR, NOERR, 0, "abcd", ALL),
    R("\"abcd\"", 3, 4, JLEX_ERR, JLEX_E_NOMEM, 0, "", 5),
    R("\"abc\"", 3, 4, JLEX_STR, NOERR, 0, "abc", ALL),
    R("\"abcdefg\"", 3, 5, JLEX_ERR, JLEX_E_NOMEM, 0, "", 5),
    R("\"12345678\"", 8, 8, JLEX_STR, NOERR, 0, "12345678", ALL),
    R("\"123456789\"", 8, 8, JLEX_ERR, JLEX_E_NOMEM, 0, "", 10),
    R("\"ab\\u00e9\"", 3, BIG, JLEX_ERR, JLEX_E_NOMEM, 0, "", 9),
    R("\"a\\u00e9\"", 3, BIG, JLEX_STR, NOERR, 0, "a\xc3\xa9", ALL),
    R("\"abcd\\x\"", 3, BIG, JLEX_ERR, JLEX_E_NOMEM, 0, "", 5),
    R("\"\"", 0, BIG, JLEX_STR, NOERR, 0, "", ALL),
    R("\"a\"", 0, BIG, JLEX_ERR, JLEX_E_NOMEM, 0, "", 2),
    R("\"a\"", 0, 0, JLEX_ERR, JLEX_E_NOMEM, 0, "", 2),
    R("\"\"", 0, 0, JLEX_STR, NOERR, 0, "", ALL),
    R("\"\\u0041\\u0042\"", 2, BIG, JLEX_STR, NOERR, 0, "AB", ALL),
    R("\"\\u0041\\u0042\\u0043\"", 2, BIG, JLEX_ERR, JLEX_E_NOMEM, 0, "", 19),
};

static void t_string_limits(ctest_t *t) {
    run_rows(t, k_limit_rows, NELEM(k_limit_rows));
}

static const row_t k_number_rows[] = {
    R("0", SCR, BIG, JLEX_NUM, NOERR, 0, "0", ALL),
    R("-0", SCR, BIG, JLEX_NUM, NOERR, 0, "-0", ALL),
    R("7", SCR, BIG, JLEX_NUM, NOERR, 0, "7", ALL),
    R("-12.5e+3", SCR, BIG, JLEX_NUM, NOERR, 0, "-12.5e+3", ALL),
    R("0.0", SCR, BIG, JLEX_NUM, NOERR, 0, "0.0", ALL),
    R("1E-05", SCR, BIG, JLEX_NUM, NOERR, 0, "1E-05", ALL),
    R("123456789", SCR, BIG, JLEX_NUM, NOERR, 0, "123456789", ALL),
    R("12,", SCR, BIG, JLEX_NUM, NOERR, 0, "12", 2),
    R("12]", SCR, BIG, JLEX_NUM, NOERR, 0, "12", 2),
    R("12}", SCR, BIG, JLEX_NUM, NOERR, 0, "12", 2),
    R("12 ", SCR, BIG, JLEX_NUM, NOERR, 0, "12", 2),
    R("-12.5e+3 ", SCR, BIG, JLEX_NUM, NOERR, 0, "-12.5e+3", 8),
    R("1E5]", SCR, BIG, JLEX_NUM, NOERR, 0, "1E5", 3),
    R("0.5}", SCR, BIG, JLEX_NUM, NOERR, 0, "0.5", 3),
    R("7x", SCR, BIG, JLEX_NUM, NOERR, 0, "7", 1),
    R("0,", SCR, BIG, JLEX_NUM, NOERR, 0, "0", 1),
    R("-0,", SCR, BIG, JLEX_NUM, NOERR, 0, "-0", 2),
    R("1.5.", SCR, BIG, JLEX_NUM, NOERR, 0, "1.5", 3),
    R("1e5e", SCR, BIG, JLEX_NUM, NOERR, 0, "1e5", 3),
    R("1-", SCR, BIG, JLEX_NUM, NOERR, 0, "1", 1),
    R("1+", SCR, BIG, JLEX_NUM, NOERR, 0, "1", 1),
    R("-x", SCR, BIG, JLEX_ERR, JLEX_E_NUMBER, 1, "", 2),
    R("-,", SCR, BIG, JLEX_ERR, JLEX_E_NUMBER, 1, "", 2),
    R("-.5", SCR, BIG, JLEX_ERR, JLEX_E_NUMBER, 1, "", 2),
    R("--1", SCR, BIG, JLEX_ERR, JLEX_E_NUMBER, 1, "", 2),
    R("-+1", SCR, BIG, JLEX_ERR, JLEX_E_NUMBER, 1, "", 2),
    R("01", SCR, BIG, JLEX_ERR, JLEX_E_NUMBER, 1, "", 2),
    R("00", SCR, BIG, JLEX_ERR, JLEX_E_NUMBER, 1, "", 2),
    R("-01", SCR, BIG, JLEX_ERR, JLEX_E_NUMBER, 2, "", 3),
    R("1.,", SCR, BIG, JLEX_ERR, JLEX_E_NUMBER, 2, "", 3),
    R("1.e5", SCR, BIG, JLEX_ERR, JLEX_E_NUMBER, 2, "", 3),
    R("0.e1", SCR, BIG, JLEX_ERR, JLEX_E_NUMBER, 2, "", 3),
    R("1e+-5", SCR, BIG, JLEX_ERR, JLEX_E_NUMBER, 3, "", 4),
    R("1e+x", SCR, BIG, JLEX_ERR, JLEX_E_NUMBER, 3, "", 4),
    R("1e.5", SCR, BIG, JLEX_ERR, JLEX_E_NUMBER, 2, "", 3),
    R("1ex", SCR, BIG, JLEX_ERR, JLEX_E_NUMBER, 2, "", 3),
    R("-", SCR, BIG, JLEX_ERR, JLEX_E_NUMBER, 1, "", ALL),
    R("1.", SCR, BIG, JLEX_ERR, JLEX_E_NUMBER, 2, "", ALL),
    R("1e", SCR, BIG, JLEX_ERR, JLEX_E_NUMBER, 2, "", ALL),
    R("1E", SCR, BIG, JLEX_ERR, JLEX_E_NUMBER, 2, "", ALL),
    R("1e+", SCR, BIG, JLEX_ERR, JLEX_E_NUMBER, 3, "", ALL),
    R("1e-", SCR, BIG, JLEX_ERR, JLEX_E_NUMBER, 3, "", ALL),
    R("-1.5e", SCR, BIG, JLEX_ERR, JLEX_E_NUMBER, 5, "", ALL),
    R("12345", SCR, 1, JLEX_NUM, NOERR, 0, "12345", ALL),
    R("123,", 3, BIG, JLEX_NUM, NOERR, 0, "123", 3),
    R("123", 3, BIG, JLEX_NUM, NOERR, 0, "123", ALL),
    R("1234", 3, BIG, JLEX_ERR, JLEX_E_NOMEM, 0, "", 4),
    R("1234,", 3, BIG, JLEX_ERR, JLEX_E_NOMEM, 0, "", 4),
    R("-1", 1, BIG, JLEX_ERR, JLEX_E_NOMEM, 0, "", 2),
    R("5", 1, BIG, JLEX_NUM, NOERR, 0, "5", ALL),
    R("5,", 1, BIG, JLEX_NUM, NOERR, 0, "5", 1),
    R("-x", 1, BIG, JLEX_ERR, JLEX_E_NUMBER, 1, "", 2),
    R("-", 1, BIG, JLEX_ERR, JLEX_E_NUMBER, 1, "", ALL),
    R("1", 0, BIG, JLEX_ERR, JLEX_E_NOMEM, 0, "", 1),
    R("-", 0, BIG, JLEX_ERR, JLEX_E_NOMEM, 0, "", 1),
    R("1.5e+10", 7, BIG, JLEX_NUM, NOERR, 0, "1.5e+10", ALL),
    R("1.5e+10", 6, BIG, JLEX_ERR, JLEX_E_NOMEM, 0, "", 7),
};

static void t_numbers(ctest_t *t) {
    run_rows(t, k_number_rows, NELEM(k_number_rows));
}

static const row_t k_literal_rows[] = {
    R("true", SCR, BIG, JLEX_TRUE, NOERR, 0, "", ALL),
    R("false", SCR, BIG, JLEX_FALSE, NOERR, 0, "", ALL),
    R("null", SCR, BIG, JLEX_NULL, NOERR, 0, "", ALL),
    R("truex", SCR, BIG, JLEX_TRUE, NOERR, 0, "", 4),
    R("false,", SCR, BIG, JLEX_FALSE, NOERR, 0, "", 5),
    R("nullnull", SCR, BIG, JLEX_NULL, NOERR, 0, "", 4),
    R("true", 0, 0, JLEX_TRUE, NOERR, 0, "", ALL),
    R("trux", SCR, BIG, JLEX_ERR, JLEX_E_SYNTAX, 3, "", 4),
    R("tru", SCR, BIG, JLEX_ERR, JLEX_E_SYNTAX, 3, "", ALL),
    R("t", SCR, BIG, JLEX_ERR, JLEX_E_SYNTAX, 1, "", ALL),
    R("tXue", SCR, BIG, JLEX_ERR, JLEX_E_SYNTAX, 1, "", 2),
    R("trXe", SCR, BIG, JLEX_ERR, JLEX_E_SYNTAX, 2, "", 3),
    R("tRUE", SCR, BIG, JLEX_ERR, JLEX_E_SYNTAX, 1, "", 2),
    R("fals", SCR, BIG, JLEX_ERR, JLEX_E_SYNTAX, 4, "", ALL),
    R("falsy", SCR, BIG, JLEX_ERR, JLEX_E_SYNTAX, 4, "", 5),
    R("frue", SCR, BIG, JLEX_ERR, JLEX_E_SYNTAX, 1, "", 2),
    R("fAlse", SCR, BIG, JLEX_ERR, JLEX_E_SYNTAX, 1, "", 2),
    R("faLse", SCR, BIG, JLEX_ERR, JLEX_E_SYNTAX, 2, "", 3),
    R("nul", SCR, BIG, JLEX_ERR, JLEX_E_SYNTAX, 3, "", ALL),
    R("nulL", SCR, BIG, JLEX_ERR, JLEX_E_SYNTAX, 3, "", 4),
    R("nall", SCR, BIG, JLEX_ERR, JLEX_E_SYNTAX, 1, "", 2),
    R("ntrue", SCR, BIG, JLEX_ERR, JLEX_E_SYNTAX, 1, "", 2),
    R("nuLl", SCR, BIG, JLEX_ERR, JLEX_E_SYNTAX, 2, "", 3),
    R("trie", SCR, BIG, JLEX_ERR, JLEX_E_SYNTAX, 2, "", 3),
    R("ttrue", SCR, BIG, JLEX_ERR, JLEX_E_SYNTAX, 1, "", 2),
    R("fnull", SCR, BIG, JLEX_ERR, JLEX_E_SYNTAX, 1, "", 2),
};

static void t_literals(ctest_t *t) {
    run_rows(t, k_literal_rows, NELEM(k_literal_rows));
}

CTEST_SUITE("jlex",
    {"err_codes", t_err_codes},
    {"string_basic", t_string_basic},
    {"string_simple_escapes", t_string_simple_escapes},
    {"string_unicode_escapes", t_string_unicode_escapes},
    {"string_bad_surrogates", t_string_bad_surrogates},
    {"string_controls_and_cut", t_string_controls_and_cut},
    {"string_utf8", t_string_utf8},
    {"string_limits", t_string_limits},
    {"numbers", t_numbers},
    {"literals", t_literals})
