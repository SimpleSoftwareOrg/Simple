#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "systems/inbox/sources/telegram_send/tests/telegram_send_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static telegram_send_book tg_send_fuzz_snapshot;

static void tg_send_fuzz_require(bool holds) {
    if (!holds) abort();
}

static uint16_t tg_send_fuzz_status(uint8_t selector) {
    static const uint16_t table[6] = {200, 400, 401, 413, 429, 500};
    return table[selector % 6U];
}

static void tg_send_fuzz_fill_body(const unsigned char *body, size_t body_len,
                                   telegram_send_answer_spec *spec) {
    if (spec->in_blob != 0U) {
        if (body_len > TELEGRAM_SEND_BENCH_BLOB_CAP) body_len = TELEGRAM_SEND_BENCH_BLOB_CAP;
        spec->body_len = (uint32_t)body_len;
        tg_send_fuzz_require(sha256_of(body, body_len, spec->blob_hash));
        telegram_send_bench_set_blob(body, spec->body_len, spec->blob_hash);
        return;
    }
    if (body_len > OUTCALL_ANSWERED_TAIL_MAX) body_len = OUTCALL_ANSWERED_TAIL_MAX;
    spec->body = body;
    spec->body_len = (uint32_t)body_len;
}

static void tg_send_fuzz_fill_spec(const uint8_t *data, size_t size, telegram_send_answer_spec *spec) {
    const unsigned char *body = size <= 2U ? (const unsigned char *)"" : data + 2U;
    size_t body_len = size <= 2U ? 0U : size - 2U;
    uint8_t flags = size >= 2U ? data[1] : 0U;
    memset(spec, 0, sizeof *spec);
    spec->status = size == 0U ? 200U : tg_send_fuzz_status(data[0]);
    spec->driver_outcome = size == 0U ? 0U : (uint8_t)(flags % 11U);
    spec->exchanged = (flags & 0x20U) != 0U ? 1U : 0U;
    spec->in_blob = (flags & 0x40U) != 0U ? 1U : 0U;
    spec->retry_after_s = (flags & 0x80U) != 0U ? 15U : 0U;
    tg_send_fuzz_fill_body(body, body_len, spec);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    sources_send_wanted wanted;
    const telegram_send_item *item;
    telegram_send_answer_spec spec;
    tg_send_fuzz_require(telegram_send_bench_open());
    telegram_send_bench_make_wanted(0x15U, 1U, 16U, &wanted);
    tg_send_fuzz_require(telegram_send_bench_send_wanted(&wanted));
    item = telegram_send_find_reply(telegram_send_bench_book(), wanted.reply_id);
    tg_send_fuzz_require(item != NULL && telegram_send_bench_go_for(item));
    item = telegram_send_find_reply(telegram_send_bench_book(), wanted.reply_id);
    tg_send_fuzz_require(item != NULL);
    tg_send_fuzz_fill_spec(data, size, &spec);
    tg_send_fuzz_require(telegram_send_bench_answer(&spec, item->go_seq));
    (void)telegram_send_busy(telegram_send_bench_book());
    (void)telegram_send_pending_count(telegram_send_bench_book());
    memcpy(&tg_send_fuzz_snapshot, telegram_send_bench_book(), sizeof tg_send_fuzz_snapshot);
    tg_send_fuzz_require(telegram_send_bench_refold());
    tg_send_fuzz_require(memcmp(&tg_send_fuzz_snapshot, telegram_send_bench_book(),
                                sizeof tg_send_fuzz_snapshot) == 0);
    return 0;
}
