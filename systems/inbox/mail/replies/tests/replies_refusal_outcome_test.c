#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/mail/replies/tests/replies_bench.h"

static mail_replies_book replies_refusal_outcome_snapshot;

static void replies_refusal_outcome_save(void) {
    memcpy(&replies_refusal_outcome_snapshot, replies_bench_book(), sizeof replies_refusal_outcome_snapshot);
}

static void replies_refusal_outcome_check_ignored(ctest_t *test, uint16_t kind, const void *payload,
                                                  uint32_t length) {
    uint32_t before = replies_bench_outputs();
    replies_refusal_outcome_save();
    CHECK(test, replies_bench_fold_stored(kind, payload, length));
    CHECK_EQ_U64(test, replies_bench_outputs(), before);
    CHECK_EQ_MEM(test, &replies_refusal_outcome_snapshot, sizeof replies_refusal_outcome_snapshot,
                 replies_bench_book(), sizeof replies_refusal_outcome_snapshot);
}

static void replies_refusal_outcome_check_layout(ctest_t *test, uint16_t kind, const void *payload,
                                                 uint32_t length) {
    uint32_t before = replies_bench_outputs();
    replies_refusal_outcome_save();
    CHECK(test, !replies_bench_fold_stored(kind, payload, length));
    CHECK_EQ_U64(test, replies_bench_outputs(), before);
    CHECK_EQ_MEM(test, &replies_refusal_outcome_snapshot, sizeof replies_refusal_outcome_snapshot,
                 replies_bench_book(), sizeof replies_refusal_outcome_snapshot);
}

static bool replies_refusal_outcome_seed_draft(uint8_t out_id[16]) {
    mail_reply_draft draft;
    memset(&draft, 0, sizeof draft);
    replies_bench_id(draft.thread_id, 0x7A, 1);
    replies_bench_hash(draft.text_hash, 0xDF, 1);
    replies_bench_id(draft.nonce, 0xAF, 1);
    draft.text_bytes = 64;
    draft.author_kind = MAIL_AUTHOR_PERSON;
    draft.person = 5;
    if (!replies_bench_open()) return false;
    if (!replies_bench_seed_inbound(1, 1, 1, 1)) return false;
    if (!mail_replies_derive_id(draft.thread_id, draft.nonce, out_id)) return false;
    return replies_bench_draft(&draft);
}

static bool replies_refusal_outcome_fold_approved(const uint8_t reply_id[16]) {
    const mail_reply_slot *slot = mail_replies_find(replies_bench_book(), reply_id);
    mail_reply_approved approved;
    memset(&approved, 0, sizeof approved);
    if (slot == NULL) return false;
    memcpy(approved.reply_id, reply_id, MAIL_ID_BYTES);
    memcpy(approved.approved_hash, slot->text_hash, MAIL_HASH_BYTES);
    approved.approved_utc = replies_bench_now_sec();
    approved.revision = slot->revision;
    approved.person = 5;
    approved.disclosure = slot->disclosure;
    return replies_bench_fold_stored(MAIL_REPLY_APPROVED, &approved, sizeof approved);
}

static mail_reply_ready replies_refusal_outcome_make_ready(const uint8_t reply_id[16]) {
    const mail_reply_slot *slot = mail_replies_find(replies_bench_book(), reply_id);
    mail_reply_ready ready;
    memset(&ready, 0, sizeof ready);
    if (slot == NULL) return ready;
    memcpy(ready.reply_id, reply_id, MAIL_ID_BYTES);
    memcpy(ready.thread_id, slot->thread_id, MAIL_ID_BYTES);
    memcpy(ready.recipient_mark_hash, slot->recipient_mark_hash, MAIL_HASH_BYTES);
    memcpy(ready.text_hash, slot->text_hash, MAIL_HASH_BYTES);
    ready.ready_utc = replies_bench_now_sec();
    ready.revision = slot->revision;
    ready.text_bytes = slot->text_bytes;
    ready.approved_by = slot->approved_by;
    ready.channel = slot->channel;
    ready.disclosure = slot->disclosure;
    return ready;
}

static bool replies_refusal_outcome_fold_ready(const uint8_t reply_id[16]) {
    if (!replies_refusal_outcome_fold_approved(reply_id)) return false;
    mail_reply_ready ready = replies_refusal_outcome_make_ready(reply_id);
    return replies_bench_fold_stored(MAIL_REPLY_READY, &ready, sizeof ready);
}

static mail_reply_unsupported replies_refusal_outcome_make_unsupported(const uint8_t reply_id[16]) {
    mail_reply_unsupported unsupported;
    memset(&unsupported, 0, sizeof unsupported);
    memcpy(unsupported.reply_id, reply_id, MAIL_ID_BYTES);
    unsupported.detail_utc = replies_bench_now_sec();
    unsupported.channel = 1;
    return unsupported;
}

static mail_reply_sent replies_refusal_outcome_make_sent(const uint8_t reply_id[16]) {
    mail_reply_sent sent;
    memset(&sent, 0, sizeof sent);
    memcpy(sent.reply_id, reply_id, MAIL_ID_BYTES);
    replies_bench_hash(sent.far_id_hash, 0xF4, 1);
    sent.sent_utc = replies_bench_now_sec();
    return sent;
}

static void t_replies_refusal_unsupported_wrong_channel_ignored(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_unsupported unsupported;
    CHECK(test, replies_refusal_outcome_seed_draft(reply_id));
    CHECK(test, replies_refusal_outcome_fold_ready(reply_id));
    unsupported = replies_refusal_outcome_make_unsupported(reply_id);
    unsupported.channel = 0;
    replies_refusal_outcome_check_ignored(test, MAIL_REPLY_UNSUPPORTED, &unsupported, sizeof unsupported);
}

static void t_replies_refusal_unsupported_reserved_nonzero_refused_by_layout(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_unsupported unsupported;
    CHECK(test, replies_refusal_outcome_seed_draft(reply_id));
    CHECK(test, replies_refusal_outcome_fold_ready(reply_id));
    unsupported = replies_refusal_outcome_make_unsupported(reply_id);
    unsupported.reserved[0] = 1;
    replies_refusal_outcome_check_layout(test, MAIL_REPLY_UNSUPPORTED, &unsupported, sizeof unsupported);
}

static void t_replies_refusal_unsupported_not_found_ignored(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_unsupported unsupported;
    replies_bench_id(reply_id, 0xCE, 60);
    unsupported = replies_refusal_outcome_make_unsupported(reply_id);
    CHECK(test, replies_bench_open());
    replies_refusal_outcome_check_ignored(test, MAIL_REPLY_UNSUPPORTED, &unsupported, sizeof unsupported);
}

static void t_replies_refusal_unsupported_swept_ignored(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_unsupported unsupported;
    CHECK(test, replies_refusal_outcome_seed_draft(reply_id));
    CHECK(test, replies_refusal_outcome_fold_ready(reply_id));
    CHECK(test, replies_bench_fold_message_removed(1, reply_id, NULL, MAIL_REMOVE_OPEN_RETENTION));
    unsupported = replies_refusal_outcome_make_unsupported(reply_id);
    replies_refusal_outcome_check_ignored(test, MAIL_REPLY_UNSUPPORTED, &unsupported, sizeof unsupported);
}

static void t_replies_refusal_unsupported_not_ready_ignored(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_unsupported unsupported;
    CHECK(test, replies_refusal_outcome_seed_draft(reply_id));
    unsupported = replies_refusal_outcome_make_unsupported(reply_id);
    replies_refusal_outcome_check_ignored(test, MAIL_REPLY_UNSUPPORTED, &unsupported, sizeof unsupported);
}

static void t_replies_refusal_unsupported_channel_mismatch_ignored(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_unsupported unsupported;
    CHECK(test, replies_refusal_outcome_seed_draft(reply_id));
    CHECK(test, replies_refusal_outcome_fold_ready(reply_id));
    unsupported = replies_refusal_outcome_make_unsupported(reply_id);
    unsupported.channel = 2;
    replies_refusal_outcome_check_ignored(test, MAIL_REPLY_UNSUPPORTED, &unsupported, sizeof unsupported);
}

static void t_replies_refusal_sent_fold_not_found_ignored(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_sent sent;
    replies_bench_id(reply_id, 0xCE, 70);
    sent = replies_refusal_outcome_make_sent(reply_id);
    CHECK(test, replies_bench_open());
    replies_refusal_outcome_check_ignored(test, MAIL_REPLY_SENT, &sent, sizeof sent);
}

static void t_replies_refusal_sent_fold_not_ready_ignored(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_sent sent;
    CHECK(test, replies_refusal_outcome_seed_draft(reply_id));
    sent = replies_refusal_outcome_make_sent(reply_id);
    replies_refusal_outcome_check_ignored(test, MAIL_REPLY_SENT, &sent, sizeof sent);
}

static void t_replies_refusal_sent_fold_zero_far_hash_ignored(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_sent sent;
    CHECK(test, replies_refusal_outcome_seed_draft(reply_id));
    CHECK(test, replies_refusal_outcome_fold_ready(reply_id));
    sent = replies_refusal_outcome_make_sent(reply_id);
    memset(sent.far_id_hash, 0, sizeof sent.far_id_hash);
    replies_refusal_outcome_check_ignored(test, MAIL_REPLY_SENT, &sent, sizeof sent);
}

static void t_replies_refusal_sent_fold_reserved_nonzero_refused_by_layout(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_sent sent;
    CHECK(test, replies_refusal_outcome_seed_draft(reply_id));
    CHECK(test, replies_refusal_outcome_fold_ready(reply_id));
    sent = replies_refusal_outcome_make_sent(reply_id);
    sent.reserved[0] = 1;
    replies_refusal_outcome_check_layout(test, MAIL_REPLY_SENT, &sent, sizeof sent);
}

CTEST_SUITE("replies_refusal_outcome",
            {"unsupported_wrong_channel_ignored", t_replies_refusal_unsupported_wrong_channel_ignored},
            {"unsupported_reserved_nonzero_refused_by_layout", t_replies_refusal_unsupported_reserved_nonzero_refused_by_layout},
            {"unsupported_not_found_ignored", t_replies_refusal_unsupported_not_found_ignored},
            {"unsupported_swept_ignored", t_replies_refusal_unsupported_swept_ignored},
            {"unsupported_not_ready_ignored", t_replies_refusal_unsupported_not_ready_ignored},
            {"unsupported_channel_mismatch_ignored", t_replies_refusal_unsupported_channel_mismatch_ignored},
            {"sent_fold_not_found_ignored", t_replies_refusal_sent_fold_not_found_ignored},
            {"sent_fold_not_ready_ignored", t_replies_refusal_sent_fold_not_ready_ignored},
            {"sent_fold_zero_far_hash_ignored", t_replies_refusal_sent_fold_zero_far_hash_ignored},
            {"sent_fold_reserved_nonzero_refused_by_layout", t_replies_refusal_sent_fold_reserved_nonzero_refused_by_layout}
)
