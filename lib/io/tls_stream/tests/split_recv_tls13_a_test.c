#include "ctest/ctest.h"
#include "lib/io/tls_stream/tests/split_cut_kit.h"

static void check_part(ctest_t *tst, size_t low, size_t high, unsigned mode)
{
    tls_stream_split_cfg_t cfg = {false, false, low, high, mode == 1u, mode == 2u, mode == 3u, 0};
    tls_stream_split_check_range(tst, &cfg);
}

static void t_recv_tls13_001_015(ctest_t *tst) { check_part(tst, 1, 15, 0u); }
static void t_recv_tls13_016_030(ctest_t *tst) { check_part(tst, 16, 30, 0u); }
static void t_recv_tls13_031_045(ctest_t *tst) { check_part(tst, 31, 45, 0u); }
static void t_recv_tls13_046_060(ctest_t *tst) { check_part(tst, 46, 60, 0u); }
static void t_recv_tls13_061_075(ctest_t *tst) { check_part(tst, 61, 75, 0u); }

CTEST_SUITE("tls_stream_split_recv_tls13_a",
    { "recv_tls13_001_015", t_recv_tls13_001_015 },
    { "recv_tls13_016_030", t_recv_tls13_016_030 },
    { "recv_tls13_031_045", t_recv_tls13_031_045 },
    { "recv_tls13_046_060", t_recv_tls13_046_060 },
    { "recv_tls13_061_075", t_recv_tls13_061_075 })
