#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/posting/editorial/posting_ask/tests/posting_ask_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

void posting_ask_audit_fuzz_run(posting_ask_bench *bench, const uint8_t *data, size_t size);

static posting_ask_bench ask_fuzz_bench;
static bool ask_fuzz_ready;

static void ask_fuzz_require(bool holds) {
    if (!holds) abort();
}

static const char *ask_fuzz_text(const uint8_t *data) {
    uint8_t flags = data[15] & 0x7Fu;
    if ((flags & 0x20u) != 0u) return "desk \xE2\x80\xAE body";
    if ((flags & 0x40u) != 0u) return "bad \xFF byte";
    if ((flags & 0x02u) != 0u) return "price 25 EUR";
    return "fuzz text";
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
    uint8_t flags = data[15] & 0x7Fu;
    uint8_t hash[32];
    if (size < 8) return;
    if ((data[1] & 1u) != 0) {
        uint8_t channel = (flags & 0x04u) != 0u ? 7u : (uint8_t)(data[2] % 20u);
        posting_ask_bench_post_spec spec = {.num = 1u, .channel = channel,
                                            .start_utc = (int64_t)(int8_t)data[3] * 1000, .text = ask_fuzz_text(data)};
        (void)posting_ask_bench_seed_post(&spec, hash);
    }
    if ((data[1] & 2u) != 0) {
        posts->entries[0].state = data[4];
        posts->entries[0].revision = data[5] == 255u ? UINT32_MAX : data[5];
        posts->entries[0].image_count = data[6];
        posts->entries[0].text_bytes = (uint16_t)data[7] * 64u;
        posts->entries[0].channel = (flags & 0x04u) != 0u ? 7u : data[2];
    }
}

static void ask_fuzz_seed_state(const uint8_t *data) {
    static const uint8_t term[] = {'f', 'u', 'z', 'z'};
    uint8_t flags = data[15] & 0x7Fu;
    uint8_t event_id[EDITORIAL_ID_BYTES];
    rules_cadence_set cadence = {.channel = 1u, .forbid_prices = 1u};
    if ((flags & 0x01u) != 0u) (void)rules_apply_term_add(posting_ask_bench_rules(), term, 4u);
    if ((flags & 0x02u) != 0u) (void)rules_apply_cadence(posting_ask_bench_rules(), &cadence);
    if ((flags & 0x04u) != 0u) {
        publications_channel channel = {.channel = 7u, .mode = EDITORIAL_MODE_DESK, .enabled = 1u};
        posting_ask_bench_pubs()->channels[6] = channel;
    }
    if ((flags & 0x08u) != 0u) {
        posting_ask_bench_id(event_id, 0x20u, 1u);
        if (posting_ask_bench_seed_event_cut(event_id, 0x0002u)) {
            posting_ask_bench_drafting()->events[0].description_en_bytes = 14u;
        }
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
    ask_fuzz_require(posting_ask_bench_count(&ask_fuzz_bench, EDITORIAL_EDIT_WANTED) <= 1u);
    ask_fuzz_require(handoffs == 0u || (answers == 1u && audits == 1u));
    ask_fuzz_require(posting_ask_approver_count(posting_ask_bench_access()) <= POSTING_ASK_APPROVERS_CAP);
    ask_fuzz_require(posting_ask_editor_count(posting_ask_bench_access()) <= POSTING_ASK_EDITORS_CAP);
}

static void ask_fuzz_build_req(const uint8_t *data, uint32_t tail_len, call_request *req) {
    memset(req, 0, sizeof *req);
    req->ticket.conn = 1u + data[8];
    req->ticket.person = data[9];
    req->ticket.tool = (uint16_t)(data[10] % 24u);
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
    if ((data[15] & 0x80u) != 0u) {
        posting_ask_audit_fuzz_run(&ask_fuzz_bench, data, size);
        ask_fuzz_check_emits();
        return 0;
    }
    ask_fuzz_seed_access(data, size);
    ask_fuzz_seed_post(data, size);
    ask_fuzz_seed_state(data);
    tail = data + 16;
    tail_len = (uint32_t)(size - 16 <= CALL_ARGS_MAX ? size - 16 : CALL_ARGS_MAX);
    posting_ask_bench_put_blob(&ask_fuzz_bench, tail, tail_len <= EDITORIAL_TEXT_MAX ? tail_len : 0u, blob_hash);
    ask_fuzz_build_req(data, tail_len, &req);
    ask_fuzz_require(posting_ask_bench_ask_raw(&ask_fuzz_bench, &req, tail, tail_len) != EVTEST_ARG);
    ask_fuzz_check_emits();
    return 0;
}
