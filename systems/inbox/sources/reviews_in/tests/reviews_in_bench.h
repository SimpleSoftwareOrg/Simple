#ifndef SYSTEMS_INBOX_SOURCES_REVIEWS_IN_TESTS_REVIEWS_IN_BENCH_H
#define SYSTEMS_INBOX_SOURCES_REVIEWS_IN_TESTS_REVIEWS_IN_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/cred/cred.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/inbox/sources/reviews_in/reviews_in.h"

enum {
    BENCH_BASE_TIME_S = 1769936400,
    BENCH_MAX_BLOBS = 4,
    BENCH_MAX_BLOB_BYTES = 65536
};

typedef struct bench_answer_spec {
    const unsigned char *body;
    uint32_t body_len;
    uint32_t captured;
    uint16_t status;
    uint8_t driver_outcome;
    uint8_t in_blob;
    uint32_t retry_after_s;
    uint64_t go_seq;
    uint8_t blob_hash[SOURCES_HASH_BYTES];
} bench_answer_spec;

typedef struct bench_req_parts {
    outcall_request fixed;
    core_str_t method;
    core_str_t host;
    core_str_t path;
    core_str_t content_type;
    core_str_t auth;
    core_str_t capture;
    core_str_t body;
} bench_req_parts;

__attribute__((warn_unused_result)) bool reviews_in_bench_open(void);
__attribute__((warn_unused_result)) bool reviews_in_bench_open_bare(void);
__attribute__((warn_unused_result)) evtest_kit *reviews_in_bench_kit(void);
__attribute__((warn_unused_result)) const reviews_in_poll *reviews_in_bench_poll(void);
__attribute__((warn_unused_result)) bool reviews_in_bench_refold(void);
__attribute__((warn_unused_result)) bool reviews_in_bench_set_settings(uint32_t period_s, uint16_t cold_start_days);
__attribute__((warn_unused_result)) bool reviews_in_bench_set_target(const char *account, const char *location);
__attribute__((warn_unused_result)) bool reviews_in_bench_enable(uint8_t enabled);
__attribute__((warn_unused_result)) bool reviews_in_bench_set_mark(int64_t mark_utc, uint32_t mark_nanos);
__attribute__((warn_unused_result)) bool reviews_in_bench_tick(uint32_t at_s);
__attribute__((warn_unused_result)) bool reviews_in_bench_go(const outcall_go *event);
__attribute__((warn_unused_result)) bool reviews_in_bench_go_from_want(uint32_t occur);
__attribute__((warn_unused_result)) bool reviews_in_bench_done(uint16_t operation, uint8_t outcome, uint32_t retry_after_s);
__attribute__((warn_unused_result)) bool reviews_in_bench_answer(const bench_answer_spec *spec);
__attribute__((warn_unused_result)) bool reviews_in_bench_answer_inline(uint16_t status, const char *json);
__attribute__((warn_unused_result)) bool reviews_in_bench_answer_blob(uint16_t status, const char *json, uint8_t out_hash[SOURCES_HASH_BYTES]);
__attribute__((warn_unused_result)) bool reviews_in_bench_answer_refresh(uint16_t status, uint32_t captured, uint32_t retry_after_s);
__attribute__((warn_unused_result)) uint32_t reviews_in_bench_outputs(void);
__attribute__((warn_unused_result)) bool reviews_in_bench_output(uint32_t index, ev_head *head, const unsigned char **payload);
__attribute__((warn_unused_result)) uint32_t reviews_in_bench_count_kind(uint16_t kind);
__attribute__((warn_unused_result)) bool reviews_in_bench_find_kind(uint16_t kind, uint32_t occur, ev_head *head, const unsigned char **payload);
__attribute__((warn_unused_result)) bool reviews_in_bench_unpack_request(const unsigned char *payload, uint32_t len, bench_req_parts *parts);
__attribute__((warn_unused_result)) bool reviews_in_bench_contains_bytes(const unsigned char *haystack, size_t hay_len, const char *needle);
__attribute__((warn_unused_result)) bool reviews_in_bench_all_outputs_lack(const char *needle);
__attribute__((warn_unused_result)) bool reviews_in_bench_put_blob(const unsigned char *bytes, uint32_t len, const uint8_t hash[SOURCES_HASH_BYTES]);
void reviews_in_bench_clear_blobs(void);
__attribute__((warn_unused_result)) bool reviews_in_bench_fold_all_except_kind(uint16_t skip_kind);

#endif
