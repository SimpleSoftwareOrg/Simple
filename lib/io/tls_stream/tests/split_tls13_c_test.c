#include "ctest/ctest.h"
#include "lib/io/tls_stream/tests/split_early_kit.h"

static void t_handshake_split_at_every_early_byte_tls13_part5(ctest_t *tst) { tls_stream_split_early_handshake(tst, false, 5); }
static void t_handshake_split_at_every_early_byte_tls13_part6(ctest_t *tst) { tls_stream_split_early_handshake(tst, false, 6); }
static void t_handshake_split_later_points_tls13_b(ctest_t *tst) { tls_stream_split_early_later(tst, false, 1596, 3000); }

CTEST_SUITE("tls_stream_split_tls13_c",
    { "handshake_split_at_every_early_byte_tls13_part5", t_handshake_split_at_every_early_byte_tls13_part5 },
    { "handshake_split_at_every_early_byte_tls13_part6", t_handshake_split_at_every_early_byte_tls13_part6 },
    { "handshake_split_later_points_tls13_b", t_handshake_split_later_points_tls13_b })
