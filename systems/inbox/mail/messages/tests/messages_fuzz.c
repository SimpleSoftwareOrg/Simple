#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "systems/inbox/foreign/inbox_foreign.h"
#include "systems/inbox/mail/messages/tests/messages_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { CHUNK_BYTES = 16, STORED_MAX = 12, INPUT_MAX = 4 };

static mail_messages_book snapshot;

static void require_ok(bool holds) {
    if (!holds) abort();
}

static int64_t fuzz_time(uint8_t sel) {
    if (sel % 4U == 0) return INT64_MIN;
    if (sel % 4U == 1) return INT64_MAX;
    if (sel % 4U == 2) return -1;
    return (int64_t)BENCH_BASE_UTC + (int64_t)sel * 86400;
}

static uint16_t stored_kind(uint8_t sel) {
    uint8_t pick = (uint8_t)(sel % 14U);
    if (pick == 8U) return MAIL_RECEIVE_MESSAGE;
    if (pick == 9U) return MAIL_RECEIVE_WINDOW;
    if (pick == 10U) return MAIL_THREAD_LINKED;
    if (pick == 11U) return MAIL_THREAD_UNLINKED;
    if (pick == 12U) return MAIL_THREAD_ERASED;
    if (pick == 13U) return INBOX_FOREIGN_PEOPLE_REMOVED;
    return (uint16_t)(MAIL_THREAD_OPENED + pick);
}

static void fill_stored_event(const uint8_t *chunk, evtest_event *event, uint8_t buffer[MAIL_RECEIVE_MESSAGE_BYTES]) {
    uint16_t kind = stored_kind(chunk[0]);
    memset(buffer, 0, MAIL_RECEIVE_MESSAGE_BYTES);
    memcpy(buffer, chunk, CHUNK_BYTES);
    event->kind = kind;
    event->time_us = fuzz_time(chunk[1]);
    event->stored = true;
    event->payload = buffer;
    if (kind == MAIL_THREAD_OPENED) event->len = MAIL_THREAD_OPENED_BYTES;
    else if (kind == MAIL_MESSAGE_RECEIVED) event->len = MAIL_MESSAGE_RECEIVED_BYTES;
    else if (kind == MAIL_MESSAGE_REMOVED) event->len = MAIL_MESSAGE_REMOVED_BYTES;
    else if (kind == MAIL_RETENTION_SET) event->len = MAIL_RETENTION_SET_BYTES;
    else if (kind == MAIL_REJECTED) event->len = MAIL_REJECTED_BYTES;
    else if (kind == MAIL_RECEIVE_MESSAGE) event->len = MAIL_RECEIVE_MESSAGE_BYTES;
    else if (kind == MAIL_RECEIVE_WINDOW) event->len = MAIL_RECEIVE_WINDOW_BYTES;
    else if (kind == INBOX_FOREIGN_PEOPLE_REMOVED) event->len = sizeof(people_removed);
    else event->len = MAIL_STATE_CHANGED_BYTES;
}

static void fold_extreme_stored(const uint8_t *chunk) {
    uint8_t buffer[MAIL_RECEIVE_MESSAGE_BYTES];
    evtest_event event;
    fill_stored_event(chunk, &event, buffer);
    evtest_rc result = evtest_kit_fold(messages_bench_kit(), &event);
    require_ok(result == EVTEST_OK || result == EVTEST_INVALID);
}

static void run_fuzz_input(const uint8_t *chunk) {
    uint8_t pick = (uint8_t)(chunk[0] % 6U);
    if (pick == 0) {
        mail_receive_message req = messages_bench_make_receive((uint8_t)(chunk[1] % 18U), chunk[2], chunk[3], chunk[4]);
        (void)messages_bench_receive(&req);
    } else if (pick == 1) {
        (void)messages_bench_set_retention((uint8_t)(chunk[1] % 18U), (uint16_t)(chunk[2] * 2U), (uint16_t)(chunk[3] * 2U));
    } else if (pick == 2) {
        messages_bench_reset_clock((int64_t)chunk[1] * 86400);
        (void)messages_bench_tick();
    } else {
        uint8_t msg_id[MAIL_ID_BYTES] = {0};
        memcpy(msg_id, chunk + 1, 8);
        (void)messages_bench_mark((uint16_t)(MAIL_MARK_SEEN + (pick - 3U)), msg_id, chunk[9]);
    }
}

static void check_selectors_safe(void) {
    const mail_messages_book *book = messages_bench_book();
    mail_removal_item queue[4];
    const mail_message_slot *listed[4];
    uint8_t hash[MAIL_HASH_BYTES] = {0};
    (void)mail_messages_waiting(book, 1);
    (void)mail_messages_removal_queue(book, INT64_MAX, queue, 4);
    (void)mail_messages_thread(book, hash, listed, 4);
    (void)mail_messages_blob_fate(book, hash);
    (void)mail_messages_thread_person(book, hash);
    int64_t closes = 0;
    (void)mail_messages_window_closes_utc(book, hash, &closes);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t count = size < 2 ? 0 : (size - 2) / CHUNK_BYTES;
    size_t stored = size == 0 ? 0 : data[0] % (STORED_MAX + 1U);
    if (count > stored + INPUT_MAX) count = stored + INPUT_MAX;
    require_ok(messages_bench_open());
    for (size_t index = 0; index < count; index++) {
        const uint8_t *chunk = data + 2 + index * CHUNK_BYTES;
        if (index < stored) fold_extreme_stored(chunk);
        else run_fuzz_input(chunk);
    }
    check_selectors_safe();
    memcpy(&snapshot, messages_bench_book(), sizeof snapshot);
    require_ok(messages_bench_refold());
    require_ok(memcmp(&snapshot, messages_bench_book(), sizeof snapshot) == 0);
    return 0;
}
