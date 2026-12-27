#include "ctest/ctest.h"
#include "lib/io/tls_stream/tests/split_cut_kit.h"

static void check_part(ctest_t *tst, size_t low, size_t high, unsigned mode)
{
    tls_stream_split_cfg_t cfg = {false, false, low, high, mode == 1u, mode == 2u, mode == 3u, 0};
    tls_stream_split_check_range(tst, &cfg);
}

static void t_recv_tls13_451_465(ctest_t *tst) { check_part(tst, 451, 465, 0u); }
static void t_recv_tls13_466_480(ctest_t *tst) { check_part(tst, 466, 480, 0u); }
static void t_recv_tls13_481_495(ctest_t *tst) { check_part(tst, 481, 495, 0u); }
static void t_recv_tls13_496_510(ctest_t *tst) { check_part(tst, 496, 510, 0u); }
static void t_recv_tls13_511_525(ctest_t *tst) { check_part(tst, 511, 525, 0u); }

CTEST_SUITE("tls_stream_split_recv_tls13_g",
    { "recv_tls13_451_465", t_recv_tls13_451_465 },
    { "recv_tls13_466_480", t_recv_tls13_466_480 },
    { "recv_tls13_481_495", t_recv_tls13_481_495 },
    { "recv_tls13_496_510", t_recv_tls13_496_510 },
    { "recv_tls13_511_525", t_recv_tls13_511_525 })
