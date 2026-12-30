#include "ctest/ctest.h"
#include "lib/io/tls_stream/tests/split_cut_kit.h"

static void check_part(ctest_t *tst, size_t low, size_t high, unsigned mode)
{
    tls_stream_split_cfg_t cfg = {true, false, low, high, mode == 1u, mode == 2u, mode == 3u, 0};
    tls_stream_split_check_range(tst, &cfg);
}

static void t_recv_tls12_676_688(ctest_t *tst) { check_part(tst, 676, 688, 0u); }
static void t_recv_tls12_689_701(ctest_t *tst) { check_part(tst, 689, 701, 0u); }
static void t_recv_tls12_702_714(ctest_t *tst) { check_part(tst, 702, 714, 0u); }
static void t_recv_tls12_715_727(ctest_t *tst) { check_part(tst, 715, 727, 0u); }
static void t_recv_tls12_728_740(ctest_t *tst) { check_part(tst, 728, 740, 0u); }

CTEST_SUITE("tls_stream_split_recv_tls12_j",
    { "recv_tls12_676_688", t_recv_tls12_676_688 },
    { "recv_tls12_689_701", t_recv_tls12_689_701 },
    { "recv_tls12_702_714", t_recv_tls12_702_714 },
    { "recv_tls12_715_727", t_recv_tls12_715_727 },
    { "recv_tls12_728_740", t_recv_tls12_728_740 })
