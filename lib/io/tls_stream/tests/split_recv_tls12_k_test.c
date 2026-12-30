#include "ctest/ctest.h"
#include "lib/io/tls_stream/tests/split_cut_kit.h"

static void check_part(ctest_t *tst, size_t low, size_t high, unsigned mode)
{
    tls_stream_split_cfg_t cfg = {true, false, low, high, mode == 1u, mode == 2u, mode == 3u, 740};
    tls_stream_split_check_range(tst, &cfg);
}

static void t_recv_tls12_741_765(ctest_t *tst) { check_part(tst, 741, 765, 1u); }
static void t_recv_tls12_766_780(ctest_t *tst) { check_part(tst, 766, 780, 2u); }

CTEST_SUITE("tls_stream_split_recv_tls12_k",
    { "recv_tls12_741_765", t_recv_tls12_741_765 },
    { "recv_tls12_766_780", t_recv_tls12_766_780 })
