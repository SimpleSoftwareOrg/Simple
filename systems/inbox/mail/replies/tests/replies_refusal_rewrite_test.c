#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/mail/replies/tests/replies_bench.h"

static mail_replies_book replies_refusal_rewrite_snapshot;

static evtest_rc replies_refusal_rewrite_step_stored_rc(uint16_t kind, const void *payload, uint32_t length) {
    evtest_event event = {.kind = kind, .len = length, .payload = payload,
                          .time_us = replies_bench_now_sec() * 1000000, .stored = true};
    return evtest_kit_step(replies_bench_kit(), &event);
}

static void replies_refusal_rewrite_save(void) {
    memcpy(&replies_refusal_rewrite_snapshot, replies_bench_book(), sizeof replies_refusal_rewrite_snapshot);
}

static void replies_refusal_rewrite_check_reject(ctest_t *test, uint8_t code) {
    CHECK_EQ_U64(test, replies_bench_outputs(), 1);
    CHECK_EQ_U64(test, replies_bench_output_kind(0), MAIL_REPLY_REJECTED);
    CHECK_EQ_U64(test, replies_bench_last_reject(NULL), code);
    replies_refusal_rewrite_snapshot.rejected_count += 1U;
    CHECK_EQ_MEM(test, &replies_refusal_rewrite_snapshot, sizeof replies_refusal_rewrite_snapshot,
                 replies_bench_book(), sizeof replies_refusal_rewrite_snapshot);
}

static mail_reply_draft replies_refusal_rewrite_make_draft(uint32_t thread_num, uint32_t nonce_num) {
    mail_reply_draft draft;
    memset(&draft, 0, sizeof draft);
    replies_bench_id(draft.thread_id, 0x7A, thread_num);
    replies_bench_hash(draft.text_hash, 0xD6, nonce_num);
    replies_bench_id(draft.nonce, 0xA9, nonce_num);
    draft.text_bytes = 64;
    draft.author_kind = MAIL_AUTHOR_PERSON;
    draft.person = 5;
    return draft;
}

static bool replies_refusal_rewrite_seed_draft(uint32_t thread_num, uint32_t nonce_num, uint8_t out_id[16]) {
    mail_reply_draft draft = replies_refusal_rewrite_make_draft(thread_num, nonce_num);
    if (!replies_bench_open()) return false;
    if (!replies_bench_seed_inbound(1, thread_num, nonce_num, thread_num)) return false;
    if (!mail_replies_derive_id(draft.thread_id, draft.nonce, out_id)) return false;
    return replies_bench_draft(&draft);
}

static bool replies_refusal_rewrite_make_ready(const uint8_t reply_id[16]) {
    const mail_reply_slot *slot = mail_replies_find(replies_bench_book(), reply_id);
    mail_reply_approve approve;
    if (slot == NULL) return false;
    memset(&approve, 0, sizeof approve);
    memcpy(approve.reply_id, reply_id, MAIL_ID_BYTES);
    memcpy(approve.expected_hash, slot->text_hash, MAIL_HASH_BYTES);
    approve.revision = slot->revision;
    approve.person = 9;
    return replies_bench_approve(&approve);
}

static bool replies_refusal_rewrite_make_unknown(const uint8_t reply_id[16]) {
    if (!replies_refusal_rewrite_make_ready(reply_id)) return false;
    return replies_bench_send_outcome_unknown(reply_id, MAIL_REPLY_UNK_TIMEOUT);
}

static mail_reply_rewrite replies_refusal_rewrite_make_rewrite(const uint8_t reply_id[16], uint32_t text_num) {
    mail_reply_rewrite rewrite;
    memset(&rewrite, 0, sizeof rewrite);
    memcpy(rewrite.reply_id, reply_id, MAIL_ID_BYTES);
    replies_bench_hash(rewrite.text_hash, 0xD6, text_num);
    rewrite.text_bytes = 44;
    rewrite.person = 7;
    return rewrite;
}

static bool replies_refusal_rewrite_set_revision_max(const uint8_t reply_id[16]) {
    mail_reply_revised revised;
    memset(&revised, 0, sizeof revised);
    memcpy(revised.reply_id, reply_id, MAIL_ID_BYTES);
    replies_bench_hash(revised.text_hash, 0xD6, 77);
    revised.changed_utc = replies_bench_now_sec();
    revised.revision = 4294967295U;
    revised.text_bytes = 48;
    revised.person = 6;
    revised.author_kind = MAIL_AUTHOR_PERSON;
    return replies_bench_fold_stored(MAIL_REPLY_EDITED, &revised, sizeof revised);
}

static void t_replies_refusal_rewrite_reserved_nonzero_refused_by_layout(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES] = {0};
    mail_reply_rewrite rewrite = replies_refusal_rewrite_make_rewrite(reply_id, 1);
    rewrite.reserved[0] = 1;
    CHECK(test, replies_bench_open());
    replies_refusal_rewrite_save();
    CHECK_EQ_I64(test, replies_refusal_rewrite_step_stored_rc(MAIL_REPLY_REWRITE, &rewrite, sizeof rewrite),
                 EVTEST_INVALID);
    CHECK_EQ_U64(test, replies_bench_outputs(), 0);
    CHECK_EQ_MEM(test, &replies_refusal_rewrite_snapshot, sizeof replies_refusal_rewrite_snapshot,
                 replies_bench_book(), sizeof replies_refusal_rewrite_snapshot);
}

static void t_replies_refusal_rewrite_text_bytes_above_max_bad_input(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_rewrite rewrite;
    CHECK(test, replies_refusal_rewrite_seed_draft(1, 1, reply_id));
    rewrite = replies_refusal_rewrite_make_rewrite(reply_id, 2);
    rewrite.text_bytes = 1048577;
    replies_refusal_rewrite_save();
    CHECK_EQ_I64(test, replies_refusal_rewrite_step_stored_rc(MAIL_REPLY_REWRITE, &rewrite, sizeof rewrite), EVTEST_OK);
    replies_refusal_rewrite_check_reject(test, MAIL_REPLY_REJECT_BAD_INPUT);
}

static void t_replies_refusal_rewrite_person_zero_refused_person_required(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_rewrite rewrite;
    CHECK(test, replies_refusal_rewrite_seed_draft(1, 1, reply_id));
    rewrite = replies_refusal_rewrite_make_rewrite(reply_id, 2);
    rewrite.person = 0;
    replies_refusal_rewrite_save();
    CHECK_EQ_I64(test, replies_refusal_rewrite_step_stored_rc(MAIL_REPLY_REWRITE, &rewrite, sizeof rewrite), EVTEST_OK);
    replies_refusal_rewrite_check_reject(test, MAIL_REPLY_REJECT_PERSON_REQUIRED);
}

static void t_replies_refusal_rewrite_zero_text_hash_refused_bad_hash(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_rewrite rewrite;
    CHECK(test, replies_refusal_rewrite_seed_draft(1, 1, reply_id));
    rewrite = replies_refusal_rewrite_make_rewrite(reply_id, 2);
    memset(rewrite.text_hash, 0, sizeof rewrite.text_hash);
    replies_refusal_rewrite_save();
    CHECK_EQ_I64(test, replies_refusal_rewrite_step_stored_rc(MAIL_REPLY_REWRITE, &rewrite, sizeof rewrite), EVTEST_OK);
    replies_refusal_rewrite_check_reject(test, MAIL_REPLY_REJECT_BAD_HASH);
}

static void t_replies_refusal_rewrite_not_found_refused_not_found(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES] = {0};
    mail_reply_rewrite rewrite = replies_refusal_rewrite_make_rewrite(reply_id, 2);
    CHECK(test, replies_bench_open());
    replies_refusal_rewrite_save();
    CHECK_EQ_I64(test, replies_refusal_rewrite_step_stored_rc(MAIL_REPLY_REWRITE, &rewrite, sizeof rewrite),
                 EVTEST_OK);
    replies_refusal_rewrite_check_reject(test, MAIL_REPLY_REJECT_NOT_FOUND);
}

static void t_replies_refusal_rewrite_unknown_refused_unknown_locked(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_rewrite rewrite;
    CHECK(test, replies_refusal_rewrite_seed_draft(1, 1, reply_id));
    CHECK(test, replies_refusal_rewrite_make_unknown(reply_id));
    rewrite = replies_refusal_rewrite_make_rewrite(reply_id, 2);
    replies_refusal_rewrite_save();
    CHECK_EQ_I64(test, replies_refusal_rewrite_step_stored_rc(MAIL_REPLY_REWRITE, &rewrite, sizeof rewrite), EVTEST_OK);
    replies_refusal_rewrite_check_reject(test, MAIL_REPLY_REJECT_UNKNOWN_LOCKED);
}

static void t_replies_refusal_rewrite_sent_refused_bad_transition(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_rewrite rewrite;
    CHECK(test, replies_refusal_rewrite_seed_draft(1, 1, reply_id));
    CHECK(test, replies_refusal_rewrite_make_ready(reply_id));
    CHECK(test, replies_bench_send_outcome_sent(reply_id, 10));
    rewrite = replies_refusal_rewrite_make_rewrite(reply_id, 2);
    replies_refusal_rewrite_save();
    CHECK_EQ_I64(test, replies_refusal_rewrite_step_stored_rc(MAIL_REPLY_REWRITE, &rewrite, sizeof rewrite), EVTEST_OK);
    replies_refusal_rewrite_check_reject(test, MAIL_REPLY_REJECT_BAD_TRANSITION);
}

static void t_replies_refusal_rewrite_revision_max_refused_bad_input(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_rewrite rewrite;
    CHECK(test, replies_refusal_rewrite_seed_draft(1, 1, reply_id));
    CHECK(test, replies_refusal_rewrite_set_revision_max(reply_id));
    rewrite = replies_refusal_rewrite_make_rewrite(reply_id, 2);
    replies_refusal_rewrite_save();
    CHECK_EQ_I64(test, replies_refusal_rewrite_step_stored_rc(MAIL_REPLY_REWRITE, &rewrite, sizeof rewrite), EVTEST_OK);
    replies_refusal_rewrite_check_reject(test, MAIL_REPLY_REJECT_BAD_INPUT);
}

CTEST_SUITE("replies_refusal_rewrite",
            {"rewrite_reserved_nonzero_refused_by_layout", t_replies_refusal_rewrite_reserved_nonzero_refused_by_layout},
            {"rewrite_text_bytes_above_max_bad_input", t_replies_refusal_rewrite_text_bytes_above_max_bad_input},
            {"rewrite_person_zero_refused_person_required", t_replies_refusal_rewrite_person_zero_refused_person_required},
            {"rewrite_zero_text_hash_refused_bad_hash", t_replies_refusal_rewrite_zero_text_hash_refused_bad_hash},
            {"rewrite_not_found_refused_not_found", t_replies_refusal_rewrite_not_found_refused_not_found},
            {"rewrite_unknown_refused_unknown_locked", t_replies_refusal_rewrite_unknown_refused_unknown_locked},
            {"rewrite_sent_refused_bad_transition", t_replies_refusal_rewrite_sent_refused_bad_transition},
            {"rewrite_revision_max_refused_bad_input", t_replies_refusal_rewrite_revision_max_refused_bad_input}
)
