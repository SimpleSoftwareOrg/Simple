#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/mail/messages/tests/messages_bench.h"

static mail_messages_book scratch_book;

static void fill_messages_state(uint8_t fill_state) {
    mail_receive_message sample = messages_bench_make_receive(1, 1, 1, 1);
    memset(&scratch_book, 0, sizeof scratch_book);
    scratch_book.threads[0].used = 1;
    scratch_book.threads[0].channel = 1;
    scratch_book.threads[0].opened_utc = 100;
    scratch_book.threads[0].last_utc = 100;
    (void)messages_bench_thread_id_for(&sample, scratch_book.threads[0].thread_id);
    for (uint32_t index = 0; index < 1024; index++) {
        mail_message_slot *slot = &scratch_book.messages[index];
        uint8_t hash[32];
        messages_bench_hash(hash, 0x11, index + 1U);
        memcpy(slot->message_id, hash, 16);
        memcpy(slot->thread_id, scratch_book.threads[0].thread_id, 16);
        messages_bench_hash(slot->text_hash, 0xB0, index + 1U);
        messages_bench_hash(slot->sender_hash, 0x5E, index + 1U);
        slot->received_utc = 1000 + (int64_t)index;
        slot->channel = 1;
        slot->state = fill_state;
    }
    scratch_book.message_count = 1024;
    scratch_book.thread_count = 1;
}

static void t_limits_pinned_by_value(ctest_t *test) {
    CHECK_EQ_U64(test, MAIL_MESSAGES_CAP, 1024);
    CHECK_EQ_U64(test, MAIL_THREADS_CAP, 256);
    CHECK_EQ_U64(test, MAIL_SWEEP_MAX, 32);
    CHECK_EQ_U64(test, MAIL_REMOVED_HASHES_CAP, 1024);
    CHECK_EQ_U64(test, MAIL_FATE_UNKNOWN, 0);
    CHECK_EQ_U64(test, MAIL_FATE_PRESENT, 1);
    CHECK_EQ_U64(test, MAIL_FATE_REMOVED, 2);
    CHECK_EQ_U64(test, sizeof(mail_message_slot), 176);
    CHECK_EQ_U64(test, sizeof(mail_pending_ext), 72);
    CHECK_EQ_U64(test, sizeof(mail_messages_book), 223456);
}

static void t_full_of_waiting_messages_refuses_new_message(ctest_t *test) {
    mail_receive_message extra = messages_bench_make_receive(1, 9999, 1, 9999);
    mail_rejected fact;
    CHECK(test, messages_bench_open());
    fill_messages_state(MAIL_STATE_NEW);
    scratch_book.messages[5].state = MAIL_STATE_SEEN;
    CHECK(test, messages_bench_preset(&scratch_book));
    CHECK(test, messages_bench_receive(&extra));
    CHECK_EQ_U64(test, messages_bench_outputs(), 1);
    CHECK_EQ_U64(test, messages_bench_output_kind(0), MAIL_REJECTED);
    memcpy(&fact, messages_bench_output_payload(0), sizeof fact);
    CHECK_EQ_U64(test, fact.reason, MAIL_REJECT_FULL);
    CHECK_EQ_U64(test, messages_bench_book()->message_count, 1024);
}

static void t_evicts_oldest_answered_or_dropped_first(ctest_t *test) {
    mail_receive_message extra = messages_bench_make_receive(1, 9999, 1, 9999);
    uint8_t oldest_closed[16];
    uint8_t newer_closed[16];
    uint8_t oldest_waiting[16];
    CHECK(test, messages_bench_open());
    fill_messages_state(MAIL_STATE_NEW);
    scratch_book.messages[10].state = MAIL_STATE_DROPPED;
    scratch_book.messages[20].state = MAIL_STATE_ANSWERED;
    memcpy(oldest_waiting, scratch_book.messages[0].message_id, 16);
    memcpy(oldest_closed, scratch_book.messages[10].message_id, 16);
    memcpy(newer_closed, scratch_book.messages[20].message_id, 16);
    CHECK(test, messages_bench_preset(&scratch_book));
    CHECK(test, messages_bench_receive(&extra));
    CHECK_EQ_U64(test, messages_bench_output_kind(0), MAIL_MESSAGE_RECEIVED);
    CHECK(test, mail_messages_find(messages_bench_book(), oldest_waiting) != NULL);
    CHECK(test, mail_messages_find(messages_bench_book(), oldest_closed) == NULL);
    CHECK(test, mail_messages_find(messages_bench_book(), newer_closed) != NULL);
    CHECK_EQ_U64(test, messages_bench_book()->message_count, 1024);
}

static void fill_threads_state(uint8_t fill_state) {
    memset(&scratch_book, 0, sizeof scratch_book);
    for (uint32_t index = 0; index < 256; index++) {
        messages_bench_hash(scratch_book.threads[index].thread_id, 0x7A, index + 1U);
        scratch_book.threads[index].used = 1;
        scratch_book.threads[index].channel = 1;
        scratch_book.threads[index].opened_utc = 100 + (int64_t)index;
        scratch_book.threads[index].last_utc = 100 + (int64_t)index;
        messages_bench_hash(scratch_book.messages[index].message_id, 0x11, index + 1U);
        memcpy(scratch_book.messages[index].thread_id, scratch_book.threads[index].thread_id, 16);
        scratch_book.messages[index].channel = 1;
        scratch_book.messages[index].state = fill_state;
    }
    scratch_book.message_count = 256;
    scratch_book.thread_count = 256;
}

static void t_threads_cap_refuses_when_all_wait(ctest_t *test) {
    mail_receive_message extra = messages_bench_make_receive(1, 5000, 5000, 5000);
    mail_rejected fact;
    CHECK(test, messages_bench_open());
    fill_threads_state(MAIL_STATE_NEW);
    CHECK(test, messages_bench_preset(&scratch_book));
    CHECK(test, messages_bench_receive(&extra));
    CHECK_EQ_U64(test, messages_bench_output_kind(0), MAIL_REJECTED);
    memcpy(&fact, messages_bench_output_payload(0), sizeof fact);
    CHECK_EQ_U64(test, fact.reason, MAIL_REJECT_FULL);
}

static void t_threads_cap_evicts_non_waiting_thread(ctest_t *test) {
    mail_receive_message extra = messages_bench_make_receive(1, 5001, 5001, 5001);
    uint8_t evicted_thr[16];
    CHECK(test, messages_bench_open());
    fill_threads_state(MAIL_STATE_NEW);
    scratch_book.messages[12].state = MAIL_STATE_ANSWERED;
    memcpy(evicted_thr, scratch_book.threads[12].thread_id, 16);
    CHECK(test, messages_bench_preset(&scratch_book));
    CHECK(test, messages_bench_receive(&extra));
    CHECK_EQ_U64(test, messages_bench_output_kind(0), MAIL_THREAD_OPENED);
    CHECK_EQ_U64(test, messages_bench_output_kind(1), MAIL_MESSAGE_RECEIVED);
    CHECK(test, mail_messages_find_thread(messages_bench_book(), evicted_thr) == NULL);
    CHECK_EQ_U64(test, messages_bench_book()->thread_count, 256);
}

static void fold_one_removal(uint32_t number, uint8_t out_hash[32]) {
    mail_message_received recv;
    mail_message_removed rem;
    memset(&recv, 0, sizeof recv);
    messages_bench_hash(recv.message_id, 0x22, number);
    messages_bench_hash(recv.thread_id, 0x7A, 1);
    messages_bench_hash(recv.text_hash, 0xD4, number);
    messages_bench_hash(recv.sender_hash, 0x5E, number);
    recv.channel = 1;
    recv.received_utc = 1000;
    memcpy(out_hash, recv.text_hash, 32);
    (void)messages_bench_fold_stored(MAIL_MESSAGE_RECEIVED, &recv, sizeof recv);
    memset(&rem, 0, sizeof rem);
    memcpy(rem.message_id, recv.message_id, 16);
    memcpy(rem.blob_hash, recv.text_hash, 32);
    rem.channel = 1;
    rem.reason = 1;
    rem.removed_utc = 2000;
    (void)messages_bench_fold_stored(MAIL_MESSAGE_REMOVED, &rem, sizeof rem);
}

static void t_removed_hash_ring_forgets_oldest_past_1024(ctest_t *test) {
    uint8_t first_hash[32];
    uint8_t second_hash[32];
    uint8_t last_hash[32];
    uint8_t temp_hash[32];
    CHECK(test, messages_bench_open());
    fold_one_removal(1, first_hash);
    fold_one_removal(2, second_hash);
    for (uint32_t number = 3; number <= 1024; number++) {
        fold_one_removal(number, temp_hash);
    }
    CHECK_EQ_U64(test, messages_bench_book()->removed_count, 1024);
    CHECK_EQ_U64(test, mail_messages_blob_fate(messages_bench_book(), first_hash), 2);
    fold_one_removal(1025, last_hash);
    CHECK_EQ_U64(test, messages_bench_book()->removed_count, 1024);
    CHECK_EQ_U64(test, mail_messages_blob_fate(messages_bench_book(), first_hash), 0);
    CHECK_EQ_U64(test, mail_messages_blob_fate(messages_bench_book(), second_hash), 2);
    CHECK_EQ_U64(test, mail_messages_blob_fate(messages_bench_book(), last_hash), 2);
}

CTEST_SUITE("messages_capacity",
            {"limits_pinned_by_value", t_limits_pinned_by_value},
            {"full_of_waiting_messages_refuses_new_message", t_full_of_waiting_messages_refuses_new_message},
            {"evicts_oldest_answered_or_dropped_first", t_evicts_oldest_answered_or_dropped_first},
            {"threads_cap_refuses_when_all_wait", t_threads_cap_refuses_when_all_wait},
            {"threads_cap_evicts_non_waiting_thread", t_threads_cap_evicts_non_waiting_thread},
            {"removed_hash_ring_forgets_oldest_past_1024", t_removed_hash_ring_forgets_oldest_past_1024})
