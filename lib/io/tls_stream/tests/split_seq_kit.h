#ifndef TLS_STREAM_TESTS_SPLIT_SEQ_KIT_H
#define TLS_STREAM_TESTS_SPLIT_SEQ_KIT_H

#include <stdbool.h>
#include <stddef.h>

#include "ctest/ctest.h"

typedef struct tls_stream_seq_hs_cfg_t {
    bool tls12;
    bool cut_send;
    size_t low;
    size_t high;
    size_t min_keys;
    size_t min_pos;
    size_t min_late;
} tls_stream_seq_hs_cfg_t;

void tls_stream_seq_check_handshake_distinct(ctest_t *tst, const tls_stream_seq_hs_cfg_t *cfg);
void tls_stream_seq_check_app_distinct(ctest_t *tst, bool tls12);
void tls_stream_seq_check_bounds(ctest_t *tst);

#endif
