#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/foreign/inbox_foreign.h"
#include "systems/inbox/mail/messages/tests/messages_bench.h"

static uint8_t last_reject_reason(void) {
    mail_rejected fact;
    const unsigned char *payload = messages_bench_output_payload(0);
    if (payload == NULL) return 0;
    memcpy(&fact, payload, sizeof fact);
    return fact.reason;
}

static void t_receive_opens_thread_and_records_hash_only(ctest_t *test) {
    mail_receive_message req = messages_bench_make_receive(1, 10, 20, 30);
    uint8_t msg_id[16];
    uint8_t thr_id[16];
    CHECK(test, messages_bench_open());
    CHECK(test, messages_bench_id_for(&req, msg_id));
    CHECK(test, messages_bench_thread_id_for(&req, thr_id));
    CHECK(test, messages_bench_receive(&req));
    CHECK_EQ_U64(test, messages_bench_outputs(), 2);
    CHECK_EQ_U64(test, messages_bench_output_kind(0), MAIL_THREAD_OPENED);
    CHECK_EQ_U64(test, messages_bench_output_kind(1), MAIL_MESSAGE_RECEIVED);
    const mail_message_slot *slot = mail_messages_find(messages_bench_book(), msg_id);
    CHECK(test, slot != NULL);
    CHECK_EQ_U64(test, slot->state, 1);
    CHECK_EQ_U64(test, slot->channel, 1);
    CHECK_EQ_U64(test, slot->text_bytes, 128);
    CHECK_EQ_MEM(test, slot->text_hash, 32, req.text_hash, 32);
    CHECK_EQ_MEM(test, slot->thread_id, 16, thr_id, 16);
}

static void t_duplicate_receive_is_idempotent(ctest_t *test) {
    mail_receive_message req = messages_bench_make_receive(2, 11, 21, 31);
    CHECK(test, messages_bench_open());
    CHECK(test, messages_bench_receive(&req));
    CHECK_EQ_U64(test, messages_bench_outputs(), 2);
    messages_bench_advance_seconds(60);
    CHECK(test, messages_bench_receive(&req));
    CHECK_EQ_U64(test, messages_bench_outputs(), 0);
    CHECK_EQ_U64(test, messages_bench_book()->message_count, 1);
    CHECK_EQ_U64(test, messages_bench_book()->thread_count, 1);
}

static void t_seen_and_answered_moves_succeed(ctest_t *test) {
    mail_receive_message first = messages_bench_make_receive(1, 1, 1, 1);
    uint8_t first_id[16];
    CHECK(test, messages_bench_open());
    CHECK(test, messages_bench_id_for(&first, first_id));
    CHECK(test, messages_bench_receive(&first));
    CHECK(test, messages_bench_mark(MAIL_MARK_SEEN, first_id, 42));
    CHECK_EQ_U64(test, mail_messages_find(messages_bench_book(), first_id)->state, 2);
    CHECK(test, messages_bench_mark(MAIL_MARK_ANSWERED, first_id, 42));
    CHECK_EQ_U64(test, mail_messages_find(messages_bench_book(), first_id)->state, 3);
}

static void t_direct_answer_and_drop_moves_succeed(ctest_t *test) {
    mail_receive_message req;
    uint8_t second_id[16];
    uint8_t third_id[16];
    CHECK(test, messages_bench_open());
    req = messages_bench_make_receive(1, 2, 1, 2);
    CHECK(test, messages_bench_id_for(&req, second_id));
    CHECK(test, messages_bench_receive(&req));
    req = messages_bench_make_receive(1, 3, 1, 3);
    CHECK(test, messages_bench_id_for(&req, third_id));
    CHECK(test, messages_bench_receive(&req));
    CHECK(test, messages_bench_mark(MAIL_MARK_ANSWERED, second_id, 43));
    CHECK_EQ_U64(test, mail_messages_find(messages_bench_book(), second_id)->state, 3);
    CHECK(test, messages_bench_mark(MAIL_MARK_DROPPED, third_id, 44));
    CHECK_EQ_U64(test, mail_messages_find(messages_bench_book(), third_id)->state, 4);
}

static void t_illegal_state_moves_are_refused(ctest_t *test) {
    mail_receive_message req = messages_bench_make_receive(1, 5, 5, 5);
    uint8_t msg_id[16];
    uint8_t missing_id[16] = {9};
    CHECK(test, messages_bench_open());
    CHECK(test, messages_bench_id_for(&req, msg_id));
    CHECK(test, messages_bench_receive(&req));
    CHECK(test, messages_bench_mark(MAIL_MARK_SEEN, missing_id, 1));
    CHECK_EQ_U64(test, last_reject_reason(), MAIL_REJECT_NOT_FOUND);
    CHECK(test, messages_bench_mark(MAIL_MARK_SEEN, msg_id, 1));
    CHECK(test, messages_bench_mark(MAIL_MARK_SEEN, msg_id, 1));
    CHECK_EQ_U64(test, last_reject_reason(), MAIL_REJECT_BAD_TRANSITION);
    CHECK(test, messages_bench_mark(MAIL_MARK_ANSWERED, msg_id, 1));
    CHECK(test, messages_bench_mark(MAIL_MARK_DROPPED, msg_id, 1));
    CHECK_EQ_U64(test, last_reject_reason(), MAIL_REJECT_BAD_TRANSITION);
    CHECK(test, messages_bench_mark(MAIL_MARK_SEEN, msg_id, 1));
    CHECK_EQ_U64(test, last_reject_reason(), MAIL_REJECT_BAD_TRANSITION);
}

static void t_thread_lists_oldest_first(ctest_t *test) {
    mail_receive_message req;
    uint8_t thr_id[16];
    uint8_t first_id[16];
    uint8_t second_id[16];
    uint8_t third_id[16];
    const mail_message_slot *listed[4];
    CHECK(test, messages_bench_open());
    req = messages_bench_make_receive(3, 1, 99, 1);
    CHECK(test, messages_bench_thread_id_for(&req, thr_id));
    CHECK(test, messages_bench_id_for(&req, first_id));
    CHECK(test, messages_bench_receive(&req));
    messages_bench_advance_seconds(10);
    req = messages_bench_make_receive(3, 2, 99, 2);
    CHECK(test, messages_bench_id_for(&req, second_id));
    CHECK(test, messages_bench_receive(&req));
    messages_bench_advance_seconds(10);
    req = messages_bench_make_receive(3, 3, 99, 3);
    CHECK(test, messages_bench_id_for(&req, third_id));
    CHECK(test, messages_bench_receive(&req));
    CHECK_EQ_U64(test, mail_messages_thread(messages_bench_book(), thr_id, listed, 4), 3);
    CHECK_EQ_MEM(test, listed[0]->message_id, 16, first_id, 16);
    CHECK_EQ_MEM(test, listed[1]->message_id, 16, second_id, 16);
    CHECK_EQ_MEM(test, listed[2]->message_id, 16, third_id, 16);
}

static void t_waiting_counts_per_channel(ctest_t *test) {
    mail_receive_message req;
    uint8_t first_id[16];
    uint8_t third_id[16];
    CHECK(test, messages_bench_open());
    req = messages_bench_make_receive(3, 1, 99, 1);
    CHECK(test, messages_bench_id_for(&req, first_id));
    CHECK(test, messages_bench_receive(&req));
    req = messages_bench_make_receive(3, 2, 99, 2);
    CHECK(test, messages_bench_receive(&req));
    req = messages_bench_make_receive(3, 3, 99, 3);
    CHECK(test, messages_bench_id_for(&req, third_id));
    CHECK(test, messages_bench_receive(&req));
    req = messages_bench_make_receive(4, 1, 99, 4);
    CHECK(test, messages_bench_receive(&req));
    CHECK(test, messages_bench_mark(MAIL_MARK_SEEN, first_id, 7));
    CHECK(test, messages_bench_mark(MAIL_MARK_DROPPED, third_id, 7));
    mail_waiting_counts wait_three = mail_messages_waiting(messages_bench_book(), 3);
    mail_waiting_counts wait_four = mail_messages_waiting(messages_bench_book(), 4);
    CHECK_EQ_U64(test, wait_three.new_count, 1);
    CHECK_EQ_U64(test, wait_three.seen_count, 1);
    CHECK_EQ_U64(test, wait_three.total, 2);
    CHECK_EQ_U64(test, wait_four.total, 1);
}

static void t_receive_rejects_bad_inputs(ctest_t *test) {
    mail_receive_message bad = messages_bench_make_receive(1, 1, 1, 1);
    CHECK(test, messages_bench_open());
    memset(bad.text_hash, 0, 32);
    CHECK(test, messages_bench_receive(&bad));
    CHECK_EQ_U64(test, last_reject_reason(), MAIL_REJECT_BAD_HASH);
    bad = messages_bench_make_receive(1, 1, 1, 1);
    memset(bad.sender_hash, 0, 32);
    CHECK(test, messages_bench_receive(&bad));
    CHECK_EQ_U64(test, last_reject_reason(), MAIL_REJECT_BAD_HASH);
}

static void t_receive_window_recorded_and_absent_answers_none(ctest_t *test) {
    mail_receive_message req = messages_bench_make_receive(3, 81, 82, 83);
    uint8_t msg_id[16];
    int64_t closes = 99;
    CHECK(test, messages_bench_open());
    CHECK(test, messages_bench_id_for(&req, msg_id));
    CHECK(test, messages_bench_receive(&req));
    CHECK(test, !mail_messages_window_closes_utc(messages_bench_book(), msg_id, &closes));
    CHECK_EQ_I64(test, closes, 0);
    CHECK(test, messages_bench_receive_window(3, req.ext_id_hash, 1700003600));
    CHECK(test, mail_messages_window_closes_utc(messages_bench_book(), msg_id, &closes));
    CHECK_EQ_I64(test, closes, 1700003600);
    CHECK(test, messages_bench_refold());
    closes = 0;
    CHECK(test, mail_messages_window_closes_utc(messages_bench_book(), msg_id, &closes));
    CHECK_EQ_I64(test, closes, 1700003600);
}

static void messages_check_link_clears(ctest_t *test, const uint8_t thr_id[16]) {
    mail_thread_linked linked = {.linked_utc = 1000, .person_id = 7, .linked_by = 1};
    mail_thread_erased erased = {.erased_utc = 1003, .person = 1};
    people_removed removed = {.person = 7};
    memcpy(linked.thread_id, thr_id, 16);
    memcpy(erased.thread_id, thr_id, 16);
    CHECK(test, messages_bench_fold_stored(MAIL_THREAD_LINKED, &linked, sizeof linked));
    CHECK(test, messages_bench_fold_stored(MAIL_THREAD_ERASED, &erased, sizeof erased));
    CHECK_EQ_U64(test, mail_messages_thread_person(messages_bench_book(), thr_id), 0);
    CHECK(test, messages_bench_fold_stored(MAIL_THREAD_LINKED, &linked, sizeof linked));
    CHECK(test, messages_bench_fold_stored(INBOX_FOREIGN_PEOPLE_REMOVED, &removed, sizeof removed));
    CHECK_EQ_U64(test, mail_messages_thread_person(messages_bench_book(), thr_id), 0);
}

static void t_thread_person_link_unlink_and_clears(ctest_t *test) {
    mail_receive_message req = messages_bench_make_receive(1, 91, 92, 93);
    uint8_t thr_id[16];
    mail_thread_linked linked = {.linked_utc = 1000, .person_id = 7, .linked_by = 1};
    mail_thread_linked second = {.linked_utc = 1001, .person_id = 9, .linked_by = 1};
    mail_thread_unlinked unlinked = {.unlinked_utc = 1002, .person_id = 7, .unlinked_by = 1};
    CHECK(test, messages_bench_open());
    CHECK(test, messages_bench_thread_id_for(&req, thr_id));
    CHECK(test, messages_bench_receive(&req));
    CHECK_EQ_U64(test, mail_messages_thread_person(messages_bench_book(), thr_id), 0);
    memcpy(linked.thread_id, thr_id, 16);
    memcpy(second.thread_id, thr_id, 16);
    memcpy(unlinked.thread_id, thr_id, 16);
    CHECK(test, messages_bench_fold_stored(MAIL_THREAD_LINKED, &linked, sizeof linked));
    CHECK_EQ_U64(test, mail_messages_thread_person(messages_bench_book(), thr_id), 7);
    CHECK(test, messages_bench_fold_stored(MAIL_THREAD_LINKED, &second, sizeof second));
    CHECK_EQ_U64(test, mail_messages_thread_person(messages_bench_book(), thr_id), 7);
    CHECK(test, messages_bench_fold_stored(MAIL_THREAD_UNLINKED, &unlinked, sizeof unlinked));
    CHECK_EQ_U64(test, mail_messages_thread_person(messages_bench_book(), thr_id), 0);
    messages_check_link_clears(test, thr_id);
}

static void t_thread_person_survives_retention_sweep(ctest_t *test) {
    mail_receive_message req = messages_bench_make_receive(1, 94, 95, 96);
    uint8_t thr_id[16];
    uint8_t msg_id[16];
    mail_thread_linked linked = {.linked_utc = 1000, .person_id = 12, .linked_by = 1};
    CHECK(test, messages_bench_open());
    CHECK(test, messages_bench_thread_id_for(&req, thr_id));
    CHECK(test, messages_bench_id_for(&req, msg_id));
    CHECK(test, messages_bench_receive(&req));
    memcpy(linked.thread_id, thr_id, 16);
    CHECK(test, messages_bench_fold_stored(MAIL_THREAD_LINKED, &linked, sizeof linked));
    messages_bench_advance_seconds(31U * 86400U);
    CHECK(test, messages_bench_tick());
    CHECK_EQ_U64(test, mail_messages_find(messages_bench_book(), msg_id)->state, 5);
    CHECK_EQ_U64(test, mail_messages_thread_person(messages_bench_book(), thr_id), 12);
}

CTEST_SUITE("messages_state",
            {"receive_opens_thread_and_records_hash_only", t_receive_opens_thread_and_records_hash_only},
            {"duplicate_receive_is_idempotent", t_duplicate_receive_is_idempotent},
            {"seen_and_answered_moves_succeed", t_seen_and_answered_moves_succeed},
            {"direct_answer_and_drop_moves_succeed", t_direct_answer_and_drop_moves_succeed},
            {"illegal_state_moves_are_refused", t_illegal_state_moves_are_refused},
            {"thread_lists_oldest_first", t_thread_lists_oldest_first},
            {"waiting_counts_per_channel", t_waiting_counts_per_channel},
            {"receive_rejects_bad_inputs", t_receive_rejects_bad_inputs},
            {"receive_window_recorded_and_absent_answers_none",
             t_receive_window_recorded_and_absent_answers_none},
            {"thread_person_link_unlink_and_clears", t_thread_person_link_unlink_and_clears},
            {"thread_person_survives_retention_sweep", t_thread_person_survives_retention_sweep})
