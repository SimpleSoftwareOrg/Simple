#include "ctest/ctest.h"
#include "lib/io/tls_stream/tests/split_cut_kit.h"

static void check_part(ctest_t *tst, size_t low, size_t high, unsigned mode)
{
    tls_stream_split_cfg_t cfg = {false, false, low, high, mode == 1u, mode == 2u, mode == 3u, 0};
    tls_stream_split_check_range(tst, &cfg);
}

static void t_recv_tls13_751_765(ctest_t *tst) { check_part(tst, 751, 765, 0u); }
static void t_recv_tls13_766_780(ctest_t *tst) { check_part(tst, 766, 780, 0u); }
static void t_recv_tls13_781_795(ctest_t *tst) { check_part(tst, 781, 795, 0u); }
static void t_recv_tls13_796_810(ctest_t *tst) { check_part(tst, 796, 810, 0u); }
static void t_recv_tls13_811_825(ctest_t *tst) { check_part(tst, 811, 825, 0u); }

CTEST_SUITE("tls_stream_split_recv_tls13_k",
    { "recv_tls13_751_765", t_recv_tls13_751_765 },
    { "recv_tls13_766_780", t_recv_tls13_766_780 },
    { "recv_tls13_781_795", t_recv_tls13_781_795 },
    { "recv_tls13_796_810", t_recv_tls13_796_810 },
    { "recv_tls13_811_825", t_recv_tls13_811_825 })
