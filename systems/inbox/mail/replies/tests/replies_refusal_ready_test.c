#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/mail/replies/tests/replies_bench.h"

static mail_replies_book replies_refusal_ready_snapshot;

static void replies_refusal_ready_save(void) {
    memcpy(&replies_refusal_ready_snapshot, replies_bench_book(), sizeof replies_refusal_ready_snapshot);
}

static void replies_refusal_ready_check_ignored(ctest_t *test, uint16_t kind, const void *payload, uint32_t length) {
    uint32_t before = replies_bench_outputs();
    replies_refusal_ready_save();
    CHECK(test, replies_bench_fold_stored(kind, payload, length));
    CHECK_EQ_U64(test, replies_bench_outputs(), before);
    CHECK_EQ_MEM(test, &replies_refusal_ready_snapshot, sizeof replies_refusal_ready_snapshot,
                 replies_bench_book(), sizeof replies_refusal_ready_snapshot);
}

static void replies_refusal_ready_check_layout(ctest_t *test, uint16_t kind, const void *payload, uint32_t length) {
    uint32_t before = replies_bench_outputs();
    replies_refusal_ready_save();
    CHECK(test, !replies_bench_fold_stored(kind, payload, length));
    CHECK_EQ_U64(test, replies_bench_outputs(), before);
    CHECK_EQ_MEM(test, &replies_refusal_ready_snapshot, sizeof replies_refusal_ready_snapshot,
                 replies_bench_book(), sizeof replies_refusal_ready_snapshot);
}

static bool replies_refusal_ready_open_seed(void) {
    return replies_bench_open() && replies_bench_seed_inbound(1, 1, 1, 1);
}

static bool replies_refusal_ready_draft(uint32_t nonce_num, uint8_t author_kind, uint8_t out_id[16]) {
    mail_reply_draft draft;
    memset(&draft, 0, sizeof draft);
    replies_bench_id(draft.thread_id, 0x7A, 1);
    replies_bench_hash(draft.text_hash, 0xDE, nonce_num);
    replies_bench_id(draft.nonce, 0xAE, nonce_num);
    draft.text_bytes = 64;
    draft.author_kind = author_kind;
    draft.person = author_kind == MAIL_AUTHOR_MODEL ? 0U : 5U;
    if (!mail_replies_derive_id(draft.thread_id, draft.nonce, out_id)) return false;
    return replies_bench_draft(&draft);
}

static bool replies_refusal_ready_seed_draft(uint8_t out_id[16]) {
    return replies_refusal_ready_open_seed() && replies_refusal_ready_draft(1, MAIL_AUTHOR_PERSON, out_id);
}

static mail_reply_approved replies_refusal_ready_make_approved(const uint8_t reply_id[16]) {
    const mail_reply_slot *slot = mail_replies_find(replies_bench_book(), reply_id);
    mail_reply_approved approved;
    memset(&approved, 0, sizeof approved);
    if (slot == NULL) return approved;
    memcpy(approved.reply_id, reply_id, MAIL_ID_BYTES);
    memcpy(approved.approved_hash, slot->text_hash, MAIL_HASH_BYTES);
    approved.approved_utc = replies_bench_now_sec();
    approved.revision = slot->revision;
    approved.person = 5;
    approved.disclosure = slot->disclosure;
    return approved;
}

static bool replies_refusal_ready_fold_approved(const uint8_t reply_id[16]) {
    mail_reply_approved approved = replies_refusal_ready_make_approved(reply_id);
    return replies_bench_fold_stored(MAIL_REPLY_APPROVED, &approved, sizeof approved);
}

static mail_reply_ready replies_refusal_ready_make_ready(const uint8_t reply_id[16]) {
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

static bool replies_refusal_ready_fold_ready(const uint8_t reply_id[16]) {
    mail_reply_ready ready = replies_refusal_ready_make_ready(reply_id);
    return replies_bench_fold_stored(MAIL_REPLY_READY, &ready, sizeof ready);
}

static bool replies_refusal_ready_corrupt_slot(const uint8_t reply_id[16], bool zero_version) {
    replies_refusal_ready_save();
    for (uint32_t index = 0; index < MAIL_REPLIES_CAP; index++) {
        mail_reply_slot *slot = &replies_refusal_ready_snapshot.replies[index];
        if (slot->state == MAIL_REPLY_STATE_EMPTY) continue;
        if (memcmp(slot->reply_id, reply_id, MAIL_ID_BYTES) != 0) continue;
        if (zero_version) slot->disclosure_version = 0U;
        else slot->disclosure = slot->model_drafted == 0U ? 1U : 0U;
        return evtest_kit_preset(replies_bench_kit(), "mail.replies", &replies_refusal_ready_snapshot,
                                 sizeof replies_refusal_ready_snapshot) == EVTEST_OK;
    }
    return false;
}

static bool replies_refusal_ready_mark_swept(const uint8_t reply_id[16]) {
    return replies_bench_fold_message_removed(1, reply_id, NULL, MAIL_REMOVE_OPEN_RETENTION);
}

static void t_replies_refusal_approved_fold_not_found_ignored(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_approved approved;
    replies_bench_id(reply_id, 0xCE, 40);
    memset(&approved, 0, sizeof approved);
    memcpy(approved.reply_id, reply_id, MAIL_ID_BYTES);
    memcpy(approved.approved_hash, reply_id, MAIL_ID_BYTES);
    approved.revision = 1;
    approved.person = 5;
    CHECK(test, replies_bench_open());
    replies_refusal_ready_check_ignored(test, MAIL_REPLY_APPROVED, &approved, sizeof approved);
}

static void t_replies_refusal_approved_fold_swept_ignored(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_approved approved;
    CHECK(test, replies_refusal_ready_seed_draft(reply_id));
    CHECK(test, replies_refusal_ready_mark_swept(reply_id));
    approved = replies_refusal_ready_make_approved(reply_id);
    replies_refusal_ready_check_ignored(test, MAIL_REPLY_APPROVED, &approved, sizeof approved);
}

static void t_replies_refusal_approved_fold_already_approved_ignored(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_approved approved;
    CHECK(test, replies_refusal_ready_seed_draft(reply_id));
    CHECK(test, replies_refusal_ready_fold_approved(reply_id));
    approved = replies_refusal_ready_make_approved(reply_id);
    replies_refusal_ready_check_ignored(test, MAIL_REPLY_APPROVED, &approved, sizeof approved);
}

static void t_replies_refusal_approved_fold_disclosure_mismatch_ignored(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_approved approved;
    CHECK(test, replies_refusal_ready_seed_draft(reply_id));
    approved = replies_refusal_ready_make_approved(reply_id);
    CHECK(test, replies_refusal_ready_corrupt_slot(reply_id, false));
    CHECK(test, replies_bench_fold_stored(MAIL_REPLY_APPROVED, &approved, sizeof approved));
    CHECK_EQ_MEM(test, &replies_refusal_ready_snapshot, sizeof replies_refusal_ready_snapshot,
                 replies_bench_book(), sizeof replies_refusal_ready_snapshot);
}

static void t_replies_refusal_approved_fold_model_version_zero_ignored(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_approved approved;
    CHECK(test, replies_refusal_ready_open_seed());
    CHECK(test, replies_refusal_ready_draft(1, MAIL_AUTHOR_MODEL, reply_id));
    approved = replies_refusal_ready_make_approved(reply_id);
    CHECK(test, replies_refusal_ready_corrupt_slot(reply_id, true));
    CHECK(test, replies_bench_fold_stored(MAIL_REPLY_APPROVED, &approved, sizeof approved));
    CHECK_EQ_MEM(test, &replies_refusal_ready_snapshot, sizeof replies_refusal_ready_snapshot,
                 replies_bench_book(), sizeof replies_refusal_ready_snapshot);
}

static void t_replies_refusal_approved_fold_person_zero_ignored(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_approved approved;
    CHECK(test, replies_refusal_ready_seed_draft(reply_id));
    approved = replies_refusal_ready_make_approved(reply_id);
    approved.person = 0;
    replies_refusal_ready_check_ignored(test, MAIL_REPLY_APPROVED, &approved, sizeof approved);
}

static void t_replies_refusal_approved_fold_hash_mismatch_ignored(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_approved approved;
    CHECK(test, replies_refusal_ready_seed_draft(reply_id));
    approved = replies_refusal_ready_make_approved(reply_id);
    approved.approved_hash[0] ^= 0xFF;
    replies_refusal_ready_check_ignored(test, MAIL_REPLY_APPROVED, &approved, sizeof approved);
}

static void t_replies_refusal_ready_fold_not_found_ignored(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_ready ready;
    replies_bench_id(reply_id, 0xCE, 50);
    memset(&ready, 0, sizeof ready);
    memcpy(ready.reply_id, reply_id, MAIL_ID_BYTES);
    ready.revision = 1;
    ready.approved_by = 5;
    ready.channel = 1;
    CHECK(test, replies_bench_open());
    replies_refusal_ready_check_ignored(test, MAIL_REPLY_READY, &ready, sizeof ready);
}

static void t_replies_refusal_ready_fold_swept_ignored(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_ready ready;
    CHECK(test, replies_refusal_ready_seed_draft(reply_id));
    CHECK(test, replies_refusal_ready_fold_approved(reply_id));
    CHECK(test, replies_refusal_ready_mark_swept(reply_id));
    ready = replies_refusal_ready_make_ready(reply_id);
    replies_refusal_ready_check_ignored(test, MAIL_REPLY_READY, &ready, sizeof ready);
}

static void t_replies_refusal_ready_fold_disclosure_invariant_ignored(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_ready ready;
    CHECK(test, replies_refusal_ready_seed_draft(reply_id));
    CHECK(test, replies_refusal_ready_fold_approved(reply_id));
    CHECK(test, replies_refusal_ready_corrupt_slot(reply_id, false));
    ready = replies_refusal_ready_make_ready(reply_id);
    CHECK(test, replies_bench_fold_stored(MAIL_REPLY_READY, &ready, sizeof ready));
    CHECK_EQ_MEM(test, &replies_refusal_ready_snapshot, sizeof replies_refusal_ready_snapshot,
                 replies_bench_book(), sizeof replies_refusal_ready_snapshot);
}

static void t_replies_refusal_ready_fold_drafted_ignored(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_ready ready;
    CHECK(test, replies_refusal_ready_seed_draft(reply_id));
    ready = replies_refusal_ready_make_ready(reply_id);
    replies_refusal_ready_check_ignored(test, MAIL_REPLY_READY, &ready, sizeof ready);
}

static void t_replies_refusal_ready_fold_channel_mismatch_ignored(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_ready ready;
    CHECK(test, replies_refusal_ready_seed_draft(reply_id));
    CHECK(test, replies_refusal_ready_fold_approved(reply_id));
    ready = replies_refusal_ready_make_ready(reply_id);
    ready.channel = 2;
    replies_refusal_ready_check_ignored(test, MAIL_REPLY_READY, &ready, sizeof ready);
}

static void t_replies_refusal_ready_fold_revision_mismatch_ignored(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_ready ready;
    CHECK(test, replies_refusal_ready_seed_draft(reply_id));
    CHECK(test, replies_refusal_ready_fold_approved(reply_id));
    ready = replies_refusal_ready_make_ready(reply_id);
    ready.revision += 1U;
    replies_refusal_ready_check_ignored(test, MAIL_REPLY_READY, &ready, sizeof ready);
}

static void t_replies_refusal_ready_fold_approved_by_mismatch_ignored(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_ready ready;
    CHECK(test, replies_refusal_ready_seed_draft(reply_id));
    CHECK(test, replies_refusal_ready_fold_approved(reply_id));
    ready = replies_refusal_ready_make_ready(reply_id);
    ready.approved_by += 1U;
    replies_refusal_ready_check_ignored(test, MAIL_REPLY_READY, &ready, sizeof ready);
}

static void t_replies_refusal_ready_fold_text_bytes_mismatch_ignored(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_ready ready;
    CHECK(test, replies_refusal_ready_seed_draft(reply_id));
    CHECK(test, replies_refusal_ready_fold_approved(reply_id));
    ready = replies_refusal_ready_make_ready(reply_id);
    ready.text_bytes += 1U;
    replies_refusal_ready_check_ignored(test, MAIL_REPLY_READY, &ready, sizeof ready);
}

static void t_replies_refusal_ready_fold_thread_id_mismatch_ignored(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_ready ready;
    CHECK(test, replies_refusal_ready_seed_draft(reply_id));
    CHECK(test, replies_refusal_ready_fold_approved(reply_id));
    ready = replies_refusal_ready_make_ready(reply_id);
    ready.thread_id[0] ^= 0xFF;
    replies_refusal_ready_check_ignored(test, MAIL_REPLY_READY, &ready, sizeof ready);
}

static void t_replies_refusal_ready_fold_mark_mismatch_ignored(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_ready ready;
    CHECK(test, replies_refusal_ready_seed_draft(reply_id));
    CHECK(test, replies_refusal_ready_fold_approved(reply_id));
    ready = replies_refusal_ready_make_ready(reply_id);
    ready.recipient_mark_hash[0] ^= 0xFF;
    replies_refusal_ready_check_ignored(test, MAIL_REPLY_READY, &ready, sizeof ready);
}

static void t_replies_refusal_ready_fold_text_hash_mismatch_ignored(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_ready ready;
    CHECK(test, replies_refusal_ready_seed_draft(reply_id));
    CHECK(test, replies_refusal_ready_fold_approved(reply_id));
    ready = replies_refusal_ready_make_ready(reply_id);
    ready.text_hash[0] ^= 0xFF;
    replies_refusal_ready_check_ignored(test, MAIL_REPLY_READY, &ready, sizeof ready);
}

static void t_replies_refusal_ready_fold_reserved_nonzero_refused_by_layout(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_ready ready;
    CHECK(test, replies_refusal_ready_seed_draft(reply_id));
    CHECK(test, replies_refusal_ready_fold_approved(reply_id));
    ready = replies_refusal_ready_make_ready(reply_id);
    ready.reserved[0] = 1;
    replies_refusal_ready_check_layout(test, MAIL_REPLY_READY, &ready, sizeof ready);
}

static void t_replies_refusal_ready_fold_in_flight_ignored(ctest_t *test) {
    uint8_t first_id[MAIL_ID_BYTES];
    uint8_t second_id[MAIL_ID_BYTES];
    mail_reply_ready second_ready;
    CHECK(test, replies_refusal_ready_open_seed());
    CHECK(test, replies_refusal_ready_draft(1, MAIL_AUTHOR_PERSON, first_id));
    CHECK(test, replies_refusal_ready_draft(2, MAIL_AUTHOR_PERSON, second_id));
    CHECK(test, replies_refusal_ready_fold_approved(first_id));
    CHECK(test, replies_refusal_ready_fold_approved(second_id));
    CHECK(test, replies_refusal_ready_fold_ready(first_id));
    second_ready = replies_refusal_ready_make_ready(second_id);
    replies_refusal_ready_check_ignored(test, MAIL_REPLY_READY, &second_ready, sizeof second_ready);
}

CTEST_SUITE("replies_refusal_ready",
            {"approved_fold_not_found_ignored", t_replies_refusal_approved_fold_not_found_ignored},
            {"approved_fold_swept_ignored", t_replies_refusal_approved_fold_swept_ignored},
            {"approved_fold_already_approved_ignored", t_replies_refusal_approved_fold_already_approved_ignored},
            {"approved_fold_disclosure_mismatch_ignored",
             t_replies_refusal_approved_fold_disclosure_mismatch_ignored},
            {"approved_fold_model_version_zero_ignored",
             t_replies_refusal_approved_fold_model_version_zero_ignored},
            {"approved_fold_person_zero_ignored", t_replies_refusal_approved_fold_person_zero_ignored},
            {"approved_fold_hash_mismatch_ignored", t_replies_refusal_approved_fold_hash_mismatch_ignored},
            {"ready_fold_not_found_ignored", t_replies_refusal_ready_fold_not_found_ignored},
            {"ready_fold_swept_ignored", t_replies_refusal_ready_fold_swept_ignored},
            {"ready_fold_disclosure_invariant_ignored",
             t_replies_refusal_ready_fold_disclosure_invariant_ignored},
            {"ready_fold_drafted_ignored", t_replies_refusal_ready_fold_drafted_ignored},
            {"ready_fold_channel_mismatch_ignored", t_replies_refusal_ready_fold_channel_mismatch_ignored},
            {"ready_fold_revision_mismatch_ignored", t_replies_refusal_ready_fold_revision_mismatch_ignored},
            {"ready_fold_approved_by_mismatch_ignored",
             t_replies_refusal_ready_fold_approved_by_mismatch_ignored},
            {"ready_fold_text_bytes_mismatch_ignored",
             t_replies_refusal_ready_fold_text_bytes_mismatch_ignored},
            {"ready_fold_thread_id_mismatch_ignored",
             t_replies_refusal_ready_fold_thread_id_mismatch_ignored},
            {"ready_fold_mark_mismatch_ignored", t_replies_refusal_ready_fold_mark_mismatch_ignored},
            {"ready_fold_text_hash_mismatch_ignored", t_replies_refusal_ready_fold_text_hash_mismatch_ignored},
            {"ready_fold_reserved_nonzero_refused_by_layout",
             t_replies_refusal_ready_fold_reserved_nonzero_refused_by_layout},
            {"ready_fold_in_flight_ignored", t_replies_refusal_ready_fold_in_flight_ignored})
