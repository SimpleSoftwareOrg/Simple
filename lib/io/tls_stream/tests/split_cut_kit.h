#ifndef TLS_STREAM_TESTS_SPLIT_CUT_KIT_H
#define TLS_STREAM_TESTS_SPLIT_CUT_KIT_H

#include <stdbool.h>
#include <stddef.h>

#include "ctest/ctest.h"

typedef struct tls_stream_split_cfg_t {
    bool tls12;
    bool cut_send;
    size_t low;
    size_t high;
    bool is_final;
    bool is_past_end;
    bool is_open_tail;
    size_t min_expected_len;
} tls_stream_split_cfg_t;

void tls_stream_split_check_range(ctest_t *tst, const tls_stream_split_cfg_t *cfg);

#endif
