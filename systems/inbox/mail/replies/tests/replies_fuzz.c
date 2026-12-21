#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/inbox/mail/replies/tests/replies_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { REPLIES_FUZZ_CHUNK = 16, REPLIES_FUZZ_STORED_MAX = 12, REPLIES_FUZZ_INPUT_MAX = 4 };

static mail_replies_book replies_fuzz_snapshot;

static const uint16_t REPLIES_FUZZ_STORED_KINDS[] = {
    MAIL_THREAD_OPENED, MAIL_MESSAGE_RECEIVED, MAIL_MESSAGE_ANSWERED, MAIL_MESSAGE_DROPPED,
    MAIL_MESSAGE_REMOVED, MAIL_REPLY_DRAFTED, MAIL_REPLY_EDITED, MAIL_REPLY_REWRITTEN,
    MAIL_REPLY_APPROVED, MAIL_REPLY_READY, MAIL_REPLY_SENT, MAIL_REPLY_FAILED,
    MAIL_REPLY_UNKNOWN, MAIL_REPLY_RESOLVED, MAIL_REPLY_WITHDRAWN, MAIL_ANSWER_WINDOW_SET,
    MAIL_REPLY_REJECTED, MAIL_RECEIVE_MESSAGE, MAIL_RECEIVE_WINDOW, MAIL_RETENTION_SET,
    MAIL_THREAD_ERASED, MAIL_REPLY_FAILED_TOO_LONG, MAIL_REPLY_FAILED_WINDOW_CLOSED,
};

static const uint32_t REPLIES_FUZZ_STORED_LENS[] = {
    MAIL_THREAD_OPENED_BYTES, MAIL_MESSAGE_RECEIVED_BYTES, MAIL_STATE_CHANGED_BYTES,
    MAIL_STATE_CHANGED_BYTES, MAIL_MESSAGE_REMOVED_BYTES, MAIL_REPLY_DRAFTED_BYTES,
    MAIL_REPLY_REVISED_BYTES, MAIL_REPLY_REVISED_BYTES, MAIL_REPLY_APPROVED_BYTES,
    MAIL_REPLY_READY_BYTES, MAIL_REPLY_SENT_BYTES, MAIL_REPLY_FAILED_BYTES,
    MAIL_REPLY_UNKNOWN_BYTES, MAIL_REPLY_RESOLVED_BYTES, MAIL_REPLY_WITHDRAWN_BYTES,
    MAIL_ANSWER_WINDOW_SET_BYTES, MAIL_REPLY_REJECTED_BYTES, MAIL_RECEIVE_MESSAGE_BYTES,
    MAIL_RECEIVE_WINDOW_BYTES, MAIL_RETENTION_SET_BYTES, MAIL_THREAD_ERASED_BYTES,
    MAIL_REPLY_FAILED_BYTES, MAIL_REPLY_FAILED_BYTES,
};

static void replies_fuzz_require(bool holds) {
    if (!holds) abort();
}

static int64_t replies_fuzz_time(uint8_t sel) {
    if (sel % 4U == 0) return INT64_MIN;
    if (sel % 4U == 1) return INT64_MAX;
    if (sel % 4U == 2) return -1;
    return (int64_t)REPLIES_BENCH_BASE_UTC + (int64_t)sel * 3600;
}

static void replies_fuzz_fold_stored(const uint8_t *chunk) {
    size_t count = sizeof REPLIES_FUZZ_STORED_KINDS / sizeof REPLIES_FUZZ_STORED_KINDS[0];
    size_t pick = chunk[0] % count;
    uint8_t buffer[MAIL_RECEIVE_MESSAGE_BYTES];
    evtest_event event;
    memset(buffer, 0, sizeof buffer);
    memcpy(buffer, chunk, REPLIES_FUZZ_CHUNK);
    event.kind = REPLIES_FUZZ_STORED_KINDS[pick];
    event.len = REPLIES_FUZZ_STORED_LENS[pick];
    event.payload = buffer;
    event.time_us = replies_fuzz_time(chunk[1]);
    event.stored = true;
    evtest_rc result = evtest_kit_fold(replies_bench_kit(), &event);
    replies_fuzz_require(result == EVTEST_OK || result == EVTEST_INVALID);
}

static void replies_fuzz_run_other(uint8_t pick, const uint8_t *chunk) {
    uint8_t reply_id[16] = {0};
    memcpy(reply_id, chunk + 1, 8);
    if (pick == 3) {
        mail_reply_approve req = {.revision = chunk[9], .person = chunk[10]};
        memcpy(req.reply_id, reply_id, 16);
        memcpy(req.expected_hash, chunk + 4, 12);
        (void)replies_bench_approve(&req);
    } else if (pick == 4) {
        mail_reply_rewrite req = {.text_bytes = chunk[9] * 4U, .person = chunk[10]};
        memcpy(req.reply_id, reply_id, 16);
        memcpy(req.text_hash, chunk + 4, 12);
        (void)replies_bench_rewrite(&req);
    } else if (pick == 5) {
        mail_reply_resolve_unknown req = {.person = chunk[9], .resolution = (uint8_t)(chunk[10] % 3U)};
        memcpy(req.reply_id, reply_id, 16);
        (void)replies_bench_resolve(&req);
    } else {
        (void)replies_bench_withdraw(reply_id, chunk[9]);
    }
}

static void replies_fuzz_run_input(const uint8_t *chunk) {
    uint8_t pick = (uint8_t)(chunk[0] % 8U);
    if (pick == 0) {
        mail_reply_draft req = {.text_bytes = chunk[1] * 4U, .author_kind = (uint8_t)(chunk[2] % 3U),
                                .person = chunk[3]};
        memcpy(req.thread_id, chunk + 4, 8);
        memcpy(req.text_hash, chunk + 4, 12);
        memcpy(req.nonce, chunk + 8, 8);
        (void)replies_bench_draft(&req);
    } else if (pick == 1) {
        mail_reply_edit req = {.text_bytes = chunk[1] * 4U, .author_kind = (uint8_t)(chunk[2] % 3U),
                               .person = chunk[3]};
        memcpy(req.reply_id, chunk + 4, 8);
        memcpy(req.text_hash, chunk + 4, 12);
        (void)replies_bench_edit(&req);
    } else if (pick == 2) {
        (void)replies_bench_set_window((uint8_t)(chunk[1] % 18U), (uint32_t)chunk[2] * 86400U);
    } else if (pick == 7) {
        replies_bench_advance_seconds((uint64_t)chunk[1] * 86400U);
        (void)replies_bench_tick();
    } else {
        replies_fuzz_run_other(pick, chunk);
    }
}

static void replies_fuzz_check_selectors(void) {
    const mail_replies_book *book = replies_bench_book();
    const mail_reply_slot *listed[4];
    mail_reply_removal_item queue[4];
    uint8_t key[MAIL_ID_BYTES] = {0};
    uint8_t hash[MAIL_HASH_BYTES] = {0};
    (void)mail_replies_find(book, key);
    (void)mail_replies_find_thread(book, key);
    (void)mail_replies_in_flight(book, key);
    (void)mail_replies_waiting_approval(book, listed, 4);
    (void)mail_replies_for_thread(book, key, listed, 4);
    (void)mail_replies_window_s(book, 1);
    (void)mail_replies_removal_queue(book, replies_bench_now_sec(), queue, 4);
    (void)mail_replies_blob_fate(book, hash);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t count = size < 2 ? 0 : (size - 2) / REPLIES_FUZZ_CHUNK;
    size_t stored = size == 0 ? 0 : data[0] % (REPLIES_FUZZ_STORED_MAX + 1U);
    if (count > stored + REPLIES_FUZZ_INPUT_MAX) count = stored + REPLIES_FUZZ_INPUT_MAX;
    replies_fuzz_require(replies_bench_open());
    for (size_t index = 0; index < count; index++) {
        const uint8_t *chunk = data + 2 + index * REPLIES_FUZZ_CHUNK;
        if (index < stored) replies_fuzz_fold_stored(chunk);
        else replies_fuzz_run_input(chunk);
    }
    replies_fuzz_check_selectors();
    memcpy(&replies_fuzz_snapshot, replies_bench_book(), sizeof replies_fuzz_snapshot);
    replies_fuzz_require(replies_bench_refold());
    replies_fuzz_require(memcmp(&replies_fuzz_snapshot, replies_bench_book(),
                                sizeof replies_fuzz_snapshot) == 0);
    return 0;
}
