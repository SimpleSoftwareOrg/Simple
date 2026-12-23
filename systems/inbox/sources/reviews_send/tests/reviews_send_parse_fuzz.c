#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "systems/inbox/sources/reviews_send/tests/reviews_send_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static reviews_send_book reviews_send_fuzz_snapshot;

static void reviews_send_fuzz_require(bool holds) {
    if (!holds) abort();
}

static uint16_t reviews_send_fuzz_status(uint8_t selector) {
    static const uint16_t table[6] = {200, 400, 401, 413, 429, 500};
    return table[selector % 6U];
}

static void reviews_send_fuzz_fill_body(const unsigned char *body, size_t body_len,
                                        reviews_send_answer_spec *spec) {
    if (spec->in_blob != 0U) {
        if (body_len > REVIEWS_SEND_BENCH_BLOB_CAP) body_len = REVIEWS_SEND_BENCH_BLOB_CAP;
        spec->body_len = (uint32_t)body_len;
        reviews_send_fuzz_require(sha256_of(body, body_len, spec->blob_hash));
        reviews_send_bench_set_blob(body, spec->body_len, spec->blob_hash);
        return;
    }
    if (body_len > OUTCALL_ANSWERED_TAIL_MAX) body_len = OUTCALL_ANSWERED_TAIL_MAX;
    spec->body = body;
    spec->body_len = (uint32_t)body_len;
}

static void reviews_send_fuzz_fill_spec(const uint8_t *data, size_t size, reviews_send_answer_spec *spec) {
    const unsigned char *body = size <= 2U ? (const unsigned char *)"" : data + 2U;
    size_t body_len = size <= 2U ? 0U : size - 2U;
    uint8_t flags = size >= 2U ? data[1] : 0U;
    memset(spec, 0, sizeof *spec);
    spec->status = size == 0U ? 200U : reviews_send_fuzz_status(data[0]);
    spec->driver_outcome = size == 0U ? 0U : (uint8_t)(flags % 11U);
    spec->exchanged = (flags & 0x20U) != 0U ? 1U : 0U;
    spec->in_blob = (flags & 0x40U) != 0U ? 1U : 0U;
    spec->retry_after_s = (flags & 0x80U) != 0U ? 15U : 0U;
    reviews_send_fuzz_fill_body(body, body_len, spec);
}

static void reviews_send_fuzz_token(const uint8_t *data, size_t size, const uint8_t reply_id[16]) {
    const reviews_send_item *item = reviews_send_find_reply(reviews_send_bench_book(), reply_id);
    outcall_answered event = {0};
    bool taken;
    if (size < 2U || item == NULL || item->token_step != REVIEWS_SEND_TOKEN_ASKED) return;
    reviews_send_fuzz_require(reviews_send_bench_go_for(item));
    reviews_send_fuzz_require(reviews_send_bench_count_kind(SOURCES_OUTCALL_REQUEST) == 1U);
    item = reviews_send_find_reply(reviews_send_bench_book(), reply_id);
    reviews_send_fuzz_require(item != NULL);
    event.go_seq = item->go_seq;
    event.status = reviews_send_fuzz_status((uint8_t)(data[0] / 6U));
    event.outcome = (uint8_t)(data[size - 1U] % 10U);
    event.captured = (data[size - 1U] & 0x80U) != 0U ? 1U : 0U;
    event.exchanged = (data[size - 1U] & 0x40U) != 0U ? 1U : 0U;
    taken = event.outcome == 0U && event.status == 200U && event.captured != 0U;
    reviews_send_fuzz_require(reviews_send_bench_answer_token(&event));
    reviews_send_fuzz_require(reviews_send_bench_count_kind(SOURCES_OUTCALL_RESULT) == 1U);
    reviews_send_fuzz_require(reviews_send_bench_count_kind(SOURCES_OUTCALL_WANT) == (taken ? 1U : 0U));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    sources_send_wanted wanted;
    const reviews_send_item *item;
    reviews_send_answer_spec spec;
    reviews_send_fuzz_require(reviews_send_bench_open());
    reviews_send_bench_make_wanted(0x15U, 1U, 16U, &wanted);
    reviews_send_fuzz_require(reviews_send_bench_send_wanted(&wanted));
    item = reviews_send_find_reply(reviews_send_bench_book(), wanted.reply_id);
    reviews_send_fuzz_require(item != NULL && reviews_send_bench_go_for(item));
    item = reviews_send_find_reply(reviews_send_bench_book(), wanted.reply_id);
    reviews_send_fuzz_require(item != NULL);
    reviews_send_fuzz_fill_spec(data, size, &spec);
    reviews_send_fuzz_require(reviews_send_bench_answer(&spec, item->go_seq));
    reviews_send_fuzz_token(data, size, wanted.reply_id);
    (void)reviews_send_busy(reviews_send_bench_book());
    (void)reviews_send_pending_count(reviews_send_bench_book());
    memcpy(&reviews_send_fuzz_snapshot, reviews_send_bench_book(), sizeof reviews_send_fuzz_snapshot);
    reviews_send_fuzz_require(reviews_send_bench_refold());
    reviews_send_fuzz_require(memcmp(&reviews_send_fuzz_snapshot, reviews_send_bench_book(),
                                     sizeof reviews_send_fuzz_snapshot) == 0);
    return 0;
}
