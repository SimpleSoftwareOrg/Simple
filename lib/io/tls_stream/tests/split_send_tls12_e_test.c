#include "ctest/ctest.h"
#include "lib/io/tls_stream/tests/split_cut_kit.h"

static void check_part(ctest_t *tst, size_t low, size_t high, unsigned mode)
{
    tls_stream_split_cfg_t cfg = {true, true, low, high, mode == 1u, mode == 2u, mode == 3u, 290};
    tls_stream_split_check_range(tst, &cfg);
}

static void t_send_tls12_291_315(ctest_t *tst) { check_part(tst, 291, 315, 1u); }
static void t_send_tls12_316_330(ctest_t *tst) { check_part(tst, 316, 330, 2u); }

CTEST_SUITE("tls_stream_split_send_tls12_e",
    { "send_tls12_291_315", t_send_tls12_291_315 },
    { "send_tls12_316_330", t_send_tls12_316_330 })
