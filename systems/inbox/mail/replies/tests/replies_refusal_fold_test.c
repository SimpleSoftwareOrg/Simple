#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/mail/replies/tests/replies_bench.h"

static mail_replies_book replies_refusal_fold_snapshot;

static void replies_refusal_fold_save(void) {
    memcpy(&replies_refusal_fold_snapshot, replies_bench_book(), sizeof replies_refusal_fold_snapshot);
}

static void replies_refusal_fold_check_ignored(ctest_t *test, uint16_t kind, const void *payload, uint32_t length) {
    uint32_t before = replies_bench_outputs();
    replies_refusal_fold_save();
    CHECK(test, replies_bench_fold_stored(kind, payload, length));
    CHECK_EQ_U64(test, replies_bench_outputs(), before);
    CHECK_EQ_MEM(test, &replies_refusal_fold_snapshot, sizeof replies_refusal_fold_snapshot,
                 replies_bench_book(), sizeof replies_refusal_fold_snapshot);
}

static void replies_refusal_fold_check_layout(ctest_t *test, uint16_t kind, const void *payload, uint32_t length) {
    uint32_t before = replies_bench_outputs();
    replies_refusal_fold_save();
    CHECK(test, !replies_bench_fold_stored(kind, payload, length));
    CHECK_EQ_U64(test, replies_bench_outputs(), before);
    CHECK_EQ_MEM(test, &replies_refusal_fold_snapshot, sizeof replies_refusal_fold_snapshot,
                 replies_bench_book(), sizeof replies_refusal_fold_snapshot);
}

static mail_thread_opened replies_refusal_fold_make_opened(uint32_t thread_num) {
    mail_thread_opened opened;
    memset(&opened, 0, sizeof opened);
    replies_bench_id(opened.thread_id, 0x7A, thread_num);
    opened.opened_utc = replies_bench_now_sec();
    opened.channel = 1;
    return opened;
}

static mail_message_received replies_refusal_fold_make_received(uint32_t thread_num, uint32_t msg_num) {
    mail_message_received received;
    memset(&received, 0, sizeof received);
    replies_bench_id(received.message_id, 0x3C, msg_num);
    replies_bench_id(received.thread_id, 0x7A, thread_num);
    replies_bench_hash(received.text_hash, 0xB0, msg_num);
    replies_bench_hash(received.sender_hash, 0x5E, thread_num);
    received.received_utc = replies_bench_now_sec();
    received.text_bytes = 64;
    received.channel = 1;
    return received;
}

static bool replies_refusal_fold_seed_reply(uint8_t out_id[16]) {
    mail_reply_draft draft;
    memset(&draft, 0, sizeof draft);
    replies_bench_id(draft.thread_id, 0x7A, 1);
    replies_bench_hash(draft.text_hash, 0xD8, 1);
    replies_bench_id(draft.nonce, 0xAB, 1);
    draft.text_bytes = 64;
    draft.author_kind = MAIL_AUTHOR_PERSON;
    draft.person = 5;
    if (!replies_bench_open()) return false;
    if (!replies_bench_seed_inbound(1, 1, 1, 1)) return false;
    if (!mail_replies_derive_id(draft.thread_id, draft.nonce, out_id)) return false;
    return replies_bench_draft(&draft);
}

static mail_message_removed replies_refusal_fold_make_removed(const uint8_t message_id[16]) {
    mail_message_removed removed;
    memset(&removed, 0, sizeof removed);
    memcpy(removed.message_id, message_id, MAIL_ID_BYTES);
    removed.removed_utc = replies_bench_now_sec();
    removed.channel = 1;
    removed.reason = MAIL_REMOVE_OPEN_RETENTION;
    return removed;
}

static void t_replies_refusal_thread_opened_wrong_channel_ignored(ctest_t *test) {
    mail_thread_opened opened = replies_refusal_fold_make_opened(1);
    opened.channel = 0;
    CHECK(test, replies_bench_open());
    replies_refusal_fold_check_ignored(test, MAIL_THREAD_OPENED, &opened, sizeof opened);
}

static void t_replies_refusal_thread_opened_zero_id_ignored(ctest_t *test) {
    mail_thread_opened opened = replies_refusal_fold_make_opened(1);
    memset(opened.thread_id, 0, sizeof opened.thread_id);
    CHECK(test, replies_bench_open());
    replies_refusal_fold_check_ignored(test, MAIL_THREAD_OPENED, &opened, sizeof opened);
}

static void t_replies_refusal_thread_opened_reserved_nonzero_refused_by_layout(ctest_t *test) {
    mail_thread_opened opened = replies_refusal_fold_make_opened(1);
    opened.reserved[0] = 1;
    CHECK(test, replies_bench_open());
    replies_refusal_fold_check_layout(test, MAIL_THREAD_OPENED, &opened, sizeof opened);
}

static void t_replies_refusal_message_received_wrong_channel_ignored(ctest_t *test) {
    mail_message_received received = replies_refusal_fold_make_received(1, 1);
    received.channel = 0;
    CHECK(test, replies_bench_open());
    replies_refusal_fold_check_ignored(test, MAIL_MESSAGE_RECEIVED, &received, sizeof received);
}

static void t_replies_refusal_message_received_text_bytes_above_max_ignored(ctest_t *test) {
    mail_message_received received = replies_refusal_fold_make_received(1, 1);
    received.text_bytes = 1048577;
    CHECK(test, replies_bench_open());
    replies_refusal_fold_check_ignored(test, MAIL_MESSAGE_RECEIVED, &received, sizeof received);
}

static void t_replies_refusal_message_received_zero_thread_id_ignored(ctest_t *test) {
    mail_message_received received = replies_refusal_fold_make_received(1, 1);
    memset(received.thread_id, 0, sizeof received.thread_id);
    CHECK(test, replies_bench_open());
    replies_refusal_fold_check_ignored(test, MAIL_MESSAGE_RECEIVED, &received, sizeof received);
}

static void t_replies_refusal_message_received_zero_message_id_ignored(ctest_t *test) {
    mail_message_received received = replies_refusal_fold_make_received(1, 1);
    memset(received.message_id, 0, sizeof received.message_id);
    CHECK(test, replies_bench_open());
    replies_refusal_fold_check_ignored(test, MAIL_MESSAGE_RECEIVED, &received, sizeof received);
}

static void t_replies_refusal_message_received_zero_sender_hash_ignored(ctest_t *test) {
    mail_message_received received = replies_refusal_fold_make_received(1, 1);
    memset(received.sender_hash, 0, sizeof received.sender_hash);
    CHECK(test, replies_bench_open());
    replies_refusal_fold_check_ignored(test, MAIL_MESSAGE_RECEIVED, &received, sizeof received);
}

static void t_replies_refusal_message_received_reserved_nonzero_refused_by_layout(ctest_t *test) {
    mail_message_received received = replies_refusal_fold_make_received(1, 1);
    received.reserved[0] = 1;
    CHECK(test, replies_bench_open());
    replies_refusal_fold_check_layout(test, MAIL_MESSAGE_RECEIVED, &received, sizeof received);
}

static void t_replies_refusal_message_received_channel_mismatch_ignored(ctest_t *test) {
    mail_message_received received = replies_refusal_fold_make_received(1, 2);
    received.channel = 2;
    CHECK(test, replies_bench_open());
    CHECK(test, replies_bench_seed_inbound(1, 1, 1, 1));
    replies_refusal_fold_check_ignored(test, MAIL_MESSAGE_RECEIVED, &received, sizeof received);
}

static bool replies_refusal_fold_preset_full_threads(void) {
    replies_refusal_fold_save();
    memset(&replies_refusal_fold_snapshot, 0, sizeof replies_refusal_fold_snapshot);
    for (uint32_t index = 0; index < MAIL_REPLIES_THREADS_CAP; index++) {
        mail_reply_thread_slot *thread = &replies_refusal_fold_snapshot.threads[index];
        mail_reply_slot *reply = &replies_refusal_fold_snapshot.replies[index];
        thread->used = 1U;
        thread->channel = 1U;
        thread->mark_set = 1U;
        thread->has_inbound = 1U;
        replies_bench_id(thread->thread_id, 0x7A, index + 1U);
        reply->state = MAIL_REPLY_STATE_DRAFTED;
        replies_bench_id(reply->reply_id, 0xCC, index + 1U);
        memcpy(reply->thread_id, thread->thread_id, MAIL_ID_BYTES);
    }
    replies_refusal_fold_snapshot.reply_count = MAIL_REPLIES_CAP;
    replies_refusal_fold_snapshot.open_count = MAIL_REPLIES_CAP;
    replies_refusal_fold_snapshot.thread_count = MAIL_REPLIES_THREADS_CAP;
    return evtest_kit_preset(replies_bench_kit(), "mail.replies", &replies_refusal_fold_snapshot,
                             sizeof replies_refusal_fold_snapshot) == EVTEST_OK;
}

static void t_replies_refusal_message_received_threads_full_ignored(ctest_t *test) {
    mail_message_received received = replies_refusal_fold_make_received(999, 999);
    CHECK(test, replies_bench_open());
    CHECK(test, replies_refusal_fold_preset_full_threads());
    CHECK(test, replies_bench_fold_stored(MAIL_MESSAGE_RECEIVED, &received, sizeof received));
    CHECK_EQ_MEM(test, &replies_refusal_fold_snapshot, sizeof replies_refusal_fold_snapshot,
                 replies_bench_book(), sizeof replies_refusal_fold_snapshot);
}

static void t_replies_refusal_message_answered_wrong_channel_ignored(ctest_t *test) {
    mail_state_changed answered;
    memset(&answered, 0, sizeof answered);
    replies_bench_id(answered.message_id, 0x3C, 1);
    answered.changed_utc = replies_bench_now_sec();
    answered.person = 3;
    answered.channel = 0;
    CHECK(test, replies_bench_open());
    CHECK(test, replies_bench_seed_inbound(1, 1, 1, 1));
    replies_refusal_fold_check_ignored(test, MAIL_MESSAGE_ANSWERED, &answered, sizeof answered);
}

static void t_replies_refusal_message_dropped_wrong_channel_ignored(ctest_t *test) {
    mail_state_changed dropped;
    memset(&dropped, 0, sizeof dropped);
    replies_bench_id(dropped.message_id, 0x3C, 1);
    dropped.changed_utc = replies_bench_now_sec();
    dropped.person = 3;
    dropped.channel = 0;
    CHECK(test, replies_bench_open());
    CHECK(test, replies_bench_seed_inbound(1, 1, 1, 1));
    replies_refusal_fold_check_ignored(test, MAIL_MESSAGE_DROPPED, &dropped, sizeof dropped);
}

static void t_replies_refusal_message_removed_wrong_channel_ignored(ctest_t *test) {
    uint8_t message_id[MAIL_ID_BYTES];
    mail_message_removed removed;
    uint8_t reply_id[MAIL_ID_BYTES];
    CHECK(test, replies_refusal_fold_seed_reply(reply_id));
    replies_bench_id(message_id, 0x3C, 1);
    removed = replies_refusal_fold_make_removed(message_id);
    removed.channel = 0;
    replies_refusal_fold_check_ignored(test, MAIL_MESSAGE_REMOVED, &removed, sizeof removed);
}

static void t_replies_refusal_message_removed_reason_zero_ignored(ctest_t *test) {
    uint8_t message_id[MAIL_ID_BYTES];
    mail_message_removed removed;
    uint8_t reply_id[MAIL_ID_BYTES];
    CHECK(test, replies_refusal_fold_seed_reply(reply_id));
    replies_bench_id(message_id, 0x3C, 1);
    removed = replies_refusal_fold_make_removed(message_id);
    removed.reason = 0;
    replies_refusal_fold_check_ignored(test, MAIL_MESSAGE_REMOVED, &removed, sizeof removed);
}

static void t_replies_refusal_message_removed_reason_above_max_ignored(ctest_t *test) {
    uint8_t message_id[MAIL_ID_BYTES];
    mail_message_removed removed;
    uint8_t reply_id[MAIL_ID_BYTES];
    CHECK(test, replies_refusal_fold_seed_reply(reply_id));
    replies_bench_id(message_id, 0x3C, 1);
    removed = replies_refusal_fold_make_removed(message_id);
    removed.reason = 3;
    replies_refusal_fold_check_ignored(test, MAIL_MESSAGE_REMOVED, &removed, sizeof removed);
}

static void t_replies_refusal_message_removed_reserved_nonzero_refused_by_layout(ctest_t *test) {
    uint8_t message_id[MAIL_ID_BYTES];
    mail_message_removed removed;
    uint8_t reply_id[MAIL_ID_BYTES];
    CHECK(test, replies_refusal_fold_seed_reply(reply_id));
    replies_bench_id(message_id, 0x3C, 1);
    removed = replies_refusal_fold_make_removed(message_id);
    removed.reserved[0] = 1;
    replies_refusal_fold_check_layout(test, MAIL_MESSAGE_REMOVED, &removed, sizeof removed);
}

CTEST_SUITE("replies_refusal_fold",
            {"thread_opened_wrong_channel_ignored", t_replies_refusal_thread_opened_wrong_channel_ignored},
            {"thread_opened_zero_id_ignored", t_replies_refusal_thread_opened_zero_id_ignored},
            {"thread_opened_reserved_nonzero_refused_by_layout",
             t_replies_refusal_thread_opened_reserved_nonzero_refused_by_layout},
            {"message_received_wrong_channel_ignored", t_replies_refusal_message_received_wrong_channel_ignored},
            {"message_received_text_bytes_above_max_ignored",
             t_replies_refusal_message_received_text_bytes_above_max_ignored},
            {"message_received_zero_thread_id_ignored",
             t_replies_refusal_message_received_zero_thread_id_ignored},
            {"message_received_zero_message_id_ignored",
             t_replies_refusal_message_received_zero_message_id_ignored},
            {"message_received_zero_sender_hash_ignored",
             t_replies_refusal_message_received_zero_sender_hash_ignored},
            {"message_received_reserved_nonzero_refused_by_layout",
             t_replies_refusal_message_received_reserved_nonzero_refused_by_layout},
            {"message_received_channel_mismatch_ignored",
             t_replies_refusal_message_received_channel_mismatch_ignored},
            {"message_received_threads_full_ignored", t_replies_refusal_message_received_threads_full_ignored},
            {"message_answered_wrong_channel_ignored", t_replies_refusal_message_answered_wrong_channel_ignored},
            {"message_dropped_wrong_channel_ignored", t_replies_refusal_message_dropped_wrong_channel_ignored},
            {"message_removed_wrong_channel_ignored", t_replies_refusal_message_removed_wrong_channel_ignored},
            {"message_removed_reason_zero_ignored", t_replies_refusal_message_removed_reason_zero_ignored},
            {"message_removed_reason_above_max_ignored",
             t_replies_refusal_message_removed_reason_above_max_ignored},
            {"message_removed_reserved_nonzero_refused_by_layout",
             t_replies_refusal_message_removed_reserved_nonzero_refused_by_layout})
