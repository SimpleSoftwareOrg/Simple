#ifndef TLS_STREAM_TESTS_SPLIT_EARLY_KIT_H
#define TLS_STREAM_TESTS_SPLIT_EARLY_KIT_H

#include <stdbool.h>
#include <stddef.h>

#include "ctest/ctest.h"

void tls_stream_split_early_handshake(ctest_t *tst, bool tls12, size_t part);
void tls_stream_split_early_later(ctest_t *tst, bool tls12, size_t low, size_t high);
void tls_stream_split_early_one_byte(ctest_t *tst, bool tls12);
void tls_stream_split_early_app_records(ctest_t *tst, bool tls12);
void tls_stream_split_early_sends(ctest_t *tst, bool tls12);

#endif
