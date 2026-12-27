#include "ctest/ctest.h"
#include "lib/io/tls_stream/tests/split_cut_kit.h"

static void check_part(ctest_t *tst, size_t low, size_t high, unsigned mode)
{
    tls_stream_split_cfg_t cfg = {false, false, low, high, mode == 1u, mode == 2u, mode == 3u, 0};
    tls_stream_split_check_range(tst, &cfg);
}

static void t_recv_tls13_226_240(ctest_t *tst) { check_part(tst, 226, 240, 0u); }
static void t_recv_tls13_241_255(ctest_t *tst) { check_part(tst, 241, 255, 0u); }
static void t_recv_tls13_256_270(ctest_t *tst) { check_part(tst, 256, 270, 0u); }
static void t_recv_tls13_271_285(ctest_t *tst) { check_part(tst, 271, 285, 0u); }
static void t_recv_tls13_286_300(ctest_t *tst) { check_part(tst, 286, 300, 0u); }

CTEST_SUITE("tls_stream_split_recv_tls13_d",
    { "recv_tls13_226_240", t_recv_tls13_226_240 },
    { "recv_tls13_241_255", t_recv_tls13_241_255 },
    { "recv_tls13_256_270", t_recv_tls13_256_270 },
    { "recv_tls13_271_285", t_recv_tls13_271_285 },
    { "recv_tls13_286_300", t_recv_tls13_286_300 })
