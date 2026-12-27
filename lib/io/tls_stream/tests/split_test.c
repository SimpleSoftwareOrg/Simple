#include "ctest/ctest.h"
#include "lib/io/tls_stream/tests/split_early_kit.h"

static void t_handshake_split_at_every_early_byte_tls13(ctest_t *tst) { tls_stream_split_early_handshake(tst, false, 0); }
static void t_handshake_split_at_every_early_byte_tls13_part1(ctest_t *tst) { tls_stream_split_early_handshake(tst, false, 1); }
static void t_handshake_split_at_every_early_byte_tls13_part2(ctest_t *tst) { tls_stream_split_early_handshake(tst, false, 2); }
static void t_whole_session_one_byte_at_a_time_tls13(ctest_t *tst) { tls_stream_split_early_one_byte(tst, false); }
static void t_application_record_split_everywhere_tls13(ctest_t *tst) { tls_stream_split_early_app_records(tst, false); }
static void t_transport_accepting_few_bytes_per_send_tls13(ctest_t *tst) { tls_stream_split_early_sends(tst, false); }

CTEST_SUITE("tls_stream_split",
    { "handshake_split_at_every_early_byte_tls13", t_handshake_split_at_every_early_byte_tls13 },
    { "handshake_split_at_every_early_byte_tls13_part1", t_handshake_split_at_every_early_byte_tls13_part1 },
    { "handshake_split_at_every_early_byte_tls13_part2", t_handshake_split_at_every_early_byte_tls13_part2 },
    { "whole_session_one_byte_at_a_time_tls13", t_whole_session_one_byte_at_a_time_tls13 },
    { "application_record_split_everywhere_tls13", t_application_record_split_everywhere_tls13 },
    { "transport_accepting_few_bytes_per_send_tls13", t_transport_accepting_few_bytes_per_send_tls13 })
