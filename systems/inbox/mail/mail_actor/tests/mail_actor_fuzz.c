#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/inbox/mail/mail_actor/tests/mail_actor_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static mail_actor_bench mail_actor_fuzz_bench;

static void mail_actor_fuzz_require(bool holds) {
    if (!holds) abort();
}

static uint8_t mail_actor_fuzz_next(const uint8_t *data, size_t size, size_t *pos) {
    if (*pos >= size) return 0U;
    *pos += 1U;
    return data[*pos - 1U];
}

static void mail_actor_fuzz_ready(const uint8_t *data, size_t size, size_t *pos) {
    mail_reply_ready ready;
    memset(&ready, 0, sizeof ready);
    ready.channel = (uint8_t)((mail_actor_fuzz_next(data, size, pos) % 16U) + 1U);
    ready.disclosure = (uint8_t)(mail_actor_fuzz_next(data, size, pos) & 1U);
    ready.revision = (uint32_t)(mail_actor_fuzz_next(data, size, pos) % 4U) + 1U;
    ready.text_bytes = mail_actor_fuzz_next(data, size, pos);
    ready.approved_by = 1U;
    memset(ready.reply_id, mail_actor_fuzz_next(data, size, pos), MAIL_ID_BYTES);
    mail_actor_fuzz_require(mail_actor_bench_step(&mail_actor_fuzz_bench, MAIL_REPLY_READY, &ready, sizeof ready));
}

static void mail_actor_fuzz_ended(const uint8_t *data, size_t size, size_t *pos) {
    mail_send_ended ended;
    memset(&ended, 0, sizeof ended);
    ended.outcome = (uint8_t)((mail_actor_fuzz_next(data, size, pos) % 3U) + 1U);
    ended.reason = (uint8_t)(mail_actor_fuzz_next(data, size, pos) % 6U);
    memset(ended.reply_id, mail_actor_fuzz_next(data, size, pos), MAIL_ID_BYTES);
    mail_actor_fuzz_require(mail_actor_bench_step(&mail_actor_fuzz_bench, MAIL_SEND_ENDED, &ended, sizeof ended));
}

static void mail_actor_fuzz_seed(const uint8_t *data, size_t size, size_t *pos) {
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t reply_id[MAIL_ID_BYTES];
    uint8_t tag = (uint8_t)((mail_actor_fuzz_next(data, size, pos) % 8U) + 1U);
    mail_actor_bench_draft spec = {.thread_id = thread_id, .text_bytes = 32U,
                                   .author_kind = (uint8_t)((tag & 1U) + 1U), .tag = tag};
    if (!mail_actor_bench_seed_thread(&mail_actor_fuzz_bench, (uint8_t)((tag % 3U) + 1U), tag, thread_id)) {
        abort();
    }
    (void)mail_actor_bench_draft_and_approve(&mail_actor_fuzz_bench, &spec, reply_id);
}

static void mail_actor_fuzz_step_one(const uint8_t *data, size_t size, size_t *pos) {
    uint8_t choice = (uint8_t)(mail_actor_fuzz_next(data, size, pos) % 4U);
    if (choice == 0U) mail_actor_fuzz_ready(data, size, pos);
    else if (choice == 1U) mail_actor_fuzz_ended(data, size, pos);
    else if (choice == 2U) {
        uint64_t starts = (uint64_t)mail_actor_fuzz_next(data, size, pos) + 1U;
        mail_actor_fuzz_require(mail_actor_bench_started(&mail_actor_fuzz_bench, starts));
    } else mail_actor_fuzz_seed(data, size, pos);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t pos = 0U;
    uint32_t steps;
    mail_actor_fuzz_require(mail_actor_bench_open(&mail_actor_fuzz_bench));
    steps = (uint32_t)(mail_actor_fuzz_next(data, size, &pos) % 12U);
    for (uint32_t step = 0U; step < steps; step++) {
        mail_actor_fuzz_step_one(data, size, &pos);
    }
    mail_actor_fuzz_require(mail_actor_bench_refold(&mail_actor_fuzz_bench));
    return 0;
}
