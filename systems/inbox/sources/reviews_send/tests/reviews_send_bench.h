#ifndef SYSTEMS_INBOX_SOURCES_REVIEWS_SEND_TESTS_REVIEWS_SEND_BENCH_H
#define SYSTEMS_INBOX_SOURCES_REVIEWS_SEND_TESTS_REVIEWS_SEND_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/inbox/sources/reviews_send/reviews_send.h"

enum {
    REVIEWS_SEND_BENCH_BASE_S = 1700000000,
    REVIEWS_SEND_BENCH_BLOB_CAP = 32768,
    REVIEWS_SEND_BENCH_NAME_BYTES = 10
};

typedef struct reviews_send_answer_spec {
    const unsigned char *body;
    uint32_t body_len;
    uint16_t status;
    uint8_t driver_outcome;
    uint8_t in_blob;
    uint8_t exchanged;
    uint8_t reserved[3];
    uint32_t retry_after_s;
    uint8_t blob_hash[SOURCES_HASH_BYTES];
} reviews_send_answer_spec;

typedef struct reviews_send_req_parts {
    outcall_request_blobs fixed;
    core_str_t method;
    core_str_t host;
    core_str_t path;
    core_str_t content_type;
    core_str_t auth;
    core_str_t body;
} reviews_send_req_parts;

__attribute__((warn_unused_result)) bool reviews_send_bench_open(void);
__attribute__((warn_unused_result)) bool reviews_send_bench_open_bare(void);
__attribute__((warn_unused_result)) bool reviews_send_bench_set_target(const char *account, const char *location);
__attribute__((warn_unused_result)) evtest_kit *reviews_send_bench_kit(void);
__attribute__((warn_unused_result)) const reviews_send_book *reviews_send_bench_book(void);
__attribute__((warn_unused_result)) bool reviews_send_bench_refold(void);
void reviews_send_bench_make_wanted(uint8_t tag, uint64_t send_seq, uint32_t text_bytes,
                                    sources_send_wanted *out_event);
__attribute__((warn_unused_result)) bool reviews_send_bench_send_wanted(const sources_send_wanted *event);
__attribute__((warn_unused_result)) bool reviews_send_bench_send_cancel(const uint8_t reply_id[16], uint8_t reason);
__attribute__((warn_unused_result)) bool reviews_send_bench_tick(uint32_t at_s);
__attribute__((warn_unused_result)) bool reviews_send_bench_go_for(const reviews_send_item *item);
__attribute__((warn_unused_result)) bool reviews_send_bench_go_raw(const outcall_go *event);
__attribute__((warn_unused_result)) bool reviews_send_bench_answer(const reviews_send_answer_spec *spec, uint64_t go_seq);
__attribute__((warn_unused_result)) bool reviews_send_bench_answer_token(const outcall_answered *event);
__attribute__((warn_unused_result)) bool reviews_send_bench_answer_inline(uint16_t status, const char *json, uint32_t retry_s, uint64_t go_seq);
typedef struct reviews_send_done_spec {
    uint32_t call;
    uint32_t retry_s;
    uint16_t status;
    uint8_t outcome;
    uint8_t reserved;
    const reviews_send_done_arg *done_arg;
} reviews_send_done_spec;

__attribute__((warn_unused_result)) bool reviews_send_bench_done(const reviews_send_done_spec *spec);
__attribute__((warn_unused_result)) bool reviews_send_bench_started(void);
__attribute__((warn_unused_result)) uint32_t reviews_send_bench_count_kind(uint16_t kind);
__attribute__((warn_unused_result)) bool reviews_send_bench_find_kind(uint16_t kind, uint32_t occur, ev_head *head, const unsigned char **payload);
__attribute__((warn_unused_result)) bool reviews_send_bench_unpack_req(const unsigned char *payload, uint32_t len, reviews_send_req_parts *parts);
__attribute__((warn_unused_result)) bool reviews_send_bench_all_outputs_lack(const char *needle);
void reviews_send_bench_set_blob(const unsigned char *bytes, uint32_t len,
                                 const uint8_t hash[SOURCES_HASH_BYTES]);

#endif
