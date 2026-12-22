#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/mail/mail_actor/tests/mail_actor_bench.h"

enum {
    MAIL_ACTOR_REFUSAL_BASE_SECONDS = 1769940000,
    MAIL_ACTOR_REFUSAL_WINDOW_DELAY = 100
};

static mail_actor_bench mail_actor_refusal_bench;

static bool mail_actor_refusal_seed_telegram(uint8_t tag, const char *chat_text,
                                             uint8_t out_thread[MAIL_ID_BYTES]) {
    if (!mail_actor_bench_seed_thread(&mail_actor_refusal_bench, 1U, tag, out_thread)) return false;
    return mail_actor_bench_add_recipient(&mail_actor_refusal_bench, 1U, tag, chat_text);
}

static bool mail_actor_refusal_draft_person(const uint8_t thread_id[MAIL_ID_BYTES], uint8_t tag,
                                            uint32_t text_bytes, uint8_t out_reply_id[MAIL_ID_BYTES]) {
    mail_actor_bench_draft spec = {.thread_id = thread_id, .text_bytes = text_bytes,
                                   .author_kind = MAIL_AUTHOR_PERSON, .tag = tag};
    return mail_actor_bench_draft_and_approve(&mail_actor_refusal_bench, &spec, out_reply_id);
}

static bool mail_actor_refusal_draft_model(const uint8_t thread_id[MAIL_ID_BYTES], uint8_t tag,
                                           uint8_t out_reply_id[MAIL_ID_BYTES]) {
    mail_actor_bench_draft spec = {.thread_id = thread_id, .text_bytes = 30U,
                                   .author_kind = MAIL_AUTHOR_MODEL, .tag = tag};
    return mail_actor_bench_draft_and_approve(&mail_actor_refusal_bench, &spec, out_reply_id);
}

static bool mail_actor_refusal_ready_from_slot(const uint8_t reply_id[MAIL_ID_BYTES],
                                               int64_t ready_utc, mail_reply_ready *out_ready) {
    const mail_reply_slot *slot = mail_replies_find(&mail_actor_refusal_bench.replies.book, reply_id);
    if (slot == NULL) return false;
    memset(out_ready, 0, sizeof *out_ready);
    memcpy(out_ready->reply_id, slot->reply_id, MAIL_ID_BYTES);
    memcpy(out_ready->thread_id, slot->thread_id, MAIL_ID_BYTES);
    memcpy(out_ready->recipient_mark_hash, slot->recipient_mark_hash, MAIL_HASH_BYTES);
    memcpy(out_ready->text_hash, slot->text_hash, MAIL_HASH_BYTES);
    out_ready->ready_utc = ready_utc;
    out_ready->revision = slot->revision;
    out_ready->text_bytes = slot->text_bytes;
    out_ready->approved_by = slot->approved_by;
    out_ready->channel = slot->channel;
    out_ready->disclosure = slot->disclosure;
    return true;
}

static void mail_actor_refusal_check_refused(ctest_t *test, uint8_t reason, bool reply_failed) {
    mail_send_refused refused;
    uint64_t expected_failed = reply_failed ? 1U : 0U;
    CHECK_EQ_U64(test, mail_actor_bench_count_kind(&mail_actor_refusal_bench, MAIL_SEND_REFUSED), 1);
    CHECK(test, mail_actor_bench_find_kind(&mail_actor_refusal_bench, MAIL_SEND_REFUSED,
                                           &refused, sizeof refused));
    CHECK_EQ_U64(test, refused.reason, reason);
    CHECK_EQ_U64(test, mail_actor_bench_count_kind(&mail_actor_refusal_bench, MAIL_SEND_WANTED), 0);
    CHECK_EQ_U64(test, mail_actor_bench_count_kind(&mail_actor_refusal_bench, MAIL_SEND_WANTED_LONG), 0);
    CHECK_EQ_U64(test, mail_actor_bench_count_kind(&mail_actor_refusal_bench, MAIL_SEND_WANTED_PAGE), 0);
    CHECK_EQ_U64(test, mail_actor_bench_count_kind(&mail_actor_refusal_bench, MAIL_REPLY_FAILED),
                 expected_failed);
}

static bool mail_actor_refusal_store_flight(uint8_t tag, uint64_t send_seq,
                                            const uint8_t thread_id[MAIL_ID_BYTES]) {
    mail_send_wanted wanted;
    memset(&wanted, 0, sizeof wanted);
    wanted.send_seq = send_seq;
    memset(wanted.reply_id, tag, MAIL_ID_BYTES);
    memcpy(wanted.thread_id, thread_id, MAIL_ID_BYTES);
    memset(wanted.recipient_blob_hash, tag, MAIL_HASH_BYTES);
    memset(wanted.text_hash, tag, MAIL_HASH_BYTES);
    memset(wanted.recipient_mark_hash, tag, MAIL_HASH_BYTES);
    wanted.revision = 1U;
    wanted.text_bytes = 30U;
    wanted.recipient_blob_bytes = 10U;
    wanted.approved_by = 7U;
    wanted.channel = 1U;
    return mail_actor_bench_step(&mail_actor_refusal_bench, MAIL_SEND_WANTED, &wanted, sizeof wanted);
}

static bool mail_actor_refusal_fill_flights(void) {
    uint8_t dummy_thread[MAIL_ID_BYTES];
    for (uint32_t index = 0; index < 16U; index++) {
        memset(dummy_thread, (int)(index + 1U), MAIL_ID_BYTES);
        if (!mail_actor_refusal_store_flight((uint8_t)(index + 1U), (uint64_t)index + 1U, dummy_thread)) {
            return false;
        }
    }
    return true;
}

static bool mail_actor_refusal_set_window(uint8_t channel, uint8_t tag, int64_t closes_utc) {
    mail_receive_window window;
    memset(&window, 0, sizeof window);
    memset(window.ext_id_hash, tag, MAIL_HASH_BYTES);
    window.window_closes_utc = closes_utc;
    window.channel = channel;
    return mail_actor_bench_step(&mail_actor_refusal_bench, MAIL_RECEIVE_WINDOW, &window, sizeof window);
}

static bool mail_actor_refusal_seed_page_window(uint8_t tag, int64_t closes_utc,
                                                uint8_t out_thread_id[MAIL_ID_BYTES]) {
    if (!mail_actor_bench_seed_thread(&mail_actor_refusal_bench, 3U, tag, out_thread_id)) return false;
    if (!mail_actor_bench_add_recipient(&mail_actor_refusal_bench, 3U, tag, "page-fixture-chat")) return false;
    return mail_actor_refusal_set_window(3U, tag, closes_utc);
}

static bool mail_actor_refusal_approve_fact(const uint8_t reply_id[MAIL_ID_BYTES]) {
    const mail_reply_slot *slot = mail_replies_find(&mail_actor_refusal_bench.replies.book, reply_id);
    mail_reply_approved approved;
    if (slot == NULL) return false;
    memset(&approved, 0, sizeof approved);
    memcpy(approved.reply_id, slot->reply_id, MAIL_ID_BYTES);
    memcpy(approved.approved_hash, slot->text_hash, MAIL_HASH_BYTES);
    approved.approved_utc = (int64_t)MAIL_ACTOR_REFUSAL_BASE_SECONDS;
    approved.revision = slot->revision;
    approved.person = 7U;
    approved.disclosure = slot->disclosure;
    return mail_actor_bench_step(&mail_actor_refusal_bench, MAIL_REPLY_APPROVED, &approved, sizeof approved);
}

static void t_mail_actor_refuses_not_found_reply_ready(ctest_t *test) {
    mail_reply_ready ready;
    CHECK(test, mail_actor_bench_open(&mail_actor_refusal_bench));
    memset(&ready, 0, sizeof ready);
    memset(ready.reply_id, 0x11, MAIL_ID_BYTES);
    memset(ready.thread_id, 0x22, MAIL_ID_BYTES);
    memset(ready.recipient_mark_hash, 0x33, MAIL_HASH_BYTES);
    memset(ready.text_hash, 0x44, MAIL_HASH_BYTES);
    ready.revision = 1U;
    ready.text_bytes = 30U;
    ready.approved_by = 7U;
    ready.channel = 1U;
    CHECK(test, mail_actor_bench_step(&mail_actor_refusal_bench, MAIL_REPLY_READY, &ready, sizeof ready));
    mail_actor_refusal_check_refused(test, 1U, false);
    CHECK_EQ_U64(test, mail_actor_refusal_bench.actor.book.flight_count, 0);
}

static void t_mail_actor_refuses_not_approved_reply_ready(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t reply_id[MAIL_ID_BYTES];
    uint8_t text_hash[MAIL_HASH_BYTES];
    mail_actor_bench_draft spec = {.thread_id = thread_id, .text_bytes = 30U,
                                   .author_kind = MAIL_AUTHOR_PERSON, .tag = 0x12U};
    mail_reply_ready ready;
    CHECK(test, mail_actor_bench_open(&mail_actor_refusal_bench));
    CHECK(test, mail_actor_refusal_seed_telegram(0x12U, "chat-fixture-12", thread_id));
    CHECK(test, mail_actor_bench_draft_only(&mail_actor_refusal_bench, &spec, reply_id, text_hash));
    CHECK(test, mail_actor_refusal_ready_from_slot(reply_id, MAIL_ACTOR_REFUSAL_BASE_SECONDS, &ready));
    ready.approved_by = 7U;
    CHECK(test, mail_actor_bench_step(&mail_actor_refusal_bench, MAIL_REPLY_READY, &ready, sizeof ready));
    mail_actor_refusal_check_refused(test, 2U, false);
    CHECK_EQ_U64(test, mail_replies_find(&mail_actor_refusal_bench.replies.book, reply_id)->state, 1);
}

static void t_mail_actor_refuses_hash_mismatch_reply_ready(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_ready ready;
    CHECK(test, mail_actor_bench_open(&mail_actor_refusal_bench));
    CHECK(test, mail_actor_bench_seed_thread(&mail_actor_refusal_bench, 7U, 0x15U, thread_id));
    CHECK(test, mail_actor_refusal_draft_person(thread_id, 0x16U, 30U, reply_id));
    CHECK_EQ_U64(test, mail_replies_find(&mail_actor_refusal_bench.replies.book, reply_id)->state, 2);
    CHECK(test, mail_actor_refusal_ready_from_slot(reply_id, MAIL_ACTOR_REFUSAL_BASE_SECONDS, &ready));
    ready.reserved[0] = 1U;
    CHECK(test, !mail_actor_bench_step(&mail_actor_refusal_bench, MAIL_REPLY_READY, &ready, sizeof ready));
    CHECK_EQ_U64(test, mail_replies_find(&mail_actor_refusal_bench.replies.book, reply_id)->state, 2);
    ready.reserved[0] = 0U;
    ready.revision = 2U;
    CHECK(test, mail_actor_bench_step(&mail_actor_refusal_bench, MAIL_REPLY_READY, &ready, sizeof ready));
    mail_actor_refusal_check_refused(test, 3U, false);
    CHECK_EQ_U64(test, mail_actor_bench_count_kind(&mail_actor_refusal_bench, MAIL_REPLY_UNSUPPORTED), 0);
}

static void t_mail_actor_refuses_disclosure_mismatch_reply_ready(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_ready ready;
    CHECK(test, mail_actor_bench_open(&mail_actor_refusal_bench));
    CHECK(test, mail_actor_bench_seed_thread(&mail_actor_refusal_bench, 7U, 0x18U, thread_id));
    CHECK(test, mail_actor_refusal_draft_model(thread_id, 0x19U, reply_id));
    CHECK_EQ_U64(test, mail_replies_find(&mail_actor_refusal_bench.replies.book, reply_id)->state, 2);
    CHECK(test, mail_actor_refusal_ready_from_slot(reply_id, MAIL_ACTOR_REFUSAL_BASE_SECONDS, &ready));
    CHECK_EQ_U64(test, ready.disclosure, 1);
    ready.disclosure = 0U;
    CHECK(test, mail_actor_bench_step(&mail_actor_refusal_bench, MAIL_REPLY_READY, &ready, sizeof ready));
    mail_actor_refusal_check_refused(test, 6U, false);
    CHECK_EQ_U64(test, mail_actor_bench_count_kind(&mail_actor_refusal_bench, MAIL_REPLY_UNSUPPORTED), 0);
    CHECK_EQ_U64(test, mail_replies_find(&mail_actor_refusal_bench.replies.book, reply_id)->state, 2);
}

static void t_mail_actor_refuses_no_recipient_mark_mismatch(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t reply_id[MAIL_ID_BYTES];
    uint8_t blob_hash[MAIL_HASH_BYTES];
    uint32_t blob_bytes = 0U;
    mail_recipient_blob recipient;
    CHECK(test, mail_actor_bench_open(&mail_actor_refusal_bench));
    CHECK(test, mail_actor_bench_seed_thread(&mail_actor_refusal_bench, 1U, 0x1bU, thread_id));
    CHECK(test, mail_actor_bench_put_blob(&mail_actor_refusal_bench, "chat-fixture-1b", blob_hash, &blob_bytes));
    memset(&recipient, 0, sizeof recipient);
    memset(recipient.thread_key_hash, 0x5b, MAIL_HASH_BYTES);
    memset(recipient.recipient_mark_hash, 0x5a, MAIL_HASH_BYTES);
    memcpy(recipient.blob_hash, blob_hash, MAIL_HASH_BYTES);
    recipient.blob_bytes = blob_bytes;
    recipient.channel = 1U;
    CHECK(test, mail_actor_bench_step(&mail_actor_refusal_bench, MAIL_RECIPIENT_BLOB,
                                      &recipient, sizeof recipient));
    CHECK(test, mail_actor_refusal_draft_person(thread_id, 0x1cU, 30U, reply_id));
    mail_actor_refusal_check_refused(test, 7U, true);
    CHECK_EQ_U64(test, mail_actor_refusal_bench.actor.book.flight_count, 0);
    CHECK_EQ_U64(test, mail_replies_find(&mail_actor_refusal_bench.replies.book, reply_id)->state, 5);
}

static void t_mail_actor_refuses_bad_length_empty_text(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t reply_id[MAIL_ID_BYTES];
    CHECK(test, mail_actor_bench_open(&mail_actor_refusal_bench));
    CHECK(test, mail_actor_refusal_seed_telegram(0x1dU, "chat-fixture-1d", thread_id));
    CHECK(test, mail_actor_refusal_draft_person(thread_id, 0x1eU, 0U, reply_id));
    mail_actor_refusal_check_refused(test, 8U, true);
    CHECK_EQ_U64(test, mail_actor_refusal_bench.actor.book.flight_count, 0);
    CHECK_EQ_U64(test, mail_replies_find(&mail_actor_refusal_bench.replies.book, reply_id)->state, 5);
}

static void t_mail_actor_refuses_bad_length_recipient_for_channel(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t reply_id[MAIL_ID_BYTES];
    uint8_t blob_hash[MAIL_HASH_BYTES];
    uint32_t blob_bytes = 0U;
    mail_recipient_blob recipient;
    CHECK(test, mail_actor_bench_open(&mail_actor_refusal_bench));
    CHECK(test, mail_actor_bench_seed_thread(&mail_actor_refusal_bench, 1U, 0x20U, thread_id));
    CHECK(test, mail_actor_bench_put_blob(&mail_actor_refusal_bench, "chat-fixture-over-twenty",
                                          blob_hash, &blob_bytes));
    CHECK_EQ_U64(test, blob_bytes, 24);
    memset(&recipient, 0, sizeof recipient);
    memset(recipient.thread_key_hash, 0x60, MAIL_HASH_BYTES);
    memset(recipient.recipient_mark_hash, 0xb0, MAIL_HASH_BYTES);
    memcpy(recipient.blob_hash, blob_hash, MAIL_HASH_BYTES);
    recipient.blob_bytes = blob_bytes;
    recipient.channel = 1U;
    CHECK(test, mail_actor_bench_step(&mail_actor_refusal_bench, MAIL_RECIPIENT_BLOB_LONG,
                                      &recipient, sizeof recipient));
    CHECK(test, mail_actor_refusal_draft_person(thread_id, 0x21U, 30U, reply_id));
    mail_actor_refusal_check_refused(test, 8U, true);
    CHECK_EQ_U64(test, mail_actor_refusal_bench.actor.book.flight_count, 0);
    CHECK_EQ_U64(test, mail_replies_find(&mail_actor_refusal_bench.replies.book, reply_id)->state, 5);
}

static void t_mail_actor_refuses_in_flight_existing_thread_flight(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t reply_id[MAIL_ID_BYTES];
    CHECK(test, mail_actor_bench_open(&mail_actor_refusal_bench));
    CHECK(test, mail_actor_refusal_seed_telegram(0x24U, "chat-fixture-24", thread_id));
    CHECK(test, mail_actor_refusal_store_flight(0x25U, 1U, thread_id));
    CHECK(test, mail_actor_refusal_draft_person(thread_id, 0x26U, 30U, reply_id));
    mail_actor_refusal_check_refused(test, 9U, false);
    CHECK_EQ_U64(test, mail_actor_refusal_bench.actor.book.flight_count, 1);
    CHECK(test, mail_actor_flight_for_thread(&mail_actor_refusal_bench.actor.book, thread_id) != NULL);
}

static void t_mail_actor_refuses_in_flight_sixteen_flights_cap(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t reply_id[MAIL_ID_BYTES];
    CHECK(test, mail_actor_bench_open(&mail_actor_refusal_bench));
    CHECK(test, mail_actor_refusal_fill_flights());
    CHECK_EQ_U64(test, mail_actor_refusal_bench.actor.book.flight_count, 16);
    CHECK(test, mail_actor_refusal_seed_telegram(0x30U, "chat-fixture-30", thread_id));
    CHECK(test, mail_actor_refusal_draft_person(thread_id, 0x31U, 30U, reply_id));
    mail_actor_refusal_check_refused(test, 9U, true);
    CHECK_EQ_U64(test, mail_actor_refusal_bench.actor.book.flight_count, 16);
    CHECK_EQ_U64(test, mail_replies_find(&mail_actor_refusal_bench.replies.book, reply_id)->state, 5);
}

static void t_mail_actor_refuses_in_flight_send_sequence_exhausted(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t reply_id[MAIL_ID_BYTES];
    uint8_t dummy_thread[MAIL_ID_BYTES];
    memset(dummy_thread, 0x55, MAIL_ID_BYTES);
    CHECK(test, mail_actor_bench_open(&mail_actor_refusal_bench));
    CHECK(test, mail_actor_refusal_store_flight(0x41U, UINT64_MAX, dummy_thread));
    CHECK(test, mail_actor_refusal_seed_telegram(0x42U, "chat-fixture-42", thread_id));
    CHECK(test, mail_actor_refusal_draft_person(thread_id, 0x43U, 30U, reply_id));
    mail_actor_refusal_check_refused(test, 9U, true);
    CHECK_EQ_U64(test, mail_actor_refusal_bench.actor.book.flight_count, 1);
    CHECK_EQ_U64(test, mail_replies_find(&mail_actor_refusal_bench.replies.book, reply_id)->state, 5);
}

static void t_mail_actor_refuses_swept_reply_ready(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_message_removed removed;
    mail_reply_ready ready;
    CHECK(test, mail_actor_bench_open(&mail_actor_refusal_bench));
    CHECK(test, mail_actor_bench_seed_thread(&mail_actor_refusal_bench, 7U, 0x50U, thread_id));
    CHECK(test, mail_actor_refusal_draft_person(thread_id, 0x51U, 30U, reply_id));
    memset(&removed, 0, sizeof removed);
    memcpy(removed.message_id, reply_id, MAIL_ID_BYTES);
    memset(removed.blob_hash, 0x5b, MAIL_HASH_BYTES);
    removed.removed_utc = (int64_t)MAIL_ACTOR_REFUSAL_BASE_SECONDS;
    removed.channel = 7U;
    removed.reason = 1U;
    CHECK(test, mail_actor_bench_step(&mail_actor_refusal_bench, MAIL_MESSAGE_REMOVED,
                                      &removed, sizeof removed));
    CHECK_EQ_U64(test, mail_replies_find(&mail_actor_refusal_bench.replies.book, reply_id)->swept, 1);
    CHECK(test, mail_actor_refusal_ready_from_slot(reply_id, MAIL_ACTOR_REFUSAL_BASE_SECONDS, &ready));
    CHECK(test, mail_actor_bench_step(&mail_actor_refusal_bench, MAIL_REPLY_READY, &ready, sizeof ready));
    mail_actor_refusal_check_refused(test, 11U, false);
    CHECK_EQ_U64(test, mail_actor_bench_count_kind(&mail_actor_refusal_bench, MAIL_REPLY_UNSUPPORTED), 0);
}

static void t_mail_actor_refuses_window_closed_at_reply_ready(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t reply_id[MAIL_ID_BYTES];
    uint8_t text_hash[MAIL_HASH_BYTES];
    int64_t closes_utc = (int64_t)MAIL_ACTOR_REFUSAL_BASE_SECONDS + MAIL_ACTOR_REFUSAL_WINDOW_DELAY;
    mail_actor_bench_draft spec = {.thread_id = thread_id, .text_bytes = 30U,
                                   .author_kind = MAIL_AUTHOR_PERSON, .tag = 0x61U};
    mail_reply_ready ready;
    mail_reply_failed failed;
    CHECK(test, mail_actor_bench_open(&mail_actor_refusal_bench));
    CHECK(test, mail_actor_bench_seed_thread(&mail_actor_refusal_bench, 3U, 0x60U, thread_id));
    CHECK(test, mail_actor_refusal_set_window(3U, 0x60U, closes_utc));
    CHECK(test, mail_actor_bench_draft_only(&mail_actor_refusal_bench, &spec, reply_id, text_hash));
    CHECK(test, mail_actor_refusal_approve_fact(reply_id));
    CHECK_EQ_U64(test, mail_replies_find(&mail_actor_refusal_bench.replies.book, reply_id)->state, 2);
    mail_actor_refusal_bench.time_us = (closes_utc + 1) * 1000000LL;
    CHECK(test, mail_actor_refusal_ready_from_slot(reply_id, closes_utc + 1, &ready));
    CHECK(test, mail_actor_bench_step(&mail_actor_refusal_bench, MAIL_REPLY_READY, &ready, sizeof ready));
    CHECK_EQ_U64(test, mail_actor_bench_count_kind(&mail_actor_refusal_bench,
                                                  MAIL_REPLY_FAILED_WINDOW_CLOSED), 1);
    CHECK(test, mail_actor_bench_find_kind(&mail_actor_refusal_bench, MAIL_REPLY_FAILED_WINDOW_CLOSED,
                                           &failed, sizeof failed));
    CHECK_EQ_U64(test, failed.reason, 6);
    CHECK_EQ_I64(test, failed.failed_utc, closes_utc + 1);
    CHECK_EQ_U64(test, mail_actor_bench_count_kind(&mail_actor_refusal_bench, MAIL_SEND_REFUSED), 0);
    CHECK_EQ_U64(test, mail_actor_bench_count_kind(&mail_actor_refusal_bench, MAIL_SEND_WANTED_PAGE), 0);
    CHECK_EQ_U64(test, mail_replies_find(&mail_actor_refusal_bench.replies.book, reply_id)->state, 5);
}

static void t_mail_actor_refuses_window_closed_send_ended(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t reply_id[MAIL_ID_BYTES];
    int64_t closes_utc = (int64_t)MAIL_ACTOR_REFUSAL_BASE_SECONDS + MAIL_ACTOR_REFUSAL_WINDOW_DELAY;
    mail_send_ended ended;
    mail_reply_failed failed;
    CHECK(test, mail_actor_bench_open(&mail_actor_refusal_bench));
    CHECK(test, mail_actor_refusal_seed_page_window(0x2aU, closes_utc, thread_id));
    CHECK(test, mail_actor_refusal_draft_person(thread_id, 0x2bU, 30U, reply_id));
    CHECK_EQ_U64(test, mail_replies_find(&mail_actor_refusal_bench.replies.book, reply_id)->state, 3);
    CHECK(test, mail_actor_flight_for_thread(&mail_actor_refusal_bench.actor.book, thread_id) != NULL);
    mail_actor_refusal_bench.time_us = (closes_utc + 1) * 1000000LL;
    memset(&ended, 0, sizeof ended);
    memcpy(ended.reply_id, reply_id, MAIL_ID_BYTES);
    ended.ended_utc = closes_utc + 1;
    ended.http_status = 0U;
    ended.outcome = MAIL_SEND_OUTCOME_FAILED;
    ended.reason = MAIL_REPLY_FAIL_NOT_SENT;
    CHECK(test, mail_actor_bench_step(&mail_actor_refusal_bench, MAIL_SEND_ENDED, &ended, sizeof ended));
    CHECK_EQ_U64(test, mail_actor_bench_count_kind(&mail_actor_refusal_bench,
                                                  MAIL_REPLY_FAILED_WINDOW_CLOSED), 1);
    CHECK(test, mail_actor_bench_find_kind(&mail_actor_refusal_bench, MAIL_REPLY_FAILED_WINDOW_CLOSED,
                                           &failed, sizeof failed));
    CHECK_EQ_U64(test, failed.reason, 6);
    CHECK_EQ_I64(test, failed.failed_utc, closes_utc + 1);
    CHECK_EQ_U64(test, mail_actor_bench_count_kind(&mail_actor_refusal_bench, MAIL_REPLY_FAILED), 0);
    CHECK_EQ_U64(test, mail_replies_find(&mail_actor_refusal_bench.replies.book, reply_id)->state, 5);
    CHECK(test, mail_actor_flight_for_thread(&mail_actor_refusal_bench.actor.book, thread_id) == NULL);
}

static void t_mail_actor_files_send_ended_failure_reason(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_send_ended ended;
    mail_reply_failed failed;
    CHECK(test, mail_actor_bench_open(&mail_actor_refusal_bench));
    CHECK(test, mail_actor_refusal_seed_telegram(0x80U, "chat-fixture-80", thread_id));
    CHECK(test, mail_actor_refusal_draft_person(thread_id, 0x81U, 30U, reply_id));
    memset(&ended, 0, sizeof ended);
    memcpy(ended.reply_id, reply_id, MAIL_ID_BYTES);
    ended.ended_utc = (int64_t)MAIL_ACTOR_REFUSAL_BASE_SECONDS + 5;
    ended.http_status = 503U;
    ended.outcome = MAIL_SEND_OUTCOME_FAILED;
    ended.reason = MAIL_REPLY_FAIL_REFUSED;
    CHECK(test, mail_actor_bench_step(&mail_actor_refusal_bench, MAIL_SEND_ENDED, &ended, sizeof ended));
    CHECK_EQ_U64(test, mail_actor_bench_count_kind(&mail_actor_refusal_bench, MAIL_REPLY_FAILED), 1);
    CHECK(test, mail_actor_bench_find_kind(&mail_actor_refusal_bench, MAIL_REPLY_FAILED,
                                           &failed, sizeof failed));
    CHECK_EQ_U64(test, failed.reason, 1);
    CHECK_EQ_I64(test, failed.failed_utc, ended.ended_utc);
    CHECK_EQ_U64(test, mail_actor_bench_count_kind(&mail_actor_refusal_bench, MAIL_REPLY_FAILED_TOO_LONG), 0);
    CHECK_EQ_U64(test, mail_replies_find(&mail_actor_refusal_bench.replies.book, reply_id)->state, 5);
    CHECK(test, mail_actor_flight_for_thread(&mail_actor_refusal_bench.actor.book, thread_id) == NULL);
}

static void t_mail_actor_marks_send_ended_bad_unknown(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_send_ended ended;
    mail_reply_unknown unknown;
    CHECK(test, mail_actor_bench_open(&mail_actor_refusal_bench));
    CHECK(test, mail_actor_refusal_seed_telegram(0x2cU, "chat-fixture-2c", thread_id));
    CHECK(test, mail_actor_refusal_draft_person(thread_id, 0x2dU, 30U, reply_id));
    memset(&ended, 0, sizeof ended);
    memcpy(ended.reply_id, reply_id, MAIL_ID_BYTES);
    ended.ended_utc = (int64_t)MAIL_ACTOR_REFUSAL_BASE_SECONDS + 5;
    ended.http_status = 0U;
    ended.outcome = MAIL_SEND_OUTCOME_SENT;
    ended.reason = 0U;
    CHECK(test, mail_actor_bench_step(&mail_actor_refusal_bench, MAIL_SEND_ENDED, &ended, sizeof ended));
    CHECK_EQ_U64(test, mail_actor_bench_count_kind(&mail_actor_refusal_bench, MAIL_REPLY_UNKNOWN), 1);
    CHECK(test, mail_actor_bench_find_kind(&mail_actor_refusal_bench, MAIL_REPLY_UNKNOWN,
                                           &unknown, sizeof unknown));
    CHECK_EQ_U64(test, unknown.reason, 4);
    CHECK_EQ_I64(test, unknown.unknown_utc, ended.ended_utc);
    CHECK_EQ_U64(test, mail_actor_bench_count_kind(&mail_actor_refusal_bench, MAIL_REPLY_SENT), 0);
    CHECK_EQ_U64(test, mail_actor_bench_count_kind(&mail_actor_refusal_bench, MAIL_REPLY_FAILED), 0);
    CHECK_EQ_U64(test, mail_replies_find(&mail_actor_refusal_bench.replies.book, reply_id)->state, 6);
    CHECK(test, mail_actor_flight_for_thread(&mail_actor_refusal_bench.actor.book, thread_id) == NULL);
}

static void t_mail_actor_reason_text_unknown_refusal_code(ctest_t *test) {
    CHECK_EQ_STR(test, mail_actor_reason_text(0U), "ok");
    CHECK_EQ_STR(test, mail_actor_reason_text(10U),
                 "Outbound replies are not supported on this channel.");
    CHECK_EQ_STR(test, mail_actor_reason_text(11U), "Reply text has been swept by retention.");
    CHECK_EQ_STR(test, mail_actor_reason_text(12U), "Unknown send refusal reason.");
    CHECK_EQ_STR(test, mail_actor_reason_text(255U), "Unknown send refusal reason.");
    CHECK_EQ_STR(test, mail_actor_unsupported_text(),
                 "Outbound replies are not supported on this channel.");
}

CTEST_SUITE("mail_actor_refusals",
            {"refuses_not_found_reply_ready", t_mail_actor_refuses_not_found_reply_ready},
            {"refuses_not_approved_reply_ready", t_mail_actor_refuses_not_approved_reply_ready},
            {"refuses_hash_mismatch_reply_ready", t_mail_actor_refuses_hash_mismatch_reply_ready},
            {"refuses_disclosure_mismatch_reply_ready",
             t_mail_actor_refuses_disclosure_mismatch_reply_ready},
            {"refuses_no_recipient_mark_mismatch", t_mail_actor_refuses_no_recipient_mark_mismatch},
            {"refuses_bad_length_empty_text", t_mail_actor_refuses_bad_length_empty_text},
            {"refuses_bad_length_recipient_for_channel",
             t_mail_actor_refuses_bad_length_recipient_for_channel},
            {"refuses_in_flight_existing_thread_flight",
             t_mail_actor_refuses_in_flight_existing_thread_flight},
            {"refuses_in_flight_sixteen_flights_cap",
             t_mail_actor_refuses_in_flight_sixteen_flights_cap},
            {"refuses_in_flight_send_sequence_exhausted",
             t_mail_actor_refuses_in_flight_send_sequence_exhausted},
            {"refuses_swept_reply_ready", t_mail_actor_refuses_swept_reply_ready},
            {"refuses_window_closed_at_reply_ready",
             t_mail_actor_refuses_window_closed_at_reply_ready},
            {"refuses_window_closed_send_ended", t_mail_actor_refuses_window_closed_send_ended},
            {"files_send_ended_failure_reason", t_mail_actor_files_send_ended_failure_reason},
            {"marks_send_ended_bad_unknown", t_mail_actor_marks_send_ended_bad_unknown},
            {"reason_text_unknown_refusal_code", t_mail_actor_reason_text_unknown_refusal_code})
