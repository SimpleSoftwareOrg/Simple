#ifndef SYSTEMS_INBOX_SOURCES_TELEGRAM_SEND_TESTS_TELEGRAM_SEND_BENCH_H
#define SYSTEMS_INBOX_SOURCES_TELEGRAM_SEND_TESTS_TELEGRAM_SEND_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/inbox/sources/telegram_send/telegram_send.h"

enum {
    TELEGRAM_SEND_BENCH_BASE_S = 1700000000,
    TELEGRAM_SEND_BENCH_BLOB_CAP = 32768
};

typedef struct telegram_send_answer_spec {
    const unsigned char *body;
    uint32_t body_len;
    uint16_t status;
    uint8_t driver_outcome;
    uint8_t in_blob;
    uint8_t exchanged;
    uint8_t reserved[3];
    uint32_t retry_after_s;
    uint8_t blob_hash[SOURCES_HASH_BYTES];
} telegram_send_answer_spec;

typedef struct telegram_send_req_parts {
    outcall_request_blobs fixed;
    core_str_t method;
    core_str_t host;
    core_str_t path;
    core_str_t content_type;
    core_str_t body;
} telegram_send_req_parts;

bool telegram_send_bench_open(void);
const telegram_send_book *telegram_send_bench_book(void);
bool telegram_send_bench_refold(void);
void telegram_send_bench_make_wanted(uint8_t tag, uint64_t send_seq, uint32_t text_bytes,
                                     sources_send_wanted *out_event);
bool telegram_send_bench_send_wanted(const sources_send_wanted *event);
bool telegram_send_bench_send_cancel(const uint8_t reply_id[16], uint8_t reason);
bool telegram_send_bench_tick(uint32_t at_s);
bool telegram_send_bench_go_for(const telegram_send_item *item);
bool telegram_send_bench_go_raw(const outcall_go *event);
bool telegram_send_bench_answer(const telegram_send_answer_spec *spec, uint64_t go_seq);
bool telegram_send_bench_answer_inline(uint16_t status, const char *json, uint32_t retry_s, uint64_t go_seq);
typedef struct telegram_send_done_spec {
    uint32_t call;
    uint32_t retry_s;
    uint16_t status;
    uint8_t outcome;
    uint8_t reserved;
    const telegram_send_done_arg *done_arg;
} telegram_send_done_spec;

bool telegram_send_bench_done(const telegram_send_done_spec *spec);
bool telegram_send_bench_started(void);
uint32_t telegram_send_bench_count_kind(uint16_t kind);
bool telegram_send_bench_find_kind(uint16_t kind, uint32_t occur, ev_head *head, const unsigned char **payload);
bool telegram_send_bench_unpack_req(const unsigned char *payload, uint32_t len, telegram_send_req_parts *parts);
bool telegram_send_bench_all_outputs_lack(const char *needle);
void telegram_send_bench_set_blob(const unsigned char *bytes, uint32_t len,
                                  const uint8_t hash[SOURCES_HASH_BYTES]);

evtest_kit *telegram_send_audit_kit(void);

#endif
