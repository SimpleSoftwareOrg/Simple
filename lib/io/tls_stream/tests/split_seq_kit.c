#include <string.h>

#include "ctest/ctest.h"
#include "tls_peer.h"
#include "lib/io/tls_stream/tests/kit.h"
#include "lib/io/tls_stream/tests/split_seq_kit.h"

#define SEQ_MAX_CALLS 128u
#define SEQ_MAX_SEEN 320u

typedef struct seq_log_t {
    size_t count;
    size_t lens[SEQ_MAX_CALLS];
    size_t total;
    size_t first_short_pos;
    size_t first_short_call;
    bool saw_short;
    bool saw_late_short;
} seq_log_t;

typedef struct seq_key_t {
    uint64_t high;
    uint64_t low;
} seq_key_t;

static tls_stream_t g_stream;
static const tls_stream_transport_ops_t *g_base_ops;
static seq_log_t g_recv_log;
static seq_log_t g_send_log;
static seq_key_t g_seen_keys[SEQ_MAX_SEEN];
static size_t g_seen_key_count;
static size_t g_seen_pos[SEQ_MAX_SEEN];
static size_t g_seen_pos_count;
static bool g_track_recv;

static void log_step(seq_log_t *log, size_t ask, size_t got)
{
    size_t call_idx = log->count;
    if (log->count < SEQ_MAX_CALLS) {
        log->lens[log->count] = got;
        log->count++;
    }
    log->total += got;
    if (got < ask && !log->saw_short) {
        log->saw_short = true;
        log->first_short_pos = log->total;
        log->first_short_call = call_idx;
        if (call_idx >= 1u) {
            log->saw_late_short = true;
        }
    }
}

static int wrap_connect(tls_stream_tctx_t *ctx, core_str_t host, uint16_t port, uint64_t deadline_ms)
{
    return g_base_ops->connect(ctx, host, port, deadline_ms);
}

static long wrap_send(tls_stream_tctx_t *ctx, const void *buf, size_t len)
{
    long got = g_base_ops->send(ctx, buf, len);
    if (got > 0) {
        log_step(&g_send_log, len, (size_t) got);
    }
    return got;
}

static long wrap_recv(tls_stream_tctx_t *ctx, void *buf, size_t cap)
{
    long got = g_base_ops->recv(ctx, buf, cap);
    if (got > 0 && g_track_recv) {
        log_step(&g_recv_log, cap, (size_t) got);
    }
    return got;
}

static int wrap_wait(tls_stream_tctx_t *ctx, bool for_write, uint64_t deadline_ms)
{
    return g_base_ops->wait(ctx, for_write, deadline_ms);
}

static void wrap_close(tls_stream_tctx_t *ctx)
{
    g_base_ops->close(ctx);
}

static const tls_stream_transport_ops_t g_wrap_ops = {
    wrap_connect, wrap_send, wrap_recv, wrap_wait, wrap_close
};

static void reset_seen(void)
{
    g_seen_key_count = 0;
    g_seen_pos_count = 0;
}

static seq_key_t hash_log(const seq_log_t *log)
{
    seq_key_t key = {UINT64_C(14695981039346656037), UINT64_C(1099511628211)};
    size_t idx;
    key.high = (key.high ^ (uint64_t) log->count) * UINT64_C(1099511628211);
    key.low = (key.low ^ (uint64_t) log->total) * UINT64_C(14695981039346656037);
    for (idx = 0; idx < log->count; idx++) {
        key.high = (key.high ^ (uint64_t) log->lens[idx]) * UINT64_C(1099511628211);
        key.low = (key.low ^ ((uint64_t) log->lens[idx] + idx * 131U)) * UINT64_C(14695981039346656037);
    }
    return key;
}

static void record_key(seq_key_t key)
{
    size_t idx;
    for (idx = 0; idx < g_seen_key_count; idx++) {
        if (g_seen_keys[idx].high == key.high && g_seen_keys[idx].low == key.low) {
            return;
        }
    }
    if (g_seen_key_count < SEQ_MAX_SEEN) {
        g_seen_keys[g_seen_key_count++] = key;
    }
}

static void record_pos(size_t pos)
{
    size_t idx;
    for (idx = 0; idx < g_seen_pos_count; idx++) {
        if (g_seen_pos[idx] == pos) {
            return;
        }
    }
    if (g_seen_pos_count < SEQ_MAX_SEEN) {
        g_seen_pos[g_seen_pos_count++] = pos;
    }
}

static ports_stream_err_t open_wrapped(ports_stream_t *prt, bool tls12, size_t cut, bool cut_send)
{
    tls_stream_config_t cfg;
    tls_stream_kit_reset();
    memset(&g_recv_log, 0, sizeof g_recv_log);
    memset(&g_send_log, 0, sizeof g_send_log);
    g_track_recv = true;
    if (cut_send) {
        kit()->send_cut_at = cut;
    } else {
        kit()->recv_cut_at = cut;
    }
    if (kit_peer_start(TLS_PEER_EC_VALID, tls12) != 0) {
        return PORTS_STREAM_E_ARG;
    }
    cfg = tls_stream_kit_config(kit_ca_root());
    g_base_ops = cfg.transport.ops;
    cfg.transport.ops = &g_wrap_ops;
    if (!tls_stream_init(&g_stream, &cfg)) {
        return PORTS_STREAM_E_ARG;
    }
    *prt = tls_stream_port(&g_stream);
    return prt->ops->connect(prt->ctx, core_str_from_cstr(TLS_PEER_HOST), (uint16_t) KIT_PORT, KIT_DEADLINE);
}

void tls_stream_seq_check_handshake_distinct(ctest_t *tst, const tls_stream_seq_hs_cfg_t *cfg)
{
    size_t cut;
    size_t late_shorts = 0;
    reset_seen();
    for (cut = cfg->low; cut <= cfg->high; cut++) {
        ports_stream_t prt;
        const seq_log_t *log = cfg->cut_send ? &g_send_log : &g_recv_log;
        CHECK_EQ_I64(tst, open_wrapped(&prt, cfg->tls12, cut, cfg->cut_send), PORTS_STREAM_OK);
        g_track_recv = false;
        CHECK_EQ_I64(tst, prt.ops->close(prt.ctx), PORTS_STREAM_OK);
        kit_done(&g_stream);
        record_key(hash_log(log));
        if (log->saw_short) {
            record_pos(log->first_short_pos);
        }
        if (log->saw_late_short) {
            late_shorts++;
        }
    }
    CHECK(tst, g_seen_key_count >= cfg->min_keys);
    CHECK(tst, g_seen_pos_count >= cfg->min_pos);
    if (!cfg->cut_send) {
        CHECK(tst, late_shorts >= cfg->min_late);
    }
}

static void read_app_payload(ctest_t *tst, ports_stream_t prt, unsigned char *recvbuf, size_t want)
{
    size_t got = 0;
    size_t tries = 0;
    while (got < want && tries < 400u) {
        size_t chunk = 0;
        CHECK_EQ_I64(tst, prt.ops->read(prt.ctx, recvbuf + got, want - got, &chunk), PORTS_STREAM_OK);
        if (chunk == 0u || chunk > want - got) {
            break;
        }
        got += chunk;
        tries++;
    }
    CHECK_EQ_U64(tst, got, want);
}

void tls_stream_seq_check_app_distinct(ctest_t *tst, bool tls12)
{
    ports_stream_t prt;
    static unsigned char payload[300];
    static unsigned char recvbuf[4000];
    size_t cut;
    size_t late_shorts = 0;
    reset_seen();
    CHECK_EQ_I64(tst, open_wrapped(&prt, tls12, 0u, false), PORTS_STREAM_OK);
    kit_fill(payload, sizeof payload, 3u);
    for (cut = 1; cut <= 300; cut++) {
        memset(&g_recv_log, 0, sizeof g_recv_log);
        CHECK_EQ_I64(tst, kit_peer_send(payload, sizeof payload), 0);
        kit_split_next_recv(cut);
        read_app_payload(tst, prt, recvbuf, sizeof payload);
        CHECK_EQ_I64(tst, memcmp(recvbuf, payload, sizeof payload), 0);
        record_key(hash_log(&g_recv_log));
        if (g_recv_log.saw_late_short) {
            late_shorts++;
        }
    }
    CHECK_EQ_I64(tst, prt.ops->close(prt.ctx), PORTS_STREAM_OK);
    kit_done(&g_stream);
    CHECK(tst, g_seen_key_count >= 290u);
    CHECK(tst, late_shorts >= 285u);
}

void tls_stream_seq_check_bounds(ctest_t *tst)
{
    ports_stream_t prt;
    size_t base;
    CHECK_EQ_I64(tst, open_wrapped(&prt, false, 0u, false), PORTS_STREAM_OK);
    base = kit()->delivered_total;
    CHECK(tst, base > 0u);
    kit()->first_recv_max = 77u;
    kit()->recv_cut_pos = 9u;
    kit()->recv_cut_short = true;
    kit_split_next_recv(10u);
    CHECK_EQ_U64(tst, kit()->recv_cut_at, base + 10u);
    CHECK_EQ_U64(tst, kit()->recv_cut_pos, 0u);
    CHECK(tst, !kit()->recv_cut_short);
    CHECK_EQ_U64(tst, kit()->first_recv_max, 77u);
    kit_split_next_recv(0u);
    CHECK_EQ_U64(tst, kit()->recv_cut_at, 0u);
    kit_split_next_recv(SIZE_MAX - base);
    CHECK_EQ_U64(tst, kit()->recv_cut_at, SIZE_MAX);
    if (base > 0u) {
        kit_split_next_recv(SIZE_MAX - base + 1u);
        CHECK_EQ_U64(tst, kit()->recv_cut_at, SIZE_MAX);
    }
    kit_split_next_recv(SIZE_MAX);
    CHECK_EQ_U64(tst, kit()->recv_cut_at, SIZE_MAX);
    CHECK_EQ_U64(tst, kit()->first_recv_max, 77u);
    CHECK_EQ_I64(tst, prt.ops->close(prt.ctx), PORTS_STREAM_OK);
    kit_done(&g_stream);
}
