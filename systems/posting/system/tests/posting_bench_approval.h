#ifndef SYSTEMS_POSTING_SYSTEM_TESTS_POSTING_BENCH_APPROVAL_H
#define SYSTEMS_POSTING_SYSTEM_TESTS_POSTING_BENCH_APPROVAL_H

#include "systems/posting/system/tests/posting_bench.h"

__attribute__((warn_unused_result)) bool posting_bench_hold_event(posting_bench *bench, const uint8_t event_id[EDITORIAL_ID_BYTES], int64_t start_utc);
__attribute__((warn_unused_result)) bool posting_bench_hold_rule(posting_bench *bench, uint8_t channel);
__attribute__((warn_unused_result)) bool posting_bench_approval_hash(posting_bench *bench, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                                                     uint8_t out_hash[EDITORIAL_HASH_BYTES]);

#endif
