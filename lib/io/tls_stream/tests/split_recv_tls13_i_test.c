#include "ctest/ctest.h"
#include "lib/io/tls_stream/tests/split_cut_kit.h"

static void check_part(ctest_t *tst, size_t low, size_t high, unsigned mode)
{
    tls_stream_split_cfg_t cfg = {false, false, low, high, mode == 1u, mode == 2u, mode == 3u, 0};
    tls_stream_split_check_range(tst, &cfg);
}

static void t_recv_tls13_601_615(ctest_t *tst) { check_part(tst, 601, 615, 0u); }
static void t_recv_tls13_616_630(ctest_t *tst) { check_part(tst, 616, 630, 0u); }
static void t_recv_tls13_631_645(ctest_t *tst) { check_part(tst, 631, 645, 0u); }
static void t_recv_tls13_646_660(ctest_t *tst) { check_part(tst, 646, 660, 0u); }
static void t_recv_tls13_661_675(ctest_t *tst) { check_part(tst, 661, 675, 0u); }

CTEST_SUITE("tls_stream_split_recv_tls13_i",
    { "recv_tls13_601_615", t_recv_tls13_601_615 },
    { "recv_tls13_616_630", t_recv_tls13_616_630 },
    { "recv_tls13_631_645", t_recv_tls13_631_645 },
    { "recv_tls13_646_660", t_recv_tls13_646_660 },
    { "recv_tls13_661_675", t_recv_tls13_661_675 })
