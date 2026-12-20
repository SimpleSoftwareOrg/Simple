#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/inbox/sources/submit_ask/tests/submit_ask_bench.h"

static void submit_ask_fuzz_seed_settings(const uint8_t *data, size_t size) {
    sources_submit_settings cfg;
    uint8_t buf[SOURCES_SUBMIT_SETTINGS_BYTES + SOURCES_SUBMIT_SITE_BYTES];
    size_t copy_len = size < sizeof cfg ? size : sizeof cfg;
    memset(&cfg, 0, sizeof cfg);
    if (copy_len > 0) memcpy(&cfg, data, copy_len);
    memset(buf, 0, sizeof buf);
    memcpy(buf, &cfg, sizeof cfg);
    (void)submit_ask_bench_fold_raw(SOURCES_SUBMIT_SETTINGS, buf, sizeof cfg, 1000000);
}

static void submit_ask_fuzz_seed_seen_and_refused(const uint8_t *data, size_t size) {
    sources_submit_seen seen;
    sources_submit_refused refused;
    memset(&seen, 0, sizeof seen);
    memset(&refused, 0, sizeof refused);
    if (size >= sizeof seen) memcpy(&seen, data, sizeof seen);
    if (size >= sizeof refused) memcpy(&refused, data, sizeof refused);
    (void)submit_ask_bench_fold_raw(SOURCES_SUBMIT_SEEN, &seen, sizeof seen, 1000000);
    (void)submit_ask_bench_fold_raw(SOURCES_SUBMIT_REFUSED, &refused, sizeof refused, 1000000);
}

static void submit_ask_fuzz_check_bounds(void) {
    const submit_ask_book *book = submit_ask_bench_book();
    if (submit_ask_site_count(book) > 16U) abort();
    if (submit_ask_worker_count(book) > 4U) abort();
    if (submit_ask_dedup_count(book) > 1024U) abort();
    if (submit_ask_rate_limit(book) > 256U) abort();
    if (submit_ask_max_text_bytes(book) > 1048576U) abort();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    call_request req;
    const uint8_t *tail;
    size_t tail_len;
    int64_t time_us;
    if (size < 4 || !submit_ask_bench_open()) return 0;
    if ((data[0] & 1U) != 0) submit_ask_fuzz_seed_settings(data + 1, size - 1);
    if ((data[0] & 2U) != 0) submit_ask_fuzz_seed_seen_and_refused(data + 1, size - 1);
    if ((data[0] & 4U) != 0) (void)submit_ask_bench_configure_default();
    memset(&req, 0, sizeof req);
    req.ticket.conn = 1;
    req.ticket.person = (data[1] & 1U) != 0 ? SUBMIT_ASK_BENCH_WORKER_ONE : data[1];
    req.ticket.tool = data[2] % 4U;
    req.ticket.caller = (uint8_t)((data[3] % 4U) + 1U);
    req.starts = 1;
    req.address.system = 8;
    req.address.slot = 2;
    tail = data + 4;
    tail_len = size - 4;
    if (tail_len > 2048U) tail_len = 2048U;
    req.args_bytes = (uint32_t)tail_len;
    time_us = (data[0] & 8U) != 0 ? -1 : (int64_t)SUBMIT_ASK_BENCH_BASE_TIME_S * 1000000;
    (void)submit_ask_bench_call_raw(&req, (const char *)tail, (uint32_t)tail_len, time_us);
    submit_ask_fuzz_check_bounds();
    return 0;
}
