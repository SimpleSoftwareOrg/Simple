#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/inbox/mail/waiting_summary/tests/waiting_summary_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { WAITING_SUMMARY_FUZZ_SLOTS = 8 };

static waiting_summary_bench waiting_summary_fuzz_bench;
static waiting_summary_bench_message waiting_summary_fuzz_messages[WAITING_SUMMARY_FUZZ_SLOTS];
static uint32_t waiting_summary_fuzz_message_count;

static void waiting_summary_fuzz_require(bool holds) {
    if (!holds) abort();
}

static uint8_t waiting_summary_fuzz_next(const uint8_t *data, size_t size, size_t *pos) {
    if (*pos >= size) return 0U;
    *pos += 1U;
    return data[*pos - 1U];
}

static int64_t waiting_summary_fuzz_time(const uint8_t *data, size_t size, size_t *pos) {
    uint8_t pick = waiting_summary_fuzz_next(data, size, pos);
    return (int64_t)WAITING_SUMMARY_BENCH_START_UTC + (int64_t)pick * 1800;
}

static void waiting_summary_fuzz_receive(const uint8_t *data, size_t size, size_t *pos) {
    uint8_t tag = (uint8_t)((waiting_summary_fuzz_next(data, size, pos) % 48U) + 1U);
    waiting_summary_bench_message message;
    int64_t now = waiting_summary_fuzz_time(data, size, pos);
    waiting_summary_fuzz_require(waiting_summary_bench_receive(&waiting_summary_fuzz_bench, now, tag, &message));
    waiting_summary_fuzz_messages[waiting_summary_fuzz_message_count % WAITING_SUMMARY_FUZZ_SLOTS] = message;
    waiting_summary_fuzz_message_count += 1U;
}

static void waiting_summary_fuzz_mark(const uint8_t *data, size_t size, size_t *pos) {
    static const uint16_t kinds[3] = {MAIL_MARK_SEEN, MAIL_MARK_ANSWERED, MAIL_MARK_DROPPED};
    uint8_t pick = (uint8_t)(waiting_summary_fuzz_next(data, size, pos) % 3U);
    uint32_t slot;
    int64_t now;
    if (waiting_summary_fuzz_message_count == 0U) return;
    slot = waiting_summary_fuzz_next(data, size, pos) % waiting_summary_fuzz_message_count;
    now = waiting_summary_fuzz_time(data, size, pos);
    (void)waiting_summary_bench_mark(&waiting_summary_fuzz_bench, now, kinds[pick],
                                     waiting_summary_fuzz_messages[slot % WAITING_SUMMARY_FUZZ_SLOTS].message_id);
}

static void waiting_summary_fuzz_reply(const uint8_t *data, size_t size, size_t *pos) {
    uint8_t tag;
    uint8_t choice = (uint8_t)(waiting_summary_fuzz_next(data, size, pos) % 5U);
    uint32_t slot;
    uint8_t reply_id[MAIL_ID_BYTES];
    const waiting_summary_bench_message *message;
    int64_t now;
    if (waiting_summary_fuzz_message_count == 0U) return;
    slot = waiting_summary_fuzz_next(data, size, pos) % waiting_summary_fuzz_message_count;
    message = &waiting_summary_fuzz_messages[slot % WAITING_SUMMARY_FUZZ_SLOTS];
    tag = (uint8_t)((waiting_summary_fuzz_next(data, size, pos) % 64U) + 1U);
    now = waiting_summary_fuzz_time(data, size, pos);
    if (!waiting_summary_bench_reply_id(message->thread_id, tag, reply_id)) return;
    if (choice == 0U) {
        (void)waiting_summary_bench_draft_reply(&waiting_summary_fuzz_bench, now, message->thread_id, tag);
        (void)waiting_summary_bench_approve_reply(&waiting_summary_fuzz_bench, now + 1, reply_id, tag);
    } else if (choice == 1U) {
        (void)waiting_summary_bench_reply_unknown(&waiting_summary_fuzz_bench, now, reply_id, 1U);
    } else if (choice == 2U) {
        (void)waiting_summary_bench_reply_sent(&waiting_summary_fuzz_bench, now, reply_id);
    } else if (choice == 3U) {
        (void)waiting_summary_bench_resolve_unknown(&waiting_summary_fuzz_bench, now, reply_id,
                                                    MAIL_RESOLVE_SENT);
    } else {
        (void)waiting_summary_bench_resolve_unknown(&waiting_summary_fuzz_bench, now, reply_id,
                                                    MAIL_RESOLVE_NOT_SENT);
    }
}

static void waiting_summary_fuzz_tick(const uint8_t *data, size_t size, size_t *pos) {
    int64_t now = waiting_summary_fuzz_time(data, size, pos);
    (void)waiting_summary_bench_tick(&waiting_summary_fuzz_bench, now);
}

static void waiting_summary_fuzz_start(const uint8_t *data, size_t size, size_t *pos) {
    int64_t now = waiting_summary_fuzz_time(data, size, pos);
    (void)waiting_summary_bench_start(&waiting_summary_fuzz_bench, now);
}

static void waiting_summary_fuzz_step(const uint8_t *data, size_t size, size_t *pos) {
    uint8_t choice = (uint8_t)(waiting_summary_fuzz_next(data, size, pos) % 6U);
    if (choice == 0U) waiting_summary_fuzz_receive(data, size, pos);
    else if (choice == 1U) waiting_summary_fuzz_mark(data, size, pos);
    else if (choice == 2U) waiting_summary_fuzz_reply(data, size, pos);
    else if (choice == 3U) waiting_summary_fuzz_tick(data, size, pos);
    else if (choice == 4U) waiting_summary_fuzz_tick(data, size, pos);
    else waiting_summary_fuzz_start(data, size, pos);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t pos = 0U;
    uint32_t steps;
    waiting_summary_fuzz_message_count = 0U;
    waiting_summary_fuzz_require(waiting_summary_bench_open(&waiting_summary_fuzz_bench));
    steps = (uint32_t)(waiting_summary_fuzz_next(data, size, &pos) % 12U);
    for (uint32_t step = 0U; step < steps; step++) waiting_summary_fuzz_step(data, size, &pos);
    waiting_summary_fuzz_require(waiting_summary_bench_refold_matches(&waiting_summary_fuzz_bench));
    return 0;
}
