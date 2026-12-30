#include "ctest/ctest.h"
#include "lib/io/tls_stream/tests/split_cut_kit.h"

static void check_part(ctest_t *tst, size_t low, size_t high, unsigned mode)
{
    tls_stream_split_cfg_t cfg = {false, true, low, high, mode == 1u, mode == 2u, mode == 3u, 0};
    tls_stream_split_check_range(tst, &cfg);
}

static void t_send_tls13_226_238(ctest_t *tst) { check_part(tst, 226, 238, 0u); }
static void t_send_tls13_239_251(ctest_t *tst) { check_part(tst, 239, 251, 0u); }
static void t_send_tls13_252_264(ctest_t *tst) { check_part(tst, 252, 264, 0u); }
static void t_send_tls13_265_277(ctest_t *tst) { check_part(tst, 265, 277, 0u); }
static void t_send_tls13_278_290(ctest_t *tst) { check_part(tst, 278, 290, 0u); }

CTEST_SUITE("tls_stream_split_send_tls13_d",
    { "send_tls13_226_238", t_send_tls13_226_238 },
    { "send_tls13_239_251", t_send_tls13_239_251 },
    { "send_tls13_252_264", t_send_tls13_252_264 },
    { "send_tls13_265_277", t_send_tls13_265_277 },
    { "send_tls13_278_290", t_send_tls13_278_290 })
