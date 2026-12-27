#include "ctest/ctest.h"
#include "lib/io/tls_stream/tests/split_cut_kit.h"

static void check_part(ctest_t *tst, size_t low, size_t high, unsigned mode)
{
    tls_stream_split_cfg_t cfg = {false, false, low, high, mode == 1u, mode == 2u, mode == 3u, 0};
    tls_stream_split_check_range(tst, &cfg);
}

static void t_recv_tls13_526_540(ctest_t *tst) { check_part(tst, 526, 540, 0u); }
static void t_recv_tls13_541_555(ctest_t *tst) { check_part(tst, 541, 555, 0u); }
static void t_recv_tls13_556_570(ctest_t *tst) { check_part(tst, 556, 570, 0u); }
static void t_recv_tls13_571_585(ctest_t *tst) { check_part(tst, 571, 585, 0u); }
static void t_recv_tls13_586_600(ctest_t *tst) { check_part(tst, 586, 600, 0u); }

CTEST_SUITE("tls_stream_split_recv_tls13_h",
    { "recv_tls13_526_540", t_recv_tls13_526_540 },
    { "recv_tls13_541_555", t_recv_tls13_541_555 },
    { "recv_tls13_556_570", t_recv_tls13_556_570 },
    { "recv_tls13_571_585", t_recv_tls13_571_585 },
    { "recv_tls13_586_600", t_recv_tls13_586_600 })
