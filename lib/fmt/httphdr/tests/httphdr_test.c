#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/str.h"
#include "lib/fmt/httphdr/httphdr.h"

#define NELEM(a) (sizeof(a) / sizeof((a)[0]))

static http_parser_t g_p;

static void pinit(int status, bool minor1) {
    memset(&g_p, 0, sizeof g_p);
    g_p.status = status;
    g_p.flags = minor1 ? HTTP_F_MINOR1 : 0u;
}

static http_status_t hl(const char *line, size_t n, bool trailer, http_event_t *ev) {
    memset(ev, 0, sizeof *ev);
    memcpy(g_p.line, line, n);
    return http_header_line(&g_p, n, trailer, ev);
}
#define HL(line, trailer, ev) hl((line), sizeof(line) - 1, (trailer), (ev))

static bool str_is(core_str_t s, const char *want, size_t n) {
    size_t i;
    if (s.len != n) {
        return false;
    }
    for (i = 0; i < n; i++) {
        if (s.ptr[i] != want[i]) {
            return false;
        }
    }
    return true;
}
#define STR_IS(s, lit) str_is((s), (lit), sizeof(lit) - 1)

static bool model_text_ok(unsigned c) { return c == '\t' || (c >= 0x20 && c <= 0x7e) || c >= 0x80; }

static bool model_tchar(unsigned c) {
    static const char punct[] = "!#$%&'*+-.^_`|~";
    size_t i;
    if ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) {
        return true;
    }
    for (i = 0; punct[i] != '\0'; i++) {
        if ((unsigned char)punct[i] == c) {
            return true;
        }
    }
    return false;
}

static void check_text_byte(ctest_t *t, unsigned c) {
    unsigned char b[5] = {'a', 'b', (unsigned char)c, 'c', 'd'};
    bool ok = model_text_ok(c);
    CHECK_EQ_I64(t, http_text_ok(b, 5), ok);
    CHECK_EQ_I64(t, http_text_ok(b + 2, 1), ok);
    CHECK_EQ_I64(t, http_text_ok(b + 2, 3), ok);
    CHECK_EQ_I64(t, http_text_ok(b, 3), ok);
    CHECK(t, http_text_ok(b, 2));
}

typedef struct text_row_t {
    const char *bytes;
    size_t length;
    bool ok;
} text_row_t;

static const text_row_t k_text_rows[] = {
    {"\t \x21\x7e\x80\xff", 6, true},
    {"\x1f", 1, false},
    {"\x7f", 1, false},
    {"\x00", 1, false},
    {"\r", 1, false},
    {"\n", 1, false},
    {"ab\x01", 3, false},
    {"ab\x01", 2, true},
};

static void t_text_ok(ctest_t *t) {
    unsigned char b[5] = {'a', 'b', 'X', 'c', 'd'};
    unsigned c;
    size_t i;
    CHECK(t, http_text_ok(NULL, 0));
    CHECK(t, http_text_ok(b, 0));
    for (c = 0; c < 256; c++) {
        check_text_byte(t, c);
    }
    for (i = 0; i < NELEM(k_text_rows); i++) {
        const unsigned char *s = (const unsigned char *)k_text_rows[i].bytes;
        CHECK_EQ_I64(t, http_text_ok(s, k_text_rows[i].length), k_text_rows[i].ok);
    }
}

static void check_name_first(ctest_t *t, unsigned c, char lo, bool ok) {
    char l1[3] = {(char)c, ':', 'v'};
    http_event_t ev;
    pinit(200, true);
    if (c == ' ' || c == '\t') {
        CHECK_EQ_I64(t, hl(l1, 3, false, &ev), HTTP_E_FOLDING);
        return;
    }
    CHECK_EQ_I64(t, hl(l1, 3, false, &ev), ok ? HTTP_OK : HTTP_E_HEADER);
    if (ok) {
        CHECK(t, str_is(ev.name, &lo, 1));
        CHECK(t, STR_IS(ev.value, "v"));
    }
}

static void check_name_byte(ctest_t *t, unsigned c) {
    char l2[5] = {'a', (char)c, 'b', ':', 'v'};
    char l3[4] = {'a', 'b', (char)c, ':'};
    char want_mid[3] = {'a', (char)((c >= 'A' && c <= 'Z') ? c + 32 : c), 'b'};
    char want_end[3] = {'a', 'b', want_mid[1]};
    http_event_t ev;
    bool ok = model_tchar(c);
    check_name_first(t, c, want_mid[1], ok);
    pinit(200, true);
    CHECK_EQ_I64(t, hl(l2, 5, false, &ev), ok ? HTTP_OK : HTTP_E_HEADER);
    if (ok) {
        CHECK(t, str_is(ev.name, want_mid, 3));
    }
    pinit(200, true);
    CHECK_EQ_I64(t, hl(l3, 4, false, &ev), ok ? HTTP_OK : HTTP_E_HEADER);
    if (ok) {
        CHECK(t, str_is(ev.name, want_end, 3));
        CHECK(t, ev.value.len == 0);
    }
}

static void t_name_alphabet(ctest_t *t) {
    http_event_t ev;
    unsigned c;
    for (c = 1; c < 256; c++) {
        if (c != ':') {
            check_name_byte(t, c);
        }
    }
    pinit(200, true);
    CHECK_EQ_I64(t, HL(":v", false, &ev), HTTP_E_HEADER);
    CHECK_EQ_I64(t, HL(":", false, &ev), HTTP_E_HEADER);
    CHECK_EQ_I64(t, HL("a b: v", false, &ev), HTTP_E_HEADER);
    CHECK_EQ_I64(t, HL("a : v", false, &ev), HTTP_E_HEADER);
    CHECK_EQ_I64(t, HL("a\t: v", false, &ev), HTTP_E_HEADER);
    CHECK_EQ_I64(t, HL("a\x00" "b: v", false, &ev), HTTP_E_HEADER);
}

static void t_value_alphabet(ctest_t *t) {
    unsigned c;
    for (c = 0; c < 256; c++) {
        char l1[5] = {'h', ':', (char)c, 'x', 'y'}, l2[5] = {'h', ':', 'x', (char)c, 'y'}, l3[4] = {'h', ':', 'x', (char)c};
        http_event_t ev;
        bool ok = model_text_ok(c);
        pinit(200, true);
        CHECK_EQ_I64(t, hl(l1, 5, false, &ev), ok ? HTTP_OK : HTTP_E_HEADER);
        pinit(200, true);
        CHECK_EQ_I64(t, hl(l2, 5, false, &ev), ok ? HTTP_OK : HTTP_E_HEADER);
        pinit(200, true);
        CHECK_EQ_I64(t, hl(l3, 4, false, &ev), ok ? HTTP_OK : HTTP_E_HEADER);
        if (ok && c != ' ' && c != '\t') {
            CHECK(t, str_is(ev.value, l3 + 2, 2));
        }
        pinit(200, true);
        CHECK_EQ_I64(t, hl(l3, 4, true, &ev), ok ? HTTP_OK : HTTP_E_HEADER);
    }
    pinit(200, true);
    {
        http_event_t ev;
        CHECK_EQ_I64(t, HL("h:\x7f", false, &ev), HTTP_E_HEADER);
        CHECK_EQ_I64(t, HL("h:a\rb", false, &ev), HTTP_E_HEADER);
        CHECK_EQ_I64(t, HL("h:a\nb", false, &ev), HTTP_E_HEADER);
        CHECK_EQ_I64(t, HL("h:a\x00" "b", false, &ev), HTTP_E_HEADER);
        CHECK_EQ_I64(t, HL("h:a\tb\x80\xff", false, &ev), HTTP_OK);
    }
}

static void t_folding_and_missing_colon(ctest_t *t) {
    http_event_t ev;
    pinit(200, true);
    CHECK_EQ_I64(t, HL(" a: v", false, &ev), HTTP_E_FOLDING);
    CHECK_EQ_I64(t, HL("\ta: v", false, &ev), HTTP_E_FOLDING);
    CHECK_EQ_I64(t, HL(" ", false, &ev), HTTP_E_FOLDING);
    CHECK_EQ_I64(t, HL("\t", false, &ev), HTTP_E_FOLDING);
    CHECK_EQ_I64(t, HL(" abc", true, &ev), HTTP_E_FOLDING);
    CHECK_EQ_I64(t, HL("a", false, &ev), HTTP_E_HEADER);
    CHECK_EQ_I64(t, HL("abc", false, &ev), HTTP_E_HEADER);
    CHECK_EQ_I64(t, HL("abc", true, &ev), HTTP_E_HEADER);
    CHECK_EQ_I64(t, HL("a:", false, &ev), HTTP_OK);
    CHECK_EQ_I64(t, HL("a ", false, &ev), HTTP_E_HEADER);
}

typedef struct event_row_t {
    const char *line;
    bool trailer;
    http_ev_kind_t kind;
    const char *name;
    const char *value;
} event_row_t;

static const event_row_t k_event_rows[] = {
    {"Content-Type: text/html", false, HTTP_EV_HEADER, "content-type", "text/html"},
    {"X-Y:  \t v w \t ", false, HTTP_EV_HEADER, "x-y", "v w"},
    {"x:", false, HTTP_EV_HEADER, "x", ""},
    {"x: \t ", false, HTTP_EV_HEADER, "x", ""},
    {"X:Y", false, HTTP_EV_HEADER, "x", "Y"},
    {"a:b:c", false, HTTP_EV_HEADER, "a", "b:c"},
    {"a:\t\tz", false, HTTP_EV_HEADER, "a", "z"},
    {"a:z \t", false, HTTP_EV_HEADER, "a", "z"},
    {"a:\xc3\xa9 ", false, HTTP_EV_HEADER, "a", "\xc3\xa9"},
    {"a:  z  y  ", false, HTTP_EV_HEADER, "a", "z  y"},
    {"A-B_C.D~E:v", true, HTTP_EV_TRAILER, "a-b_c.d~e", "v"},
    {"T:  v  ", true, HTTP_EV_TRAILER, "t", "v"},
    {"T:v", false, HTTP_EV_HEADER, "t", "v"},
};

static void t_event_fields(ctest_t *t) {
    size_t i;
    pinit(200, true);
    for (i = 0; i < NELEM(k_event_rows); i++) {
        http_event_t ev;
        const event_row_t *r = &k_event_rows[i];
        CHECK_EQ_I64(t, hl(r->line, strlen(r->line), r->trailer, &ev), HTTP_OK);
        CHECK_EQ_I64(t, ev.kind, r->kind);
        CHECK(t, str_is(ev.name, r->name, strlen(r->name)));
        CHECK(t, str_is(ev.value, r->value, strlen(r->value)));
    }
}

static void t_header_count(ctest_t *t) {
    http_event_t ev;
    unsigned i;
    pinit(200, true);
    for (i = 0; i < HTTP_MAX_HEADERS; i++) {
        CHECK_EQ_I64(t, HL("a: b", i % 2 == 1, &ev), HTTP_OK);
        CHECK_EQ_U64(t, g_p.header_count, i + 1);
    }
    CHECK_EQ_I64(t, HL("a: b", false, &ev), HTTP_E_TOO_MANY_HEADERS);
    CHECK_EQ_I64(t, HL("a: b", true, &ev), HTTP_E_TOO_MANY_HEADERS);
    pinit(200, true);
    g_p.header_count = HTTP_MAX_HEADERS - 1u;
    CHECK_EQ_I64(t, HL("a: b", false, &ev), HTTP_OK);
    CHECK_EQ_U64(t, g_p.header_count, HTTP_MAX_HEADERS);
    CHECK_EQ_I64(t, HL("a: b", false, &ev), HTTP_E_TOO_MANY_HEADERS);
    pinit(200, true);
    g_p.header_count = HTTP_MAX_HEADERS - 1u;
    CHECK_EQ_I64(t, HL("a: b", true, &ev), HTTP_OK);
    pinit(200, true);
    g_p.header_count = HTTP_MAX_HEADERS;
    CHECK_EQ_I64(t, HL("a: b", true, &ev), HTTP_E_TOO_MANY_HEADERS);
    pinit(200, true);
    g_p.header_count = HTTP_MAX_HEADERS + 1u;
    CHECK_EQ_I64(t, HL("a: b", false, &ev), HTTP_E_TOO_MANY_HEADERS);
    pinit(200, true);
    g_p.header_count = 0;
    CHECK_EQ_I64(t, HL("content-length: 3", false, &ev), HTTP_OK);
    CHECK_EQ_U64(t, g_p.header_count, 1);
}

CTEST_SUITE("httphdr",
    {"text_ok", t_text_ok},
    {"name_alphabet", t_name_alphabet},
    {"value_alphabet", t_value_alphabet},
    {"folding_and_missing_colon", t_folding_and_missing_colon},
    {"event_fields", t_event_fields},
    {"header_count", t_header_count})
