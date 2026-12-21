#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "systems/inbox/sources/hooks_send/tests/hooks_send_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static hooks_send_book hooks_send_fuzz_snapshot;

static void hooks_send_fuzz_require(bool holds) {
    if (!holds) abort();
}

static uint16_t hooks_send_fuzz_status(uint8_t selector) {
    static const uint16_t table[6] = {200, 400, 401, 413, 429, 500};
    return table[selector % 6U];
}

static void hooks_send_fuzz_fill_body(const unsigned char *body, size_t body_len,
                                        hooks_send_answer_spec *spec) {
    if (spec->in_blob != 0U) {
        if (body_len > HOOKS_SEND_BENCH_BLOB_CAP) body_len = HOOKS_SEND_BENCH_BLOB_CAP;
        spec->body_len = (uint32_t)body_len;
        hooks_send_fuzz_require(sha256_of(body, body_len, spec->blob_hash));
        hooks_send_bench_set_blob(body, spec->body_len, spec->blob_hash);
        return;
    }
    if (body_len > OUTCALL_ANSWERED_TAIL_MAX) body_len = OUTCALL_ANSWERED_TAIL_MAX;
    spec->body = body;
    spec->body_len = (uint32_t)body_len;
}

static void hooks_send_fuzz_fill_spec(const uint8_t *data, size_t size, hooks_send_answer_spec *spec) {
    const unsigned char *body = size <= 2U ? (const unsigned char *)"" : data + 2U;
    size_t body_len = size <= 2U ? 0U : size - 2U;
    uint8_t flags = size >= 2U ? data[1] : 0U;
    memset(spec, 0, sizeof *spec);
    spec->status = size == 0U ? 200U : hooks_send_fuzz_status(data[0]);
    spec->driver_outcome = size == 0U ? 0U : (uint8_t)(flags % 11U);
    spec->exchanged = (flags & 0x20U) != 0U ? 1U : 0U;
    spec->in_blob = (flags & 0x40U) != 0U ? 1U : 0U;
    spec->retry_after_s = (flags & 0x80U) != 0U ? 15U : 0U;
    hooks_send_fuzz_fill_body(body, body_len, spec);
}

static const hooks_send_item *hooks_send_fuzz_arm(bool use_message, bool use_instagram) {
    sources_send_wanted wanted = {0};
    sources_send_wanted_page page_wanted = {0};
    const hooks_send_item *item;
    if (use_message) {
        hooks_send_bench_make_page_wanted(0x15U, 1U, 16U, &page_wanted);
        page_wanted.channel = use_instagram ? 5U : 3U;
        hooks_send_fuzz_require(hooks_send_bench_send_wanted_page(&page_wanted));
        item = hooks_send_find_reply(hooks_send_bench_book(), page_wanted.reply_id);
    } else {
        hooks_send_bench_make_wanted(0x15U, 1U, 16U, &wanted);
        wanted.channel = use_instagram ? 6U : 4U;
        hooks_send_fuzz_require(hooks_send_bench_send_wanted_long(&wanted));
        item = hooks_send_find_reply(hooks_send_bench_book(), wanted.reply_id);
    }
    hooks_send_fuzz_require(item != NULL && hooks_send_bench_go_for(item));
    item = hooks_send_find_reply(hooks_send_bench_book(), item->reply_id);
    hooks_send_fuzz_require(item != NULL);
    return item;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    bool use_message = size > 0U && (data[0] & 1U) != 0U;
    bool use_instagram = size > 1U && (data[1] & 1U) != 0U;
    bool valid_answer = size > 1U && (data[1] & 2U) != 0U;
    const hooks_send_item *item;
    hooks_send_answer_spec spec;
    hooks_send_fuzz_require(hooks_send_bench_open());
    item = hooks_send_fuzz_arm(use_message, use_instagram);
    if (valid_answer) {
        const char *answer = use_message
            ? "{\"recipient_id\":\"r_fuzz_1\",\"message_id\":\"m_fuzz_7001\"}"
            : "{\"id\":\"m_fuzz_7002\"}";
        hooks_send_fuzz_require(hooks_send_bench_answer_inline(200U, answer, 0U, item->go_seq));
    } else {
        hooks_send_fuzz_fill_spec(data, size, &spec);
        hooks_send_fuzz_require(hooks_send_bench_answer(&spec, item->go_seq));
    }
    (void)hooks_send_busy(hooks_send_bench_book());
    (void)hooks_send_pending_count(hooks_send_bench_book());
    memcpy(&hooks_send_fuzz_snapshot, hooks_send_bench_book(), sizeof hooks_send_fuzz_snapshot);
    hooks_send_fuzz_require(hooks_send_bench_refold());
    hooks_send_fuzz_require(memcmp(&hooks_send_fuzz_snapshot, hooks_send_bench_book(),
                                     sizeof hooks_send_fuzz_snapshot) == 0);
    return 0;
}
