#include "ctest/ctest.h"
#include "lib/io/tls_stream/tests/split_cut_kit.h"

static void check_part(ctest_t *tst, size_t low, size_t high, unsigned mode)
{
    tls_stream_split_cfg_t cfg = {false, false, low, high, mode == 1u, mode == 2u, mode == 3u, 0};
    tls_stream_split_check_range(tst, &cfg);
}

static void t_recv_tls13_301_315(ctest_t *tst) { check_part(tst, 301, 315, 0u); }
static void t_recv_tls13_316_330(ctest_t *tst) { check_part(tst, 316, 330, 0u); }
static void t_recv_tls13_331_345(ctest_t *tst) { check_part(tst, 331, 345, 0u); }
static void t_recv_tls13_346_360(ctest_t *tst) { check_part(tst, 346, 360, 0u); }
static void t_recv_tls13_361_375(ctest_t *tst) { check_part(tst, 361, 375, 0u); }

CTEST_SUITE("tls_stream_split_recv_tls13_e",
    { "recv_tls13_301_315", t_recv_tls13_301_315 },
    { "recv_tls13_316_330", t_recv_tls13_316_330 },
    { "recv_tls13_331_345", t_recv_tls13_331_345 },
    { "recv_tls13_346_360", t_recv_tls13_346_360 },
    { "recv_tls13_361_375", t_recv_tls13_361_375 })
