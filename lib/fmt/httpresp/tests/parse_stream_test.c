/* Tests for http/http.h: parser streams large bodies in bounded memory. Public header only. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "ctest/ctest.h"
#include "lib/fmt/httpresp/httpresp.h"

#define LIT(s) ((core_str_t){(s), sizeof(s) - 1})

#define HEAD "HTTP/1.1 200 OK\r\n"
#define TE "Transfer-Encoding: chunked\r\n"

static http_parser_t g_p;
static char g_msg[1u << 19];
static size_t g_len;
static bool g_over;

static void m_put(const char *s, size_t n) {
    if (n > sizeof g_msg - g_len) {
        g_over = true;
        return;
    }
    memcpy(g_msg + g_len, s, n);
    g_len += n;
}
static void m_str(const char *s) { m_put(s, strlen(s)); }
static void m_rep(char c, size_t n) {
    size_t i;
    for (i = 0; i < n; i++) {
        m_put(&c, 1);
    }
}
static void reset(void) {
    g_len = 0;
    g_over = false;
}

/* ---- streaming: memory does not grow with the body --------------------------------------------------------- */
static unsigned char g_piece[4096];

static unsigned char pat(uint64_t i) { return (unsigned char)((i * 7u + 3u) & 0xffu); }

typedef struct stream_spec_t {
    core_str_t head;
    uint64_t total;
    size_t step;
} stream_spec_t;

static core_str_t next_pattern_slice(uint64_t *fed, uint64_t total, size_t step) {
    size_t n = step;
    size_t k;
    if (n > total - *fed) {
        n = (size_t)(total - *fed);
    }
    for (k = 0; k < n; k++) {
        g_piece[k] = pat(*fed + k);
    }
    *fed += n;
    return (core_str_t){(const char *)g_piece, n};
}

static bool check_pattern_data(core_str_t data, uint64_t *got) {
    size_t k;
    bool bad = false;
    for (k = 0; k < data.len; k++) {
        bad = bad || (unsigned char)data.ptr[k] != pat(*got + k);
    }
    *got += data.len;
    return bad;
}

static void check_stream_ended(ctest_t *t, unsigned guard, bool bad) {
    CHECK(t, guard < 8000000u);
    CHECK(t, !bad);
}

static uint64_t stream_body(ctest_t *t, const stream_spec_t *spec, int *saw_end) {
    core_str_t in = spec->head;
    http_event_t ev;
    uint64_t got = 0, fed = 0;
    unsigned guard = 0;
    bool bad = false;
    *saw_end = 0;
    CHECK(t, http_parser_init(&g_p));
    while (guard++ < 8000000u) {
        http_status_t rc = http_parser_next(&g_p, &in, &ev);
        if (rc != HTTP_OK) {
            CHECK_EQ_I64(t, rc, HTTP_OK);
            return got;
        }
        if (ev.kind == HTTP_EV_BODY) {
            bad = check_pattern_data(ev.data, &got) || bad;
        } else if (ev.kind == HTTP_EV_END) {
            *saw_end = 1;
            break;
        } else if (ev.kind == HTTP_EV_NONE) {
            if (fed >= spec->total) {
                break;
            }
            in = next_pattern_slice(&fed, spec->total, spec->step);
        }
    }
    check_stream_ended(t, guard, bad);
    return got;
}

static void t_stream_content_length(ctest_t *t) {
    static const char head[] = HEAD "Content-Length: 3145728\r\n\r\n";
    stream_spec_t s1 = {LIT(head), 3145728u, sizeof g_piece};
    stream_spec_t s2 = {LIT(head), 3145728u, 1000};
    int end;
    CHECK_EQ_U64(t, stream_body(t, &s1, &end), 3145728u);
    CHECK_EQ_I64(t, end, 1);
    CHECK_EQ_U64(t, stream_body(t, &s2, &end), 3145728u);
    CHECK_EQ_I64(t, end, 1);
}

static void t_stream_byte_wise(ctest_t *t) {
    static const char head[] = HEAD "Content-Length: 300000\r\n\r\n";
    stream_spec_t spec = {LIT(head), 300000u, 1};
    int end;
    CHECK_EQ_U64(t, stream_body(t, &spec, &end), 300000u);
    CHECK_EQ_I64(t, end, 1);
}

static void t_stream_huge_declared_length(ctest_t *t) {
    static const char head[] = HEAD "Content-Length: 18446744073709551615\r\n\r\n";
    static const char head2[] = HEAD "Content-Length: 4294967296\r\n\r\n";
    stream_spec_t s1 = {LIT(head), 1048576u, sizeof g_piece};
    stream_spec_t s2 = {LIT(head2), 1048576u, sizeof g_piece};
    int end;
    CHECK_EQ_U64(t, stream_body(t, &s1, &end), 1048576u);
    CHECK_EQ_I64(t, end, 0);
    CHECK_EQ_U64(t, stream_body(t, &s2, &end), 1048576u);
    CHECK_EQ_I64(t, end, 0);
}

static void t_stream_close(ctest_t *t) {
    static const char head[] = HEAD "\r\n";
    stream_spec_t spec = {LIT(head), 2097152u, sizeof g_piece};
    int end;
    CHECK_EQ_U64(t, stream_body(t, &spec, &end), 2097152u);
    CHECK_EQ_I64(t, end, 0);
}

static size_t build_chunked_message(ctest_t *t, size_t chunks) {
    size_t k;
    reset();
    for (k = 0; k < chunks; k++) {
        m_str("400\r\n");
        m_rep('p', 1024);
        m_str("\r\n");
    }
    m_str("0\r\n\r\n");
    CHECK(t, !g_over);
    return g_len;
}

static bool check_fill_byte(core_str_t data, uint64_t *got) {
    size_t k;
    bool bad = false;
    for (k = 0; k < data.len; k++) {
        bad = bad || data.ptr[k] != 'p';
    }
    *got += data.len;
    return bad;
}

typedef struct chunk_feed_t {
    size_t total;
    size_t step;
    size_t off;
    size_t sent;
} chunk_feed_t;

static bool next_chunk_slice(chunk_feed_t *feed, core_str_t *in) {
    size_t n = feed->step < feed->total - feed->off ? feed->step : feed->total - feed->off;
    if (n == 0) {
        return false;
    }
    *in = (core_str_t){g_msg + feed->off, n};
    feed->off += n;
    feed->sent++;
    return true;
}

typedef struct chunk_state_t {
    chunk_feed_t feed;
    core_str_t in;
    uint64_t got;
    bool bad;
    bool ended;
} chunk_state_t;

static bool step_chunked_event(const http_event_t *ev, chunk_state_t *state) {
    if (ev->kind == HTTP_EV_BODY) {
        state->bad = state->bad || check_fill_byte(ev->data, &state->got);
        return true;
    }
    if (ev->kind == HTTP_EV_END) {
        state->ended = true;
        return false;
    }
    if (ev->kind == HTTP_EV_NONE) {
        return next_chunk_slice(&state->feed, &state->in);
    }
    return true;
}

static void chunked_stream(ctest_t *t, size_t chunks, size_t step) {
    static const char head[] = HEAD TE "\r\n";
    chunk_state_t state = {{build_chunked_message(t, chunks), step, 0, 0}, {head, sizeof head - 1}, 0, false, false};
    http_event_t ev;
    unsigned guard = 0;
    CHECK(t, http_parser_init(&g_p));
    while (guard++ < 4000000u) {
        http_status_t rc = http_parser_next(&g_p, &state.in, &ev);
        if (rc != HTTP_OK) {
            CHECK_EQ_I64(t, rc, HTTP_OK);
            return;
        }
        if (!step_chunked_event(&ev, &state)) {
            break;
        }
    }
    CHECK(t, state.feed.sent > 0 && !state.bad && state.ended);
    CHECK_EQ_U64(t, state.got, (uint64_t)chunks * 1024u);
}

static void t_stream_chunked(ctest_t *t) {
    chunked_stream(t, 300, 4096);
    chunked_stream(t, 300, 1000);
    chunked_stream(t, 64, 1);
    chunked_stream(t, 1, 7);
}

CTEST_SUITE("http_parse_stream",
            { "stream_content_length", t_stream_content_length },
            { "stream_byte_wise", t_stream_byte_wise },
            { "stream_huge_declared_length", t_stream_huge_declared_length },
            { "stream_close", t_stream_close },
            { "stream_chunked", t_stream_chunked })
