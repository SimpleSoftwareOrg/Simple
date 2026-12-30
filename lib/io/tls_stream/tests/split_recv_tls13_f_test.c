#include "ctest/ctest.h"
#include "lib/io/tls_stream/tests/split_cut_kit.h"

static void check_part(ctest_t *tst, size_t low, size_t high, unsigned mode)
{
    tls_stream_split_cfg_t cfg = {false, false, low, high, mode == 1u, mode == 2u, mode == 3u, 0};
    tls_stream_split_check_range(tst, &cfg);
}

static void t_recv_tls13_376_390(ctest_t *tst) { check_part(tst, 376, 390, 0u); }
static void t_recv_tls13_391_405(ctest_t *tst) { check_part(tst, 391, 405, 0u); }
static void t_recv_tls13_406_420(ctest_t *tst) { check_part(tst, 406, 420, 0u); }
static void t_recv_tls13_421_435(ctest_t *tst) { check_part(tst, 421, 435, 0u); }
static void t_recv_tls13_436_450(ctest_t *tst) { check_part(tst, 436, 450, 0u); }

CTEST_SUITE("tls_stream_split_recv_tls13_f",
    { "recv_tls13_376_390", t_recv_tls13_376_390 },
    { "recv_tls13_391_405", t_recv_tls13_391_405 },
    { "recv_tls13_406_420", t_recv_tls13_406_420 },
    { "recv_tls13_421_435", t_recv_tls13_421_435 },
    { "recv_tls13_436_450", t_recv_tls13_436_450 })
