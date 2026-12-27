#include "ctest/ctest.h"
#include "lib/io/tls_stream/tests/split_early_kit.h"

static void t_handshake_split_at_every_early_byte_tls12(ctest_t *tst) { tls_stream_split_early_handshake(tst, true, 0); }
static void t_handshake_split_at_every_early_byte_tls12_part1(ctest_t *tst) { tls_stream_split_early_handshake(tst, true, 1); }
static void t_handshake_split_at_every_early_byte_tls12_part2(ctest_t *tst) { tls_stream_split_early_handshake(tst, true, 2); }
static void t_whole_session_one_byte_at_a_time_tls12(ctest_t *tst) { tls_stream_split_early_one_byte(tst, true); }
static void t_application_record_split_everywhere_tls12(ctest_t *tst) { tls_stream_split_early_app_records(tst, true); }
static void t_transport_accepting_few_bytes_per_send_tls12(ctest_t *tst) { tls_stream_split_early_sends(tst, true); }

CTEST_SUITE("tls_stream_split_tls12_a",
    { "handshake_split_at_every_early_byte_tls12", t_handshake_split_at_every_early_byte_tls12 },
    { "handshake_split_at_every_early_byte_tls12_part1", t_handshake_split_at_every_early_byte_tls12_part1 },
    { "handshake_split_at_every_early_byte_tls12_part2", t_handshake_split_at_every_early_byte_tls12_part2 },
    { "whole_session_one_byte_at_a_time_tls12", t_whole_session_one_byte_at_a_time_tls12 },
    { "application_record_split_everywhere_tls12", t_application_record_split_everywhere_tls12 },
    { "transport_accepting_few_bytes_per_send_tls12", t_transport_accepting_few_bytes_per_send_tls12 })
