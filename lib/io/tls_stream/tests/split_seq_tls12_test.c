#include "ctest/ctest.h"
#include "lib/io/tls_stream/tests/split_seq_kit.h"

static void check_hs(ctest_t *tst, bool tls12, bool cut_send, unsigned part)
{
    size_t low = part == 0u ? 1u : 21u;
    size_t high = part == 0u ? 20u : 40u;
    size_t min_late = part == 0u ? 14u : 18u;
    tls_stream_seq_hs_cfg_t cfg = {tls12, cut_send, low, high, 18u, 18u, min_late};
    tls_stream_seq_check_handshake_distinct(tst, &cfg);
}

static void t_recv_sequences_distinct_tls12_a(ctest_t *tst) { check_hs(tst, true, false, 0u); }
static void t_recv_sequences_distinct_tls12_b(ctest_t *tst) { check_hs(tst, true, false, 1u); }
static void t_app_record_sequences_distinct_tls12(ctest_t *tst) { tls_stream_seq_check_app_distinct(tst, true); }

CTEST_SUITE("tls_stream_split_seq_tls12",
    { "recv_sequences_distinct_tls12_a", t_recv_sequences_distinct_tls12_a },
    { "recv_sequences_distinct_tls12_b", t_recv_sequences_distinct_tls12_b },
    { "app_record_sequences_distinct_tls12", t_app_record_sequences_distinct_tls12 })
