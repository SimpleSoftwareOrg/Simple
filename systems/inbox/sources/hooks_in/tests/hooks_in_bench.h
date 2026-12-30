#ifndef SYSTEMS_INBOX_SOURCES_HOOKS_IN_TESTS_HOOKS_IN_BENCH_H
#define SYSTEMS_INBOX_SOURCES_HOOKS_IN_TESTS_HOOKS_IN_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/inbox/sources/hooks_in/hooks_in.h"

enum {
    HOOKS_IN_BENCH_BASE_TIME_S = 1700000000,
    HOOKS_IN_BENCH_MAX_BLOB_BYTES = 131072
};

typedef struct hooks_in_bench_account {
    uint8_t product;
    const char *account_id;
} hooks_in_bench_account;

__attribute__((warn_unused_result)) bool hooks_in_bench_open(void);
__attribute__((warn_unused_result)) const hooks_in_book *hooks_in_bench_book(void);
__attribute__((warn_unused_result)) bool hooks_in_bench_refold(void);
__attribute__((warn_unused_result)) bool hooks_in_bench_set_settings(uint32_t dm_window_s, uint32_t comment_window_s,
                                                                     const hooks_in_bench_account *accounts, uint8_t count);
__attribute__((warn_unused_result)) bool hooks_in_bench_set_one_account(uint8_t product, const char *account_id);
void hooks_in_bench_put_blob(const unsigned char *bytes, uint32_t length,
                             const uint8_t hash[SOURCES_HASH_BYTES]);
void hooks_in_bench_clear_blob(void);
typedef struct hooks_in_bench_delivery {
    const unsigned char *bytes;
    int64_t arrived_utc;
    uint32_t length;
    uint32_t claimed_bytes;
    uint8_t product;
    uint8_t store_blob;
    uint8_t reserved[6];
} hooks_in_bench_delivery;

__attribute__((warn_unused_result)) bool hooks_in_bench_deliver(const hooks_in_bench_delivery *spec, uint8_t out_hash[SOURCES_HASH_BYTES]);
__attribute__((warn_unused_result)) bool hooks_in_bench_deliver_json(uint8_t product, int64_t arrived_utc, const char *json,
                                                                     uint8_t out_hash[SOURCES_HASH_BYTES]);
__attribute__((warn_unused_result)) bool hooks_in_bench_fold_raw(uint16_t kind, const void *payload, uint32_t length, int64_t time_us);
__attribute__((warn_unused_result)) uint32_t hooks_in_bench_outputs(void);
__attribute__((warn_unused_result)) bool hooks_in_bench_output(uint32_t index, ev_head *head, const unsigned char **payload);
__attribute__((warn_unused_result)) uint32_t hooks_in_bench_count_kind(uint16_t kind);
__attribute__((warn_unused_result)) bool hooks_in_bench_find_kind(uint16_t kind, uint32_t occur, ev_head *head, const unsigned char **payload);
__attribute__((warn_unused_result)) bool hooks_in_bench_read_ready(uint32_t occur, sources_message_ready *out_event);
__attribute__((warn_unused_result)) bool hooks_in_bench_read_window(uint32_t occur, sources_message_window *out_event);
__attribute__((warn_unused_result)) bool hooks_in_bench_read_span(uint32_t occur, sources_text_span *out_event);
__attribute__((warn_unused_result)) bool hooks_in_bench_read_seen(uint32_t occur, sources_hook_seen *out_event);
__attribute__((warn_unused_result)) bool hooks_in_bench_read_recipient(uint32_t occur, sources_recipient_blob *out_event);
__attribute__((warn_unused_result)) bool hooks_in_bench_read_ended(uint32_t occur, sources_hook_ended *out_event);
__attribute__((warn_unused_result)) bool hooks_in_bench_contains_bytes(const unsigned char *haystack, size_t hay_len, const char *needle);
__attribute__((warn_unused_result)) bool hooks_in_bench_all_outputs_lack(const char *needle);

#endif
