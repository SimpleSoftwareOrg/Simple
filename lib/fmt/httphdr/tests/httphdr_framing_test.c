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

typedef struct cl_row_t {
    const char *value;
    size_t n;
    http_status_t st;
    uint64_t cl;
} cl_row_t;
#define CLR(v, st, cl) {(v), sizeof(v) - 1, (st), (cl)}

static void t_content_length_values(ctest_t *t) {
    static const cl_row_t rows[] = {
        CLR("0", HTTP_OK, 0), CLR("5", HTTP_OK, 5), CLR("123", HTTP_OK, 123), CLR("007", HTTP_OK, 7),
        CLR("  42 \t", HTTP_OK, 42), CLR("4294967295", HTTP_OK, 4294967295ull), CLR("4294967296", HTTP_OK, 4294967296ull),
        CLR("9223372036854775808", HTTP_OK, 9223372036854775808ull),
        CLR("18446744073709551615", HTTP_OK, UINT64_MAX), CLR("18446744073709551616", HTTP_E_CONTENT_LENGTH, 0),
        CLR("99999999999999999999", HTTP_E_CONTENT_LENGTH, 0), CLR("", HTTP_E_CONTENT_LENGTH, 0),
        CLR(" ", HTTP_E_CONTENT_LENGTH, 0), CLR("-1", HTTP_E_CONTENT_LENGTH, 0), CLR("+1", HTTP_E_CONTENT_LENGTH, 0),
        CLR("1 2", HTTP_E_CONTENT_LENGTH, 0), CLR("1.0", HTTP_E_CONTENT_LENGTH, 0), CLR("0x1", HTTP_E_CONTENT_LENGTH, 0),
        CLR("abc", HTTP_E_CONTENT_LENGTH, 0), CLR("1,2", HTTP_E_CONTENT_LENGTH, 0), CLR("12a", HTTP_E_CONTENT_LENGTH, 0),
    };
    size_t i;
    for (i = 0; i < NELEM(rows); i++) {
        char line[64] = "Content-Length: ";
        http_event_t ev;
        memcpy(line + 16, rows[i].value, rows[i].n);
        pinit(200, true);
        g_p.flags |= HTTP_F_CR;
        CHECK_EQ_I64(t, hl(line, 16 + rows[i].n, false, &ev), rows[i].st);
        if (rows[i].st == HTTP_OK) {
            CHECK_EQ_I64(t, ev.kind, HTTP_EV_HEADER);
            CHECK(t, STR_IS(ev.name, "content-length"));
            CHECK_EQ_U64(t, g_p.content_length, rows[i].cl);
            CHECK(t, (g_p.flags & HTTP_F_CL) != 0u);
            CHECK(t, (g_p.flags & HTTP_F_TE) == 0u);
            CHECK(t, (g_p.flags & HTTP_F_MINOR1) != 0u);
            CHECK(t, (g_p.flags & HTTP_F_CR) != 0u);
        }
    }
}

static void t_content_length_statuses(ctest_t *t) {
    static const int plain[] = {100, 199, 200, 203, 205, 299, 300, 303, 305, 399, 404, 500, 599};
    http_event_t ev;
    size_t i;
    for (i = 0; i < NELEM(plain); i++) {
        pinit(plain[i], true);
        CHECK_EQ_I64(t, HL("content-length: 7", false, &ev), HTTP_OK);
        CHECK_EQ_U64(t, g_p.content_length, 7);
    }
    pinit(204, true);
    CHECK_EQ_I64(t, HL("content-length: 7", false, &ev), HTTP_E_FRAMING);
    pinit(304, true);
    CHECK_EQ_I64(t, HL("content-length: 1", false, &ev), HTTP_E_FRAMING);
    pinit(204, false);
    CHECK_EQ_I64(t, HL("content-length: 7", false, &ev), HTTP_E_FRAMING);
    pinit(204, true);
    CHECK_EQ_I64(t, HL("content-length: 0", false, &ev), HTTP_OK);
    CHECK(t, (g_p.flags & HTTP_F_CL) != 0u);
    CHECK_EQ_U64(t, g_p.content_length, 0);
    pinit(304, true);
    CHECK_EQ_I64(t, HL("content-length: 000", false, &ev), HTTP_OK);
}

static void t_content_length_conflicts(ctest_t *t) {
    http_event_t ev;
    pinit(200, true);
    CHECK_EQ_I64(t, HL("content-length: 5", false, &ev), HTTP_OK);
    CHECK_EQ_I64(t, HL("content-length: 5", false, &ev), HTTP_E_CONTENT_LENGTH);
    CHECK_EQ_I64(t, HL("Content-Length: 6", false, &ev), HTTP_E_CONTENT_LENGTH);
    pinit(200, true);
    CHECK_EQ_I64(t, HL("content-length: 0", false, &ev), HTTP_OK);
    CHECK_EQ_I64(t, HL("content-length: 0", false, &ev), HTTP_E_CONTENT_LENGTH);
    pinit(200, true);
    CHECK_EQ_I64(t, HL("transfer-encoding: chunked", false, &ev), HTTP_OK);
    CHECK_EQ_I64(t, HL("content-length: 5", false, &ev), HTTP_E_FRAMING);
    pinit(200, true);
    CHECK_EQ_I64(t, HL("content-length: 5", false, &ev), HTTP_OK);
    CHECK_EQ_I64(t, HL("transfer-encoding: chunked", false, &ev), HTTP_E_FRAMING);
    pinit(200, false);
    CHECK_EQ_I64(t, HL("content-length: 5", false, &ev), HTTP_OK);
}

static void t_framing_names(ctest_t *t) {
    static const char *const others[] = {"content-lengths: abc", "x-content-length: abc", "content-length2: abc",
        "content-lengt: abc", "content_length: abc", "transfer-encodings: gzip", "x-transfer-encoding: gzip",
        "transfer-encodin: gzip", "content: abc", "transfer: gzip", "te: gzip", "length: abc", "encoding: gzip"};
    http_event_t ev;
    size_t i;
    for (i = 0; i < NELEM(others); i++) {
        pinit(200, true);
        CHECK_EQ_I64(t, hl(others[i], strlen(others[i]), false, &ev), HTTP_OK);
        CHECK_EQ_I64(t, ev.kind, HTTP_EV_HEADER);
        CHECK_EQ_U64(t, g_p.flags, HTTP_F_MINOR1);
        pinit(200, true);
        CHECK_EQ_I64(t, hl(others[i], strlen(others[i]), true, &ev), HTTP_OK);
        CHECK_EQ_I64(t, ev.kind, HTTP_EV_TRAILER);
    }
    pinit(200, true);
    CHECK_EQ_I64(t, HL("CONTENT-LENGTH: 4", false, &ev), HTTP_OK);
    pinit(200, true);
    CHECK_EQ_I64(t, HL("Transfer-Encoding: chunked", false, &ev), HTTP_OK);
    pinit(200, true);
    CHECK_EQ_I64(t, HL("TRANSFER-ENCODING: chunked", false, &ev), HTTP_OK);
    CHECK(t, (g_p.flags & HTTP_F_TE) != 0u);
}

static void t_transfer_encoding_values(ctest_t *t) {
    static const char *const good[] = {"chunked", "Chunked", "CHUNKED", "cHuNkEd", "  chunked  ", "\tchunked\t"};
    static const char *const bad[] = {"gzip", "chunked, gzip", "gzip, chunked", "chunke", "chunkedd", "", " ", "identity",
        "xchunked", "chunkedx", "chunked;q=1", "chunk ed", "chunked,", "0"};
    char line[64] = "transfer-encoding:";
    http_event_t ev;
    size_t i;
    for (i = 0; i < NELEM(good); i++) {
        size_t vl = strlen(good[i]);
        memcpy(line + 18, good[i], vl);
        pinit(200, true);
        g_p.flags |= HTTP_F_CR;
        CHECK_EQ_I64(t, hl(line, 18 + vl, false, &ev), HTTP_OK);
        CHECK(t, (g_p.flags & HTTP_F_TE) != 0u && (g_p.flags & HTTP_F_CL) == 0u);
        CHECK(t, (g_p.flags & HTTP_F_MINOR1) != 0u && (g_p.flags & HTTP_F_CR) != 0u);
        CHECK_EQ_I64(t, ev.kind, HTTP_EV_HEADER);
    }
    for (i = 0; i < NELEM(bad); i++) {
        size_t vl = strlen(bad[i]);
        memcpy(line + 18, bad[i], vl);
        pinit(200, true);
        CHECK_EQ_I64(t, hl(line, 18 + vl, false, &ev), HTTP_E_FRAMING);
    }
}

static void t_transfer_encoding_letters(ctest_t *t) {
    static const char lower[] = "chunked";
    static const char upper[] = "CHUNKED";
    char line[64] = "transfer-encoding:";
    http_event_t ev;
    size_t k;
    for (k = 0; k < 7; k++) {
        char word[8];
        memcpy(word, lower, 8);
        word[k] = 'z';
        memcpy(line + 18, word, 7);
        pinit(200, true);
        CHECK_EQ_I64(t, hl(line, 25, false, &ev), HTTP_E_FRAMING);
        word[k] = (char)(lower[k] - 32);
        memcpy(line + 18, word, 7);
        pinit(200, true);
        CHECK_EQ_I64(t, hl(line, 25, false, &ev), HTTP_OK);
        memcpy(word, upper, 8);
        word[k] = (char)(upper[k] + 1);
        memcpy(line + 18, word, 7);
        pinit(200, true);
        CHECK_EQ_I64(t, hl(line, 25, false, &ev), HTTP_E_FRAMING);
        word[k] = (char)(lower[k] - 1);
        memcpy(line + 18, word, 7);
        pinit(200, true);
        CHECK_EQ_I64(t, hl(line, 25, false, &ev), HTTP_E_FRAMING);
    }
}

static void t_transfer_encoding_rules(ctest_t *t) {
    static const int plain[] = {100, 200, 203, 205, 303, 305, 404, 599};
    char line[64] = "transfer-encoding: chunked";
    http_event_t ev;
    size_t i;
    pinit(200, false);
    CHECK_EQ_I64(t, hl(line, 26, false, &ev), HTTP_E_FRAMING);
    pinit(200, true);
    CHECK_EQ_I64(t, hl(line, 26, false, &ev), HTTP_OK);
    CHECK_EQ_I64(t, hl(line, 26, false, &ev), HTTP_E_FRAMING);
    pinit(204, true);
    CHECK_EQ_I64(t, hl(line, 26, false, &ev), HTTP_E_FRAMING);
    pinit(304, true);
    CHECK_EQ_I64(t, hl(line, 26, false, &ev), HTTP_E_FRAMING);
    for (i = 0; i < NELEM(plain); i++) {
        pinit(plain[i], true);
        CHECK_EQ_I64(t, hl(line, 26, false, &ev), HTTP_OK);
    }
    pinit(200, true);
    g_p.flags |= HTTP_F_CL;
    CHECK_EQ_I64(t, hl(line, 26, false, &ev), HTTP_E_FRAMING);
}

static void t_trailers(ctest_t *t) {
    http_event_t ev;
    pinit(200, true);
    CHECK_EQ_I64(t, HL("X-Checksum: abc", true, &ev), HTTP_OK);
    CHECK_EQ_I64(t, ev.kind, HTTP_EV_TRAILER);
    CHECK(t, STR_IS(ev.name, "x-checksum"));
    CHECK(t, STR_IS(ev.value, "abc"));
    CHECK_EQ_U64(t, g_p.flags, HTTP_F_MINOR1);
    CHECK_EQ_I64(t, HL("content-length: 5", true, &ev), HTTP_E_FRAMING);
    CHECK_EQ_I64(t, HL("Content-Length: 5", true, &ev), HTTP_E_FRAMING);
    CHECK_EQ_I64(t, HL("content-length: x", true, &ev), HTTP_E_FRAMING);
    CHECK_EQ_I64(t, HL("content-length:", true, &ev), HTTP_E_FRAMING);
    CHECK_EQ_I64(t, HL("transfer-encoding: chunked", true, &ev), HTTP_E_FRAMING);
    CHECK_EQ_I64(t, HL("Transfer-Encoding: gzip", true, &ev), HTTP_E_FRAMING);
    CHECK_EQ_I64(t, HL("transfer-encoding:", true, &ev), HTTP_E_FRAMING);
    pinit(204, false);
    CHECK_EQ_I64(t, HL("x-a: b", true, &ev), HTTP_OK);
    pinit(200, true);
    g_p.flags |= HTTP_F_CL;
    g_p.content_length = 9;
    CHECK_EQ_I64(t, HL("content-length: 5", true, &ev), HTTP_E_FRAMING);
    CHECK_EQ_I64(t, HL("x-a: b", true, &ev), HTTP_OK);
    CHECK_EQ_U64(t, g_p.content_length, 9);
}

typedef struct end_row_t {
    int status;
    unsigned flags;
    uint64_t cl;
    http_framing_t framing;
    uint64_t ev_cl;
    int state;
    uint64_t remaining;
} end_row_t;

static const end_row_t k_end_rows[] = {
    {200, 0, 0, HTTP_FRAMING_CLOSE, 0, HTTP_ST_BODY_CLOSE, 0},
    {200, HTTP_F_MINOR1, 0, HTTP_FRAMING_CLOSE, 0, HTTP_ST_BODY_CLOSE, 0},
    {200, HTTP_F_CR, 0, HTTP_FRAMING_CLOSE, 0, HTTP_ST_BODY_CLOSE, 0},
    {200, HTTP_F_TE | HTTP_F_MINOR1, 0, HTTP_FRAMING_CHUNKED, 0, HTTP_ST_CHUNK_SIZE, 0},
    {404, HTTP_F_TE | HTTP_F_MINOR1 | HTTP_F_CR, 0, HTTP_FRAMING_CHUNKED, 0, HTTP_ST_CHUNK_SIZE, 0},
    {200, HTTP_F_CL, 0, HTTP_FRAMING_LENGTH, 0, HTTP_ST_END_PENDING, 0},
    {200, HTTP_F_CL | HTTP_F_MINOR1, 1, HTTP_FRAMING_LENGTH, 1, HTTP_ST_BODY_LENGTH, 1},
    {200, HTTP_F_CL, 5, HTTP_FRAMING_LENGTH, 5, HTTP_ST_BODY_LENGTH, 5},
    {500, HTTP_F_CL, 4294967296ull, HTTP_FRAMING_LENGTH, 4294967296ull, HTTP_ST_BODY_LENGTH, 4294967296ull},
    {200, HTTP_F_CL, UINT64_MAX, HTTP_FRAMING_LENGTH, UINT64_MAX, HTTP_ST_BODY_LENGTH, UINT64_MAX},
    {203, HTTP_F_CL, 3, HTTP_FRAMING_LENGTH, 3, HTTP_ST_BODY_LENGTH, 3},
    {205, 0, 0, HTTP_FRAMING_CLOSE, 0, HTTP_ST_BODY_CLOSE, 0},
    {303, HTTP_F_CL, 3, HTTP_FRAMING_LENGTH, 3, HTTP_ST_BODY_LENGTH, 3},
    {305, 0, 0, HTTP_FRAMING_CLOSE, 0, HTTP_ST_BODY_CLOSE, 0},
    {204, 0, 0, HTTP_FRAMING_NONE, 0, HTTP_ST_END_PENDING, 0},
    {204, HTTP_F_CL, 0, HTTP_FRAMING_NONE, 0, HTTP_ST_END_PENDING, 0},
    {204, HTTP_F_MINOR1, 0, HTTP_FRAMING_NONE, 0, HTTP_ST_END_PENDING, 0},
    {304, 0, 0, HTTP_FRAMING_NONE, 0, HTTP_ST_END_PENDING, 0},
    {304, HTTP_F_CL | HTTP_F_MINOR1, 0, HTTP_FRAMING_NONE, 0, HTTP_ST_END_PENDING, 0},
};

static void t_headers_end(ctest_t *t) {
    size_t i;
    for (i = 0; i < NELEM(k_end_rows); i++) {
        http_event_t ev;
        const end_row_t *r = &k_end_rows[i];
        memset(&ev, 0, sizeof ev);
        pinit(r->status, false);
        g_p.flags = r->flags;
        g_p.content_length = r->cl;
        g_p.remaining = 12345;
        CHECK_EQ_I64(t, http_headers_end(&g_p, &ev), HTTP_OK);
        CHECK_EQ_I64(t, ev.kind, HTTP_EV_HEADERS_END);
        CHECK_EQ_I64(t, ev.framing, r->framing);
        CHECK_EQ_U64(t, ev.content_length, r->ev_cl);
        CHECK_EQ_I64(t, g_p.state, r->state);
        if (r->framing == HTTP_FRAMING_LENGTH) {
            CHECK_EQ_U64(t, g_p.remaining, r->remaining);
        }
        CHECK_EQ_U64(t, g_p.flags, r->flags);
    }
}

typedef struct flow_row_t {
    int status;
    const char *line;
    http_framing_t framing;
    uint64_t length;
    int state;
} flow_row_t;

static const flow_row_t k_flow_rows[] = {
    {200, "Content-Length: 12", HTTP_FRAMING_LENGTH, 12, HTTP_ST_BODY_LENGTH},
    {200, "Transfer-Encoding: chunked", HTTP_FRAMING_CHUNKED, 0, HTTP_ST_CHUNK_SIZE},
    {200, "Host: example", HTTP_FRAMING_CLOSE, 0, HTTP_ST_BODY_CLOSE},
    {204, "Content-Length: 0", HTTP_FRAMING_NONE, 0, HTTP_ST_END_PENDING},
    {200, "Content-Length: 0", HTTP_FRAMING_LENGTH, 0, HTTP_ST_END_PENDING},
};

static void t_head_to_end(ctest_t *t) {
    size_t i;
    for (i = 0; i < NELEM(k_flow_rows); i++) {
        http_event_t ev;
        const flow_row_t *r = &k_flow_rows[i];
        pinit(r->status, true);
        if (i == 0) {
            CHECK_EQ_I64(t, HL("Host: example", false, &ev), HTTP_OK);
        }
        CHECK_EQ_I64(t, hl(r->line, strlen(r->line), false, &ev), HTTP_OK);
        CHECK_EQ_I64(t, http_headers_end(&g_p, &ev), HTTP_OK);
        CHECK_EQ_I64(t, ev.framing, r->framing);
        CHECK_EQ_U64(t, ev.content_length, r->length);
        CHECK_EQ_I64(t, g_p.state, r->state);
        if (r->framing == HTTP_FRAMING_LENGTH) {
            CHECK_EQ_U64(t, g_p.remaining, r->length);
        }
    }
}

CTEST_SUITE("httphdr_framing",
    {"content_length_values", t_content_length_values},
    {"content_length_statuses", t_content_length_statuses},
    {"content_length_conflicts", t_content_length_conflicts},
    {"framing_names", t_framing_names},
    {"transfer_encoding_values", t_transfer_encoding_values},
    {"transfer_encoding_letters", t_transfer_encoding_letters},
    {"transfer_encoding_rules", t_transfer_encoding_rules},
    {"trailers", t_trailers},
    {"headers_end", t_headers_end},
    {"head_to_end", t_head_to_end})
