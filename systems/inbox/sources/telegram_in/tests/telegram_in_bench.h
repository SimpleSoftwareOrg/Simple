#ifndef SYSTEMS_INBOX_SOURCES_TELEGRAM_IN_TESTS_TELEGRAM_IN_BENCH_H
#define SYSTEMS_INBOX_SOURCES_TELEGRAM_IN_TESTS_TELEGRAM_IN_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/cred/cred.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/inbox/sources/telegram_in/telegram_in.h"

enum {
    BENCH_BASE_TIME_S = 1700000000,
    BENCH_MAX_BLOB_BYTES = 131072
};

typedef struct bench_answer_spec {
    const unsigned char *body;
    uint32_t body_len;
    uint16_t status;
    uint8_t driver_outcome;
    uint8_t in_blob;
    uint32_t retry_after_s;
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

bool telegram_in_bench_open(void);
evtest_kit *telegram_in_bench_kit(void);
const telegram_in_poll *telegram_in_bench_poll(void);
bool telegram_in_bench_refold(void);
bool telegram_in_bench_add_chat(int64_t chat_id);
bool telegram_in_bench_remove_chat(int64_t chat_id);
bool telegram_in_bench_set_settings(uint32_t period_s, uint16_t timeout_s, uint8_t limit);
bool telegram_in_bench_tick(uint32_t at_s);
bool telegram_in_bench_go(const outcall_go *event);
bool telegram_in_bench_done(uint8_t outcome, uint32_t retry_after_s);
bool telegram_in_bench_done_service(uint16_t service, uint8_t outcome, uint32_t retry_after_s);
bool telegram_in_bench_answer(const bench_answer_spec *spec);
bool telegram_in_bench_answer_inline(uint16_t status, const char *json);
bool telegram_in_bench_answer_blob(uint16_t status, const char *json, uint8_t out_hash[SOURCES_HASH_BYTES]);
bool telegram_in_bench_answer_without_go(uint16_t status, const char *json);
bool telegram_in_bench_answer_stale_go_seq(uint16_t status, const char *json);
bool telegram_in_bench_answer_claimed_bytes(uint16_t status, const char *json, uint32_t claimed_bytes);
bool telegram_in_bench_fold_raw(uint16_t kind, const void *payload, uint32_t length);
bool telegram_in_bench_fill_long_number(char *room, size_t capacity, const char *prefix, const char *suffix);
bool telegram_in_bench_fill_long_text(char *room, size_t capacity, const char *prefix, const char *suffix);
bool telegram_in_bench_fill_many_updates(char *room, size_t capacity, uint32_t count);
uint32_t telegram_in_bench_outputs(void);
bool telegram_in_bench_output(uint32_t index, ev_head *head, const unsigned char **payload);
uint32_t telegram_in_bench_count_kind(uint16_t kind);
bool telegram_in_bench_find_kind(uint16_t kind, uint32_t occur, ev_head *head, const unsigned char **payload);
bool telegram_in_bench_unpack_request(const unsigned char *payload, uint32_t len, bench_req_parts *parts);
bool telegram_in_bench_contains_bytes(const unsigned char *haystack, size_t hay_len, const char *needle);
bool telegram_in_bench_all_outputs_lack(const char *needle);
uint32_t telegram_in_bench_stored_bytes_of_outputs(void);
void telegram_in_bench_set_blob_fixture(const unsigned char *bytes, uint32_t len, const uint8_t hash[SOURCES_HASH_BYTES]);
void telegram_in_bench_clear_blob_fixture(void);

#endif
