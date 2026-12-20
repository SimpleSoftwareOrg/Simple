#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/inbox/sources/hooks_in/tests/hooks_in_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static hooks_in_book hooks_in_fuzz_snapshot;

static void hooks_in_require(bool holds) {
    if (!holds) abort();
}

static void hooks_in_fold_extreme_settings(void) {
    sources_hook_settings cfg = {.dm_window_s = SOURCES_HOOK_WINDOW_MAX_S,
                                 .comment_window_s = SOURCES_HOOK_WINDOW_MAX_S,
                                 .account_count = 1};
    sources_hook_account account;
    unsigned char room[sizeof cfg + SOURCES_HOOK_ACCOUNT_BYTES];
    memset(&account, 0, sizeof account);
    memset(account.account_hash, 0xAA, SOURCES_HASH_BYTES);
    account.product = 1;
    memcpy(room, &cfg, sizeof cfg);
    memcpy(room + sizeof cfg, &account, sizeof account);
    hooks_in_require(hooks_in_bench_fold_raw(SOURCES_HOOK_SETTINGS, room, sizeof room, INT64_MAX));
}

static void hooks_in_fold_extreme_records(void) {
    sources_hook_seen seen;
    sources_hook_ended ended;
    hooks_in_fold_extreme_settings();
    memset(&seen, 0, sizeof seen);
    memset(seen.ext_id_hash, 0xBB, SOURCES_HASH_BYTES);
    seen.item_utc = INT64_MAX;
    seen.window_closes_utc = INT64_MAX;
    seen.channel = 3;
    seen.no_text = 1;
    seen.edited = 1;
    hooks_in_require(hooks_in_bench_fold_raw(SOURCES_HOOK_SEEN, &seen, sizeof seen, INT64_MAX));
    memset(&ended, 0, sizeof ended);
    ended.product = 2;
    ended.accepted = UINT16_MAX;
    ended.malformed = UINT16_MAX;
    ended.cut = UINT16_MAX;
    hooks_in_require(hooks_in_bench_fold_raw(SOURCES_HOOK_ENDED, &ended, sizeof ended, 0));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint8_t product = size == 0 || (data[0] & 1U) == 0 ? 1 : 2;
    const unsigned char *body = size <= 1 ? (const unsigned char *)"" : data + 1;
    size_t body_len = size <= 1 ? 0 : size - 1;
    uint32_t body_u32 = 0;
    if (body_len > HOOKS_IN_BENCH_MAX_BLOB_BYTES) body_len = HOOKS_IN_BENCH_MAX_BLOB_BYTES;
    memcpy(&body_u32, &body_len, sizeof body_u32);
    hooks_in_require(hooks_in_bench_open());
    if (size > 0 && (data[0] & 2U) != 0) hooks_in_fold_extreme_records();
    hooks_in_require(hooks_in_bench_set_one_account(product, "p1"));
    hooks_in_bench_delivery spec = {.bytes = body, .arrived_utc = HOOKS_IN_BENCH_BASE_TIME_S,
                                    .length = body_u32, .claimed_bytes = body_u32,
                                    .product = product, .store_blob = 1};
    hooks_in_require(hooks_in_bench_deliver(&spec, NULL));
    (void)hooks_in_dm_window_s(hooks_in_bench_book());
    (void)hooks_in_comment_window_s(hooks_in_bench_book());
    (void)hooks_in_account_count(hooks_in_bench_book());
    (void)hooks_in_dedup_count(hooks_in_bench_book());
    (void)hooks_in_counters_of(hooks_in_bench_book());
    memcpy(&hooks_in_fuzz_snapshot, hooks_in_bench_book(), sizeof hooks_in_fuzz_snapshot);
    hooks_in_require(hooks_in_bench_refold());
    hooks_in_require(memcmp(&hooks_in_fuzz_snapshot, hooks_in_bench_book(), sizeof hooks_in_fuzz_snapshot) == 0);
    return 0;
}
