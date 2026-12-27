#include "ctest/ctest.h"
#include "lib/io/tls_stream/tests/split_cut_kit.h"

static void check_part(ctest_t *tst, size_t low, size_t high, unsigned mode)
{
    tls_stream_split_cfg_t cfg = {true, true, low, high, mode == 1u, mode == 2u, mode == 3u, 0};
    tls_stream_split_check_range(tst, &cfg);
}

static void t_send_tls12_076_090(ctest_t *tst) { check_part(tst, 76, 90, 0u); }
static void t_send_tls12_091_105(ctest_t *tst) { check_part(tst, 91, 105, 0u); }
static void t_send_tls12_106_120(ctest_t *tst) { check_part(tst, 106, 120, 0u); }
static void t_send_tls12_121_135(ctest_t *tst) { check_part(tst, 121, 135, 0u); }
static void t_send_tls12_136_150(ctest_t *tst) { check_part(tst, 136, 150, 0u); }

CTEST_SUITE("tls_stream_split_send_tls12_b",
    { "send_tls12_076_090", t_send_tls12_076_090 },
    { "send_tls12_091_105", t_send_tls12_091_105 },
    { "send_tls12_106_120", t_send_tls12_106_120 },
    { "send_tls12_121_135", t_send_tls12_121_135 },
    { "send_tls12_136_150", t_send_tls12_136_150 })
