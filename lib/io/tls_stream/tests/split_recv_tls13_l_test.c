#include "ctest/ctest.h"
#include "lib/io/tls_stream/tests/split_cut_kit.h"

static void check_part(ctest_t *tst, size_t low, size_t high, unsigned mode)
{
    tls_stream_split_cfg_t cfg = {false, false, low, high, mode == 1u, mode == 2u, mode == 3u, 840};
    tls_stream_split_check_range(tst, &cfg);
}

static void t_recv_tls13_826_840(ctest_t *tst) { check_part(tst, 826, 840, 0u); }
static void t_recv_tls13_841_860(ctest_t *tst) { check_part(tst, 841, 860, 3u); }
static void t_recv_tls13_861_880(ctest_t *tst) { check_part(tst, 861, 880, 1u); }

CTEST_SUITE("tls_stream_split_recv_tls13_l",
    { "recv_tls13_826_840", t_recv_tls13_826_840 },
    { "recv_tls13_841_860", t_recv_tls13_841_860 },
    { "recv_tls13_861_880", t_recv_tls13_861_880 })
