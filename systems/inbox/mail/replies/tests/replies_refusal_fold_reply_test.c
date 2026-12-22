#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/mail/replies/tests/replies_bench.h"

static mail_replies_book replies_refusal_reply_snapshot;

static void replies_refusal_reply_save(void) {
    memcpy(&replies_refusal_reply_snapshot, replies_bench_book(), sizeof replies_refusal_reply_snapshot);
}

static void replies_refusal_reply_check_ignored(ctest_t *test, uint16_t kind, const void *payload, uint32_t length) {
    uint32_t before = replies_bench_outputs();
    replies_refusal_reply_save();
    CHECK(test, replies_bench_fold_stored(kind, payload, length));
    CHECK_EQ_U64(test, replies_bench_outputs(), before);
    CHECK_EQ_MEM(test, &replies_refusal_reply_snapshot, sizeof replies_refusal_reply_snapshot,
                 replies_bench_book(), sizeof replies_refusal_reply_snapshot);
}

static void replies_refusal_reply_check_layout(ctest_t *test, uint16_t kind, const void *payload, uint32_t length) {
    uint32_t before = replies_bench_outputs();
    replies_refusal_reply_save();
    CHECK(test, !replies_bench_fold_stored(kind, payload, length));
    CHECK_EQ_U64(test, replies_bench_outputs(), before);
    CHECK_EQ_MEM(test, &replies_refusal_reply_snapshot, sizeof replies_refusal_reply_snapshot,
                 replies_bench_book(), sizeof replies_refusal_reply_snapshot);
}

static bool replies_refusal_reply_seed_draft(uint8_t out_id[16]) {
    mail_reply_draft draft;
    memset(&draft, 0, sizeof draft);
    replies_bench_id(draft.thread_id, 0x7A, 1);
    replies_bench_hash(draft.text_hash, 0xDB, 1);
    replies_bench_id(draft.nonce, 0xAD, 1);
    draft.text_bytes = 64;
    draft.author_kind = MAIL_AUTHOR_PERSON;
    draft.person = 5;
    if (!replies_bench_open()) return false;
    if (!replies_bench_seed_inbound(1, 1, 1, 1)) return false;
    if (!mail_replies_derive_id(draft.thread_id, draft.nonce, out_id)) return false;
    return replies_bench_draft(&draft);
}

static mail_reply_drafted replies_refusal_reply_make_drafted(const uint8_t reply_id[16]) {
    mail_reply_drafted fact;
    memset(&fact, 0, sizeof fact);
    memcpy(fact.reply_id, reply_id, MAIL_ID_BYTES);
    replies_bench_id(fact.thread_id, 0x7A, 1);
    replies_bench_hash(fact.recipient_mark_hash, 0x5E, 1);
    replies_bench_hash(fact.text_hash, 0xDC, 1);
    fact.created_utc = replies_bench_now_sec();
    fact.text_bytes = 64;
    fact.person = 5;
    fact.channel = 1;
    fact.author_kind = MAIL_AUTHOR_PERSON;
    return fact;
}

static mail_reply_revised replies_refusal_reply_make_revised(const uint8_t reply_id[16], uint32_t revision) {
    mail_reply_revised revised;
    memset(&revised, 0, sizeof revised);
    memcpy(revised.reply_id, reply_id, MAIL_ID_BYTES);
    replies_bench_hash(revised.text_hash, 0xDD, revision);
    revised.changed_utc = replies_bench_now_sec();
    revised.revision = revision;
    revised.text_bytes = 48;
    revised.person = 6;
    revised.author_kind = MAIL_AUTHOR_PERSON;
    return revised;
}

static bool replies_refusal_reply_fold_withdrawn(const uint8_t reply_id[16]) {
    mail_reply_withdrawn withdrawn;
    memset(&withdrawn, 0, sizeof withdrawn);
    memcpy(withdrawn.reply_id, reply_id, MAIL_ID_BYTES);
    withdrawn.withdrawn_utc = replies_bench_now_sec();
    withdrawn.person = 1;
    return replies_bench_fold_stored(MAIL_REPLY_WITHDRAWN, &withdrawn, sizeof withdrawn);
}

static bool replies_refusal_reply_mark_swept(const uint8_t reply_id[16]) {
    return replies_bench_fold_message_removed(1, reply_id, NULL, MAIL_REMOVE_OPEN_RETENTION);
}

static void t_replies_refusal_drafted_fold_bad_author_ignored(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_drafted fact;
    replies_bench_id(reply_id, 0xCE, 1);
    fact = replies_refusal_reply_make_drafted(reply_id);
    fact.author_kind = 0;
    CHECK(test, replies_bench_open());
    CHECK(test, replies_bench_seed_inbound(1, 1, 1, 1));
    replies_refusal_reply_check_ignored(test, MAIL_REPLY_DRAFTED, &fact, sizeof fact);
}

static void t_replies_refusal_drafted_fold_duplicate_ignored(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_drafted fact;
    CHECK(test, replies_refusal_reply_seed_draft(reply_id));
    fact = replies_refusal_reply_make_drafted(reply_id);
    replies_refusal_reply_check_ignored(test, MAIL_REPLY_DRAFTED, &fact, sizeof fact);
}

static void t_replies_refusal_drafted_fold_unknown_thread_ignored(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_drafted fact;
    replies_bench_id(reply_id, 0xCE, 2);
    fact = replies_refusal_reply_make_drafted(reply_id);
    CHECK(test, replies_bench_open());
    replies_refusal_reply_check_ignored(test, MAIL_REPLY_DRAFTED, &fact, sizeof fact);
}

static void t_replies_refusal_drafted_fold_thread_channel_mismatch_ignored(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_drafted fact;
    replies_bench_id(reply_id, 0xCE, 3);
    fact = replies_refusal_reply_make_drafted(reply_id);
    fact.channel = 2;
    CHECK(test, replies_bench_open());
    CHECK(test, replies_bench_seed_inbound(1, 1, 1, 1));
    replies_refusal_reply_check_ignored(test, MAIL_REPLY_DRAFTED, &fact, sizeof fact);
}

static void t_replies_refusal_drafted_fold_reserved_nonzero_refused_by_layout(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_drafted fact;
    replies_bench_id(reply_id, 0xCE, 4);
    fact = replies_refusal_reply_make_drafted(reply_id);
    fact.reserved[0] = 1;
    CHECK(test, replies_bench_open());
    CHECK(test, replies_bench_seed_inbound(1, 1, 1, 1));
    replies_refusal_reply_check_layout(test, MAIL_REPLY_DRAFTED, &fact, sizeof fact);
}

static void t_replies_refusal_edited_fold_not_found_ignored(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_revised revised;
    replies_bench_id(reply_id, 0xCE, 10);
    revised = replies_refusal_reply_make_revised(reply_id, 2);
    CHECK(test, replies_bench_open());
    replies_refusal_reply_check_ignored(test, MAIL_REPLY_EDITED, &revised, sizeof revised);
}

static void t_replies_refusal_edited_fold_swept_ignored(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_revised revised;
    CHECK(test, replies_refusal_reply_seed_draft(reply_id));
    CHECK(test, replies_refusal_reply_mark_swept(reply_id));
    revised = replies_refusal_reply_make_revised(reply_id, 2);
    replies_refusal_reply_check_ignored(test, MAIL_REPLY_EDITED, &revised, sizeof revised);
}

static void t_replies_refusal_edited_fold_withdrawn_ignored(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_revised revised;
    CHECK(test, replies_refusal_reply_seed_draft(reply_id));
    CHECK(test, replies_refusal_reply_fold_withdrawn(reply_id));
    revised = replies_refusal_reply_make_revised(reply_id, 2);
    replies_refusal_reply_check_ignored(test, MAIL_REPLY_EDITED, &revised, sizeof revised);
}

static void t_replies_refusal_edited_fold_revision_not_advanced_ignored(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_revised revised;
    CHECK(test, replies_refusal_reply_seed_draft(reply_id));
    revised = replies_refusal_reply_make_revised(reply_id, 1);
    replies_refusal_reply_check_ignored(test, MAIL_REPLY_EDITED, &revised, sizeof revised);
}

static void t_replies_refusal_rewritten_fold_not_found_ignored(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_revised revised;
    replies_bench_id(reply_id, 0xCE, 20);
    revised = replies_refusal_reply_make_revised(reply_id, 2);
    CHECK(test, replies_bench_open());
    replies_refusal_reply_check_ignored(test, MAIL_REPLY_REWRITTEN, &revised, sizeof revised);
}

static void t_replies_refusal_rewritten_fold_swept_ignored(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_revised revised;
    CHECK(test, replies_refusal_reply_seed_draft(reply_id));
    CHECK(test, replies_refusal_reply_mark_swept(reply_id));
    revised = replies_refusal_reply_make_revised(reply_id, 2);
    replies_refusal_reply_check_ignored(test, MAIL_REPLY_REWRITTEN, &revised, sizeof revised);
}

static void t_replies_refusal_rewritten_fold_withdrawn_ignored(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_revised revised;
    CHECK(test, replies_refusal_reply_seed_draft(reply_id));
    CHECK(test, replies_refusal_reply_fold_withdrawn(reply_id));
    revised = replies_refusal_reply_make_revised(reply_id, 2);
    replies_refusal_reply_check_ignored(test, MAIL_REPLY_REWRITTEN, &revised, sizeof revised);
}

static void t_replies_refusal_rewritten_fold_revision_not_advanced_ignored(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_revised revised;
    CHECK(test, replies_refusal_reply_seed_draft(reply_id));
    revised = replies_refusal_reply_make_revised(reply_id, 1);
    replies_refusal_reply_check_ignored(test, MAIL_REPLY_REWRITTEN, &revised, sizeof revised);
}

static void t_replies_refusal_rewritten_fold_model_author_ignored(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_revised revised;
    CHECK(test, replies_refusal_reply_seed_draft(reply_id));
    revised = replies_refusal_reply_make_revised(reply_id, 2);
    revised.author_kind = MAIL_AUTHOR_MODEL;
    revised.person = 0;
    replies_refusal_reply_check_ignored(test, MAIL_REPLY_REWRITTEN, &revised, sizeof revised);
}

static void t_replies_refusal_rewritten_fold_same_hash_ignored(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    const mail_reply_slot *slot;
    mail_reply_revised revised;
    CHECK(test, replies_refusal_reply_seed_draft(reply_id));
    slot = mail_replies_find(replies_bench_book(), reply_id);
    revised = replies_refusal_reply_make_revised(reply_id, 2);
    memcpy(revised.text_hash, slot->text_hash, MAIL_HASH_BYTES);
    replies_refusal_reply_check_ignored(test, MAIL_REPLY_REWRITTEN, &revised, sizeof revised);
}

static void t_replies_refusal_withdrawn_fold_not_found_ignored(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_withdrawn withdrawn;
    replies_bench_id(reply_id, 0xCE, 30);
    memset(&withdrawn, 0, sizeof withdrawn);
    memcpy(withdrawn.reply_id, reply_id, MAIL_ID_BYTES);
    withdrawn.withdrawn_utc = replies_bench_now_sec();
    withdrawn.person = 1;
    CHECK(test, replies_bench_open());
    replies_refusal_reply_check_ignored(test, MAIL_REPLY_WITHDRAWN, &withdrawn, sizeof withdrawn);
}

static void t_replies_refusal_withdrawn_fold_already_withdrawn_ignored(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_withdrawn withdrawn;
    CHECK(test, replies_refusal_reply_seed_draft(reply_id));
    CHECK(test, replies_refusal_reply_fold_withdrawn(reply_id));
    memset(&withdrawn, 0, sizeof withdrawn);
    memcpy(withdrawn.reply_id, reply_id, MAIL_ID_BYTES);
    withdrawn.withdrawn_utc = replies_bench_now_sec();
    withdrawn.person = 1;
    replies_refusal_reply_check_ignored(test, MAIL_REPLY_WITHDRAWN, &withdrawn, sizeof withdrawn);
}

static void t_replies_refusal_withdrawn_fold_person_zero_ignored(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_withdrawn withdrawn;
    CHECK(test, replies_refusal_reply_seed_draft(reply_id));
    memset(&withdrawn, 0, sizeof withdrawn);
    memcpy(withdrawn.reply_id, reply_id, MAIL_ID_BYTES);
    withdrawn.withdrawn_utc = replies_bench_now_sec();
    withdrawn.person = 0;
    replies_refusal_reply_check_ignored(test, MAIL_REPLY_WITHDRAWN, &withdrawn, sizeof withdrawn);
}

static void t_replies_refusal_withdrawn_fold_reserved_nonzero_refused_by_layout(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_withdrawn withdrawn;
    CHECK(test, replies_refusal_reply_seed_draft(reply_id));
    memset(&withdrawn, 0, sizeof withdrawn);
    memcpy(withdrawn.reply_id, reply_id, MAIL_ID_BYTES);
    withdrawn.withdrawn_utc = replies_bench_now_sec();
    withdrawn.person = 1;
    withdrawn.reserved[0] = 1;
    replies_refusal_reply_check_layout(test, MAIL_REPLY_WITHDRAWN, &withdrawn, sizeof withdrawn);
}

CTEST_SUITE("replies_refusal_reply",
            {"drafted_fold_bad_author_ignored", t_replies_refusal_drafted_fold_bad_author_ignored},
            {"drafted_fold_duplicate_ignored", t_replies_refusal_drafted_fold_duplicate_ignored},
            {"drafted_fold_unknown_thread_ignored", t_replies_refusal_drafted_fold_unknown_thread_ignored},
            {"drafted_fold_thread_channel_mismatch_ignored",
             t_replies_refusal_drafted_fold_thread_channel_mismatch_ignored},
            {"drafted_fold_reserved_nonzero_refused_by_layout",
             t_replies_refusal_drafted_fold_reserved_nonzero_refused_by_layout},
            {"edited_fold_not_found_ignored", t_replies_refusal_edited_fold_not_found_ignored},
            {"edited_fold_swept_ignored", t_replies_refusal_edited_fold_swept_ignored},
            {"edited_fold_withdrawn_ignored", t_replies_refusal_edited_fold_withdrawn_ignored},
            {"edited_fold_revision_not_advanced_ignored",
             t_replies_refusal_edited_fold_revision_not_advanced_ignored},
            {"rewritten_fold_not_found_ignored", t_replies_refusal_rewritten_fold_not_found_ignored},
            {"rewritten_fold_swept_ignored", t_replies_refusal_rewritten_fold_swept_ignored},
            {"rewritten_fold_withdrawn_ignored", t_replies_refusal_rewritten_fold_withdrawn_ignored},
            {"rewritten_fold_revision_not_advanced_ignored",
             t_replies_refusal_rewritten_fold_revision_not_advanced_ignored},
            {"rewritten_fold_model_author_ignored", t_replies_refusal_rewritten_fold_model_author_ignored},
            {"rewritten_fold_same_hash_ignored", t_replies_refusal_rewritten_fold_same_hash_ignored},
            {"withdrawn_fold_not_found_ignored", t_replies_refusal_withdrawn_fold_not_found_ignored},
            {"withdrawn_fold_already_withdrawn_ignored",
             t_replies_refusal_withdrawn_fold_already_withdrawn_ignored},
            {"withdrawn_fold_person_zero_ignored", t_replies_refusal_withdrawn_fold_person_zero_ignored},
            {"withdrawn_fold_reserved_nonzero_refused_by_layout",
             t_replies_refusal_withdrawn_fold_reserved_nonzero_refused_by_layout})
