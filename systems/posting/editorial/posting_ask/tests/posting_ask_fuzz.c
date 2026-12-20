#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/posting/editorial/posting_ask/tests/posting_ask_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static posting_ask_bench ask_fuzz_bench;
static bool ask_fuzz_ready;

static void ask_fuzz_require(bool holds) {
    if (!holds) abort();
}

static void ask_fuzz_seed_access(const uint8_t *data, size_t size) {
    size_t count = size > 0 ? (data[0] % 5u) : 0;
    for (size_t idx = 0; idx < count && 1u + idx * 3u < size; idx++) {
        uint32_t person = data[1u + idx * 3u];
        uint8_t role = data[2u + idx * 3u] % 4u;
        uint8_t appr = data[3u + idx * 3u] % 3u;
        editorial_posting_editor_set ed_ev = {.person = person, .role = role};
        editorial_posting_approver_set ap_ev = {.person = person, .enabled = appr};
        ev_head head = {.kind = EDITORIAL_POSTING_EDITOR_SET, .len = sizeof ed_ev, .seq = idx + 1u};
        (void)posting_ask_fold(posting_ask_bench_access(), &head, &ed_ev);
        head.kind = EDITORIAL_POSTING_APPROVER_SET;
        (void)posting_ask_fold(posting_ask_bench_access(), &head, &ap_ev);
    }
}

static void ask_fuzz_seed_post(const uint8_t *data, size_t size) {
    posts_state *posts = posting_ask_bench_posts();
    uint8_t hash[32];
    if (size < 8) return;
    if ((data[1] & 1u) != 0) {
        posting_ask_bench_post_spec spec = {.num = 1u, .channel = (uint8_t)(data[2] % 20u),
                                            .start_utc = (int64_t)(int8_t)data[3] * 1000, .text = "fuzz text"};
        (void)posting_ask_bench_seed_post(&spec, hash);
    }
    if ((data[1] & 2u) != 0) {
        posts->entries[0].state = data[4];
        posts->entries[0].revision = data[5] == 255u ? UINT32_MAX : data[5];
        posts->entries[0].image_count = data[6];
        posts->entries[0].text_bytes = (uint16_t)data[7] * 64u;
        posts->entries[0].channel = data[2];
    }
}

static void ask_fuzz_check_emits(void) {
    uint32_t answers = posting_ask_bench_count(&ask_fuzz_bench, EDITORIAL_POSTING_ANSWERED);
    uint32_t audits = posting_ask_bench_count(&ask_fuzz_bench, EDITORIAL_POSTING_AUDITED);
    uint32_t handoffs = posting_ask_bench_count(&ask_fuzz_bench, EDITORIAL_POSTING_EDIT_BLOB);
    ask_fuzz_require(posting_ask_bench_records_valid(&ask_fuzz_bench));
    ask_fuzz_require(answers <= 1u);
    ask_fuzz_require(audits <= 1u);
    ask_fuzz_require(handoffs <= 1u);
    ask_fuzz_require(posting_ask_approver_count(posting_ask_bench_access()) <= POSTING_ASK_APPROVERS_CAP);
    ask_fuzz_require(posting_ask_editor_count(posting_ask_bench_access()) <= POSTING_ASK_EDITORS_CAP);
}

static void ask_fuzz_build_req(const uint8_t *data, uint32_t tail_len, call_request *req) {
    memset(req, 0, sizeof *req);
    req->ticket.conn = 1u + data[8];
    req->ticket.person = data[9];
    req->ticket.tool = (uint16_t)(data[10] % 16u);
    req->ticket.caller = (uint8_t)(data[11] % 5u);
    req->ticket.reserved = data[12] & 1u;
    req->starts = 100u;
    req->address.system = (data[13] & 1u) != 0 ? 1u : 0u;
    req->address.slot = (uint16_t)((data[14] & 1u) != 0 ? EDITORIAL_SCOPE : 0u);
    req->args_bytes = tail_len;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    call_request req;
    const unsigned char *tail = NULL;
    uint32_t tail_len = 0;
    uint8_t blob_hash[32];
    if (!ask_fuzz_ready) {
        ask_fuzz_require(posting_ask_bench_open(&ask_fuzz_bench));
        ask_fuzz_ready = true;
    }
    if (size < 16) return 0;
    posting_ask_bench_reset_facts(&ask_fuzz_bench);
    ask_fuzz_seed_access(data, size);
    ask_fuzz_seed_post(data, size);
    tail = data + 16;
    tail_len = (uint32_t)(size - 16 <= CALL_ARGS_MAX ? size - 16 : CALL_ARGS_MAX);
    posting_ask_bench_put_blob(&ask_fuzz_bench, tail, tail_len <= EDITORIAL_TEXT_MAX ? tail_len : 0u, blob_hash);
    ask_fuzz_build_req(data, tail_len, &req);
    (void)posting_ask_bench_ask_raw(&ask_fuzz_bench, &req, tail, tail_len);
    ask_fuzz_check_emits();
    return 0;
}
