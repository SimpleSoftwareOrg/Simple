#include "ctest/ctest.h"
#include "lib/io/tls_stream/tests/split_early_kit.h"

static void t_handshake_split_at_every_early_byte_tls13_part3(ctest_t *tst) { tls_stream_split_early_handshake(tst, false, 3); }
static void t_handshake_split_at_every_early_byte_tls13_part4(ctest_t *tst) { tls_stream_split_early_handshake(tst, false, 4); }
static void t_handshake_split_later_points_tls13_a(ctest_t *tst) { tls_stream_split_early_later(tst, false, 141, 1596); }

CTEST_SUITE("tls_stream_split_tls13_b",
    { "handshake_split_at_every_early_byte_tls13_part3", t_handshake_split_at_every_early_byte_tls13_part3 },
    { "handshake_split_at_every_early_byte_tls13_part4", t_handshake_split_at_every_early_byte_tls13_part4 },
    { "handshake_split_later_points_tls13_a", t_handshake_split_later_points_tls13_a })
