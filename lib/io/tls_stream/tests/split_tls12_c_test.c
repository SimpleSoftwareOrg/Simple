#include "ctest/ctest.h"
#include "lib/io/tls_stream/tests/split_early_kit.h"

static void t_handshake_split_at_every_early_byte_tls12_part5(ctest_t *tst) { tls_stream_split_early_handshake(tst, true, 5); }
static void t_handshake_split_at_every_early_byte_tls12_part6(ctest_t *tst) { tls_stream_split_early_handshake(tst, true, 6); }
static void t_handshake_split_later_points_tls12_b(ctest_t *tst) { tls_stream_split_early_later(tst, true, 1596, 3000); }

CTEST_SUITE("tls_stream_split_tls12_c",
    { "handshake_split_at_every_early_byte_tls12_part5", t_handshake_split_at_every_early_byte_tls12_part5 },
    { "handshake_split_at_every_early_byte_tls12_part6", t_handshake_split_at_every_early_byte_tls12_part6 },
    { "handshake_split_later_points_tls12_b", t_handshake_split_later_points_tls12_b })
