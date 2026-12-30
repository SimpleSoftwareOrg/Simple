#include <stdint.h>
#include <string.h>
#include <sys/random.h>

#include "ctest/ctest.h"
#include "tls_peer.h"
#include "lib/io/tls_stream/tests/kit.h"
#include "lib/io/tls_stream/tests/split_cut_kit.h"

#define SPLIT_MAX_SPAN 64u
#define SPLIT_RANDOM_SEED UINT64_C(9)

static uint64_t g_split_random;

static tls_stream_t g_split_stream;
static size_t g_split_hits[SPLIT_MAX_SPAN];
static const tls_stream_transport_ops_t *g_split_base_ops;
static bool g_split_track;
static bool g_split_cut_send;
static size_t g_split_target;
static size_t g_split_obs_pos;
static size_t g_split_obs_hit;
static bool g_split_obs_short;

typedef struct split_run_t {
    size_t total;
    size_t cut_pos;
    bool cut_short;
} split_run_t;

static unsigned char next_random_byte(void)
{
    uint64_t mixed;
    g_split_random += UINT64_C(0x9E3779B97F4A7C15);
    mixed = (g_split_random ^ (g_split_random >> 30)) * UINT64_C(0xBF58476D1CE4E5B9);
    mixed = (mixed ^ (mixed >> 27)) * UINT64_C(0x94D049BB133111EB);
    return (unsigned char) (mixed >> 56);
}

ssize_t getrandom(void *buf, size_t len, unsigned int flags)
{
    unsigned char *out = buf;
    size_t pos;
    (void) flags;
    for (pos = 0; pos < len; pos++) {
        out[pos] = next_random_byte();
    }
    return (ssize_t) len;
}

static void observe_io(bool is_send, size_t ask, size_t got)
{
    if (!g_split_track || is_send != g_split_cut_send) {
        return;
    }
    g_split_obs_pos += got;
    if (g_split_obs_pos == g_split_target) {
        g_split_obs_hit = g_split_obs_pos;
        g_split_obs_short = got < ask;
    }
}

static int split_connect(tls_stream_tctx_t *ctx, core_str_t host, uint16_t port, uint64_t deadline_ms)
{
    return g_split_base_ops->connect(ctx, host, port, deadline_ms);
}

static long split_send(tls_stream_tctx_t *ctx, const void *buf, size_t len)
{
    long got = g_split_base_ops->send(ctx, buf, len);
    if (got > 0) {
        observe_io(true, len, (size_t) got);
    }
    return got;
}

static long split_recv(tls_stream_tctx_t *ctx, void *buf, size_t cap)
{
    long got = g_split_base_ops->recv(ctx, buf, cap);
    if (got > 0) {
        observe_io(false, cap, (size_t) got);
    }
    return got;
}

static int split_wait(tls_stream_tctx_t *ctx, bool for_write, uint64_t deadline_ms)
{
    return g_split_base_ops->wait(ctx, for_write, deadline_ms);
}

static void split_close(tls_stream_tctx_t *ctx)
{
    g_split_base_ops->close(ctx);
}

static const tls_stream_transport_ops_t g_split_ops = {
    split_connect, split_send, split_recv, split_wait, split_close
};

static ports_stream_err_t open_split_wrapped(ports_stream_t *prt, const tls_stream_split_cfg_t *cfg, size_t cut)
{
    tls_stream_config_t stream_cfg;
    tls_stream_kit_reset();
    g_split_random = SPLIT_RANDOM_SEED;
    g_split_track = true;
    g_split_cut_send = cfg->cut_send;
    g_split_target = cut;
    g_split_obs_pos = 0;
    g_split_obs_hit = 0;
    g_split_obs_short = false;
    if (cfg->cut_send) {
        kit()->send_cut_at = cut;
    } else {
        kit()->recv_cut_at = cut;
    }
    if (kit_peer_start(TLS_PEER_EC_VALID, cfg->tls12) != 0) {
        return PORTS_STREAM_E_ARG;
    }
    stream_cfg = tls_stream_kit_config(kit_ca_root());
    g_split_base_ops = stream_cfg.transport.ops;
    stream_cfg.transport.ops = &g_split_ops;
    if (!tls_stream_init(&g_split_stream, &stream_cfg)) {
        return PORTS_STREAM_E_ARG;
    }
    *prt = tls_stream_port(&g_split_stream);
    return prt->ops->connect(prt->ctx, core_str_from_cstr(TLS_PEER_HOST), (uint16_t) KIT_PORT, KIT_DEADLINE);
}

static void run_split_handshake(ctest_t *tst, const tls_stream_split_cfg_t *cfg, size_t cut, split_run_t *out)
{
    ports_stream_t prt;
    CHECK_EQ_I64(tst, open_split_wrapped(&prt, cfg, cut), PORTS_STREAM_OK);
    g_split_track = false;
    out->total = g_split_obs_pos;
    out->cut_pos = g_split_obs_hit;
    out->cut_short = g_split_obs_short;
    CHECK(tst, tls_stream_kit_exchange(prt, 40, 40, 40));
    CHECK_EQ_I64(tst, prt.ops->close(prt.ctx), PORTS_STREAM_OK);
    CHECK_EQ_U64(tst, tls_stream_heap_used(&g_split_stream), 0);
    kit_done(&g_split_stream);
}

static void record_hit(ctest_t *tst, const tls_stream_split_cfg_t *cfg, size_t cut, const split_run_t *run)
{
    if (cut <= run->total) {
        CHECK_EQ_U64(tst, run->cut_pos, cut);
        if (run->cut_pos >= cfg->low && run->cut_pos <= cfg->high) {
            g_split_hits[run->cut_pos - cfg->low]++;
        }
    } else {
        CHECK_EQ_U64(tst, run->cut_pos, 0);
    }
}

static void check_hits(ctest_t *tst, const tls_stream_split_cfg_t *cfg, size_t min_total, size_t max_total)
{
    size_t pos;
    size_t checked = 0;
    if (cfg->is_past_end) {
        CHECK(tst, max_total < cfg->low);
        return;
    }
    for (pos = cfg->low; pos <= cfg->high; pos++) {
        size_t count = g_split_hits[pos - cfg->low];
        if (pos <= min_total) {
            CHECK_EQ_U64(tst, count, 1);
            checked++;
        } else {
            CHECK(tst, count <= 1);
        }
    }
    if (cfg->is_final) {
        CHECK(tst, max_total < cfg->high);
        CHECK(tst, min_total >= cfg->min_expected_len);
    } else if (!cfg->is_open_tail) {
        CHECK_EQ_U64(tst, checked, cfg->high - cfg->low + 1u);
    }
}

static bool valid_split_cfg(const tls_stream_split_cfg_t *cfg)
{
    unsigned modes = (cfg->is_final ? 1u : 0u) + (cfg->is_past_end ? 1u : 0u) + (cfg->is_open_tail ? 1u : 0u);
    return cfg->low >= 1u && cfg->high >= cfg->low && cfg->high - cfg->low < SPLIT_MAX_SPAN && modes <= 1u;
}

static void split_check_range_impl(ctest_t *tst, const tls_stream_split_cfg_t *cfg)
{
    size_t cut;
    size_t min_total = SIZE_MAX;
    size_t max_total = 0;
    size_t shorts = 0;
    if (!valid_split_cfg(cfg)) {
        CHECK(tst, false);
        return;
    }
    memset(g_split_hits, 0, sizeof g_split_hits);
    for (cut = cfg->low; cut <= cfg->high; cut++) {
        split_run_t run;
        run_split_handshake(tst, cfg, cut, &run);
        record_hit(tst, cfg, cut, &run);
        if (run.total < min_total) {
            min_total = run.total;
        }
        if (run.total > max_total) {
            max_total = run.total;
        }
        if (run.cut_short) {
            shorts++;
        }
    }
    CHECK_EQ_U64(tst, max_total, min_total);
    if (!cfg->is_past_end) {
        CHECK(tst, shorts >= 1u);
    }
    check_hits(tst, cfg, min_total, max_total);
}

void tls_stream_split_check_range(ctest_t *tst, const tls_stream_split_cfg_t *cfg)
{
    split_check_range_impl(tst, cfg);
}
