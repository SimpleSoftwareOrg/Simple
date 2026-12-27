#include <string.h>

#include "ctest/ctest.h"
#include "tls_peer.h"
#include "lib/io/tls_stream/tests/kit.h"
#include "lib/io/tls_stream/tests/split_early_kit.h"

#define EARLY_PARTS 7U

static tls_stream_t g_s;
static unsigned char g_buf[8192];

static ports_stream_err_t open_split(ports_stream_t *p, bool tls12, size_t first, size_t every)
{
    tls_stream_kit_reset();
    kit()->recv_cut_at = first;
    kit()->recv_max = every;
    return tls_stream_kit_open(&g_s, p, (kit_dial){TLS_PEER_EC_VALID, tls12, kit_ca_root(), TLS_PEER_HOST, KIT_DEADLINE});
}

static void close_up(ctest_t *t, ports_stream_t p)
{
    CHECK_EQ_I64(t, p.ops->close(p.ctx), PORTS_STREAM_OK);
    CHECK_EQ_U64(t, tls_stream_heap_used(&g_s), 0);
    kit_done(&g_s);
}

void tls_stream_split_early_handshake(ctest_t *t, bool tls12, size_t part)
{
    ports_stream_t p;
    size_t k;
    for (k = 1 + part; k <= 140; k += EARLY_PARTS) {
        CHECK_EQ_I64(t, open_split(&p, tls12, k, 0), PORTS_STREAM_OK);
        CHECK(t, tls_stream_kit_exchange(p, 40, 40, 40));
        CHECK(t, kit()->calls[KIT_OP_RECV] >= 2);
        close_up(t, p);
    }
}

void tls_stream_split_early_later(ctest_t *t, bool tls12, size_t low, size_t high)
{
    ports_stream_t p;
    size_t k;
    for (k = low; k < high; k += 97) {
        CHECK_EQ_I64(t, open_split(&p, tls12, k, 0), PORTS_STREAM_OK);
        CHECK(t, tls_stream_kit_exchange(p, 40, 40, 40));
        close_up(t, p);
    }
}

void tls_stream_split_early_one_byte(ctest_t *t, bool tls12)
{
    ports_stream_t p;
    CHECK_EQ_I64(t, open_split(&p, tls12, 0, 1), PORTS_STREAM_OK);
    CHECK(t, tls_stream_kit_exchange(p, 100, 600, 128));
    CHECK(t, kit()->calls[KIT_OP_RECV] > 1000);
    close_up(t, p);
}

static size_t read_record(ctest_t *t, ports_stream_t p, size_t want)
{
    size_t got = 0;
    size_t calls = 0;
    while (got < want && calls < 400) {
        size_t n = 0;
        CHECK_EQ_I64(t, p.ops->read(p.ctx, g_buf + 4000 + got, want - got, &n), PORTS_STREAM_OK);
        if (n == 0 || n > want - got) {
            break;
        }
        got += n;
        calls++;
    }
    return got;
}

void tls_stream_split_early_app_records(ctest_t *t, bool tls12)
{
    ports_stream_t p;
    size_t k;
    CHECK_EQ_I64(t, open_split(&p, tls12, 0, 0), PORTS_STREAM_OK);
    kit_fill(g_buf, 300, 3);
    for (k = 1; k <= 330; k++) {
        CHECK_EQ_I64(t, kit_peer_send(g_buf, 300), 0);
        kit_split_next_recv(k);
        CHECK_EQ_U64(t, read_record(t, p, 300), 300);
        CHECK_EQ_I64(t, memcmp(g_buf, g_buf + 4000, 300), 0);
    }
    close_up(t, p);
}

void tls_stream_split_early_sends(ctest_t *t, bool tls12)
{
    static const size_t caps[] = {1, 2, 3, 5, 7, 64, 1000};
    ports_stream_t p;
    size_t i;
    for (i = 0; i < sizeof caps / sizeof caps[0]; i++) {
        tls_stream_kit_reset();
        kit()->send_max = caps[i];
        CHECK_EQ_I64(t, tls_stream_kit_open(&g_s, &p, (kit_dial){TLS_PEER_EC_VALID, tls12, kit_ca_root(), TLS_PEER_HOST, KIT_DEADLINE}), PORTS_STREAM_OK);
        CHECK(t, tls_stream_kit_exchange(p, 300, 300, 300));
        CHECK(t, kit()->calls[KIT_OP_SEND] >= (caps[i] == 1000 ? 2U : 3U));
        close_up(t, p);
    }
}
