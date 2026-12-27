#include "ctest/ctest.h"
#include "lib/io/tls_stream/tests/split_cut_kit.h"

static void check_part(ctest_t *tst, size_t low, size_t high, unsigned mode)
{
    tls_stream_split_cfg_t cfg = {false, false, low, high, mode == 1u, mode == 2u, mode == 3u, 0};
    tls_stream_split_check_range(tst, &cfg);
}

static void t_recv_tls13_676_690(ctest_t *tst) { check_part(tst, 676, 690, 0u); }
static void t_recv_tls13_691_705(ctest_t *tst) { check_part(tst, 691, 705, 0u); }
static void t_recv_tls13_706_720(ctest_t *tst) { check_part(tst, 706, 720, 0u); }
static void t_recv_tls13_721_735(ctest_t *tst) { check_part(tst, 721, 735, 0u); }
static void t_recv_tls13_736_750(ctest_t *tst) { check_part(tst, 736, 750, 0u); }

CTEST_SUITE("tls_stream_split_recv_tls13_j",
    { "recv_tls13_676_690", t_recv_tls13_676_690 },
    { "recv_tls13_691_705", t_recv_tls13_691_705 },
    { "recv_tls13_706_720", t_recv_tls13_706_720 },
    { "recv_tls13_721_735", t_recv_tls13_721_735 },
    { "recv_tls13_736_750", t_recv_tls13_736_750 })
