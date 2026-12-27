#include "ctest/ctest.h"
#include "lib/io/tls_stream/tests/split_cut_kit.h"

static void check_part(ctest_t *tst, size_t low, size_t high, unsigned mode)
{
    tls_stream_split_cfg_t cfg = {false, true, low, high, mode == 1u, mode == 2u, mode == 3u, 0};
    tls_stream_split_check_range(tst, &cfg);
}

static void t_send_tls13_151_165(ctest_t *tst) { check_part(tst, 151, 165, 0u); }
static void t_send_tls13_166_180(ctest_t *tst) { check_part(tst, 166, 180, 0u); }
static void t_send_tls13_181_195(ctest_t *tst) { check_part(tst, 181, 195, 0u); }
static void t_send_tls13_196_210(ctest_t *tst) { check_part(tst, 196, 210, 0u); }
static void t_send_tls13_211_225(ctest_t *tst) { check_part(tst, 211, 225, 0u); }

CTEST_SUITE("tls_stream_split_send_tls13_c",
    { "send_tls13_151_165", t_send_tls13_151_165 },
    { "send_tls13_166_180", t_send_tls13_166_180 },
    { "send_tls13_181_195", t_send_tls13_181_195 },
    { "send_tls13_196_210", t_send_tls13_196_210 },
    { "send_tls13_211_225", t_send_tls13_211_225 })
