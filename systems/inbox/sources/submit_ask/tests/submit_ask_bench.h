#ifndef SYSTEMS_INBOX_SOURCES_SUBMIT_ASK_TESTS_SUBMIT_ASK_BENCH_H
#define SYSTEMS_INBOX_SOURCES_SUBMIT_ASK_TESTS_SUBMIT_ASK_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/inbox/sources/submit_ask/submit_ask.h"

enum {
    SUBMIT_ASK_BENCH_BASE_TIME_S = 1769940000,
    SUBMIT_ASK_BENCH_WORKER_ONE = 7,
    SUBMIT_ASK_BENCH_WORKER_TWO = 8,
    SUBMIT_ASK_BENCH_INTRUDER = 99
};

typedef struct submit_ask_bench_cfg {
    const uint32_t *workers;
    uint8_t worker_count;
    uint8_t site_count;
    uint16_t reserved;
    const char *const *sites;
    uint32_t rate_per_hour;
    uint32_t max_text_bytes;
} submit_ask_bench_cfg;

typedef struct submit_ask_bench_call {
    uint64_t conn;
    uint32_t person;
    uint16_t tool;
    uint8_t caller;
    uint8_t reserved;
    int64_t time_us;
    const char *args_json;
} submit_ask_bench_call;

__attribute__((warn_unused_result)) bool submit_ask_bench_open(void);
__attribute__((warn_unused_result)) const submit_ask_book *submit_ask_bench_book(void);
__attribute__((warn_unused_result)) bool submit_ask_bench_refold(void);
__attribute__((warn_unused_result)) bool submit_ask_bench_configure(const submit_ask_bench_cfg *cfg);
__attribute__((warn_unused_result)) bool submit_ask_bench_configure_default(void);
__attribute__((warn_unused_result)) bool submit_ask_bench_fold_raw(uint16_t kind, const void *payload, uint32_t length, int64_t time_us);
__attribute__((warn_unused_result)) bool submit_ask_bench_call_raw(const call_request *req, const char *tail, uint32_t tail_len, int64_t time_us);
__attribute__((warn_unused_result)) bool submit_ask_bench_send(const submit_ask_bench_call *spec);
__attribute__((warn_unused_result)) bool submit_ask_bench_submit_json(uint32_t person, int64_t now_s, const char *args_json);
__attribute__((warn_unused_result)) bool submit_ask_bench_known_json(uint32_t person, int64_t now_s, const char *args_json);
__attribute__((warn_unused_result)) uint32_t submit_ask_bench_outputs(void);
__attribute__((warn_unused_result)) bool submit_ask_bench_output(uint32_t index, ev_head *head, const unsigned char **payload);
__attribute__((warn_unused_result)) uint32_t submit_ask_bench_count_kind(uint16_t kind);
__attribute__((warn_unused_result)) bool submit_ask_bench_find_kind(uint16_t kind, uint32_t occur, ev_head *head, const unsigned char **payload);
__attribute__((warn_unused_result)) bool submit_ask_bench_read_ready(uint32_t occur, sources_message_ready *out_event);
__attribute__((warn_unused_result)) bool submit_ask_bench_read_seen(uint32_t occur, sources_submit_seen *out_event);
__attribute__((warn_unused_result)) bool submit_ask_bench_read_refused(uint32_t occur, sources_submit_refused *out_event);
__attribute__((warn_unused_result)) bool submit_ask_bench_read_answered(uint32_t occur, sources_submit_answered *out_event,
                                                                        char *out_text, size_t out_cap);
__attribute__((warn_unused_result)) bool submit_ask_bench_read_reply(uint32_t occur, call_reply *out_reply, char *out_text, size_t out_cap);
__attribute__((warn_unused_result)) bool submit_ask_bench_contains_bytes(const unsigned char *haystack, size_t hay_len, const char *needle);
__attribute__((warn_unused_result)) bool submit_ask_bench_all_outputs_lack(const char *needle);
void submit_ask_bench_hex_hash(uint8_t byte_val, char out_hex[65]);
void submit_ask_bench_hex_u32(uint32_t value, uint8_t tag, char out_hex[65]);

#endif
