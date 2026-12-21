#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "systems/posting/assist/manual_ask/tests/manual_ask_bench.h"

static manual_ask_bench fuzz_bench;
static bool fuzz_opened;

static void manual_ask_fuzz_must(bool cond) {
    if (!cond) abort();
}

static uint32_t manual_ask_fuzz_tail_len(size_t size) {
    size_t raw = size > 6u ? size - 6u : 0u;
    return raw > 1024u ? 1024u : (uint32_t)raw;
}

static call_request manual_ask_fuzz_req(const uint8_t *data, size_t size, uint32_t tail_len) {
    uint16_t tool = size > 0u ? (uint16_t)(8u + (data[0] % 5u)) : 8u;
    uint8_t caller = size > 1u ? (uint8_t)(1u + (data[1] % 3u)) : 1u;
    uint32_t person = size > 2u && (data[2] & 1u) != 0u ? MANUAL_ASK_BENCH_EDITOR : MANUAL_ASK_BENCH_NOBODY;
    call_request req = {.ticket = {.conn = 1u, .person = person, .tool = tool, .caller = caller},
                        .starts = 10u, .address = {.system = 7u, .slot = ASSIST_SCOPE}, .args_bytes = tail_len};
    return req;
}

static void manual_ask_fuzz_seed_one(const uint8_t *data, size_t size) {
    uint8_t pub_id[ASSIST_ID_BYTES];
    uint8_t post_id[ASSIST_ID_BYTES];
    manual_ask_bench_pack_spec spec = {.num = 1u, .channel = 6u, .approved = 1u, .due_utc = 1800000050,
                                       .text = "Fuzz manual text", .site_name = "board"};
    if (size > 3u && (data[3] & 1u) != 0u) spec.approved = 0u;
    manual_ask_fuzz_must(manual_ask_bench_seed_pack(&spec, pub_id, post_id));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint32_t tail_len = manual_ask_fuzz_tail_len(size);
    call_request req = manual_ask_fuzz_req(data, size, tail_len);
    const unsigned char *tail = size > 6u ? data + 6u : (const unsigned char *)"";
    int64_t now_utc = size > 4u && data[4] == 0u ? 0 : MANUAL_ASK_BENCH_START_UTC;
    if (!fuzz_opened) {
        manual_ask_fuzz_must(manual_ask_bench_open(&fuzz_bench));
        fuzz_opened = true;
    }
    manual_ask_bench_reset_facts(&fuzz_bench);
    manual_ask_bench_seed_editor(MANUAL_ASK_BENCH_EDITOR, 2u);
    if (size > 5u && (data[5] & 1u) != 0u) manual_ask_fuzz_seed_one(data, size);
    (void)manual_ask_bench_ask_raw(&fuzz_bench, &req, (core_str_t){.ptr = (const char *)tail, .len = tail_len},
                                   now_utc);
    manual_ask_fuzz_must(manual_ask_bench_records_valid(&fuzz_bench));
    manual_ask_fuzz_must(manual_ask_audit_total(manual_ask_bench_state()) <= 64u);
    return 0;
}
