#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/mail/replies/tests/replies_bench.h"

static mail_replies_book replies_refusal_request_snapshot;

static evtest_rc replies_refusal_request_step_stored_rc(uint16_t kind, const void *payload, uint32_t length) {
    evtest_event event = {.kind = kind, .len = length, .payload = payload,
                          .time_us = replies_bench_now_sec() * 1000000, .stored = true};
    return evtest_kit_step(replies_bench_kit(), &event);
}

static void replies_refusal_request_save(void) {
    memcpy(&replies_refusal_request_snapshot, replies_bench_book(), sizeof replies_refusal_request_snapshot);
}

static void replies_refusal_request_check_reject(ctest_t *test, uint8_t code) {
    CHECK_EQ_U64(test, replies_bench_outputs(), 1);
    CHECK_EQ_U64(test, replies_bench_output_kind(0), MAIL_REPLY_REJECTED);
    CHECK_EQ_U64(test, replies_bench_last_reject(NULL), code);
    replies_refusal_request_snapshot.rejected_count += 1U;
    CHECK_EQ_MEM(test, &replies_refusal_request_snapshot, sizeof replies_refusal_request_snapshot,
                 replies_bench_book(), sizeof replies_refusal_request_snapshot);
}

static mail_reply_draft replies_refusal_request_make_draft(uint32_t thread_num, uint32_t nonce_num) {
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

static bool replies_refusal_request_seed_draft(uint32_t thread_num, uint32_t nonce_num, uint8_t out_id[16]) {
    mail_reply_draft draft = replies_refusal_request_make_draft(thread_num, nonce_num);
    if (!replies_bench_open()) return false;
    if (!replies_bench_seed_inbound(1, thread_num, nonce_num, thread_num)) return false;
    if (!mail_replies_derive_id(draft.thread_id, draft.nonce, out_id)) return false;
    return replies_bench_draft(&draft);
}

static bool replies_refusal_request_make_ready(const uint8_t reply_id[16]) {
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

static bool replies_refusal_request_make_unknown(const uint8_t reply_id[16]) {
    if (!replies_refusal_request_make_ready(reply_id)) return false;
    return replies_bench_send_outcome_unknown(reply_id, MAIL_REPLY_UNK_TIMEOUT);
}

static mail_reply_edit replies_refusal_request_make_edit(const uint8_t reply_id[16], uint32_t text_num) {
    mail_reply_edit edit;
    memset(&edit, 0, sizeof edit);
    memcpy(edit.reply_id, reply_id, MAIL_ID_BYTES);
    replies_bench_hash(edit.text_hash, 0xD6, text_num);
    edit.text_bytes = 48;
    edit.author_kind = MAIL_AUTHOR_PERSON;
    edit.person = 6;
    return edit;
}

static bool replies_refusal_request_set_revision_max(const uint8_t reply_id[16]) {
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

static void t_replies_refusal_draft_reserved_nonzero_refused_by_layout(ctest_t *test) {
    mail_reply_draft draft = replies_refusal_request_make_draft(1, 1);
    draft.reserved[0] = 1;
    CHECK(test, replies_bench_open());
    replies_refusal_request_save();
    CHECK_EQ_I64(test, replies_refusal_request_step_stored_rc(MAIL_REPLY_DRAFT, &draft, sizeof draft), EVTEST_INVALID);
    CHECK_EQ_U64(test, replies_bench_outputs(), 0);
    CHECK_EQ_MEM(test, &replies_refusal_request_snapshot, sizeof replies_refusal_request_snapshot,
                 replies_bench_book(), sizeof replies_refusal_request_snapshot);
}

static void t_replies_refusal_draft_text_bytes_above_max_bad_input(ctest_t *test) {
    mail_reply_draft draft = replies_refusal_request_make_draft(1, 1);
    draft.text_bytes = 1048577;
    CHECK(test, replies_bench_open());
    replies_refusal_request_save();
    CHECK_EQ_I64(test, replies_refusal_request_step_stored_rc(MAIL_REPLY_DRAFT, &draft, sizeof draft), EVTEST_OK);
    replies_refusal_request_check_reject(test, MAIL_REPLY_REJECT_BAD_INPUT);
}

static void t_replies_refusal_draft_zero_thread_id_refused_thread_unknown(ctest_t *test) {
    mail_reply_draft draft = replies_refusal_request_make_draft(1, 1);
    memset(draft.thread_id, 0, sizeof draft.thread_id);
    CHECK(test, replies_bench_open());
    replies_refusal_request_save();
    CHECK_EQ_I64(test, replies_refusal_request_step_stored_rc(MAIL_REPLY_DRAFT, &draft, sizeof draft), EVTEST_OK);
    replies_refusal_request_check_reject(test, MAIL_REPLY_REJECT_THREAD_UNKNOWN);
}

static void t_replies_refusal_draft_unknown_thread_refused_thread_unknown(ctest_t *test) {
    mail_reply_draft draft = replies_refusal_request_make_draft(2, 1);
    CHECK(test, replies_bench_open());
    replies_refusal_request_save();
    CHECK_EQ_I64(test, replies_refusal_request_step_stored_rc(MAIL_REPLY_DRAFT, &draft, sizeof draft), EVTEST_OK);
    replies_refusal_request_check_reject(test, MAIL_REPLY_REJECT_THREAD_UNKNOWN);
}

static void t_replies_refusal_draft_opened_thread_without_mark_refused_thread_unknown(ctest_t *test) {
    mail_reply_draft draft = replies_refusal_request_make_draft(1, 1);
    mail_thread_opened opened;
    memset(&opened, 0, sizeof opened);
    memcpy(opened.thread_id, draft.thread_id, MAIL_ID_BYTES);
    opened.opened_utc = replies_bench_now_sec();
    opened.channel = 1;
    CHECK(test, replies_bench_open());
    CHECK(test, replies_bench_fold_stored(MAIL_THREAD_OPENED, &opened, sizeof opened));
    replies_refusal_request_save();
    CHECK_EQ_I64(test, replies_refusal_request_step_stored_rc(MAIL_REPLY_DRAFT, &draft, sizeof draft), EVTEST_OK);
    replies_refusal_request_check_reject(test, MAIL_REPLY_REJECT_THREAD_UNKNOWN);
}

static void t_replies_refusal_draft_zero_text_hash_refused_bad_hash(ctest_t *test) {
    mail_reply_draft draft = replies_refusal_request_make_draft(1, 1);
    memset(draft.text_hash, 0, sizeof draft.text_hash);
    CHECK(test, replies_bench_open());
    replies_refusal_request_save();
    CHECK_EQ_I64(test, replies_refusal_request_step_stored_rc(MAIL_REPLY_DRAFT, &draft, sizeof draft), EVTEST_OK);
    replies_refusal_request_check_reject(test, MAIL_REPLY_REJECT_BAD_HASH);
}

static void t_replies_refusal_draft_zero_nonce_refused_bad_input(ctest_t *test) {
    mail_reply_draft draft = replies_refusal_request_make_draft(1, 1);
    memset(draft.nonce, 0, sizeof draft.nonce);
    CHECK(test, replies_bench_open());
    replies_refusal_request_save();
    CHECK_EQ_I64(test, replies_refusal_request_step_stored_rc(MAIL_REPLY_DRAFT, &draft, sizeof draft), EVTEST_OK);
    replies_refusal_request_check_reject(test, MAIL_REPLY_REJECT_BAD_INPUT);
}

static void t_replies_refusal_draft_bad_author_refused_bad_author(ctest_t *test) {
    mail_reply_draft draft = replies_refusal_request_make_draft(1, 1);
    draft.author_kind = 0;
    CHECK(test, replies_bench_open());
    replies_refusal_request_save();
    CHECK_EQ_I64(test, replies_refusal_request_step_stored_rc(MAIL_REPLY_DRAFT, &draft, sizeof draft), EVTEST_OK);
    replies_refusal_request_check_reject(test, MAIL_REPLY_REJECT_BAD_AUTHOR);
}

static void t_replies_refusal_draft_duplicate_no_refusal_code_16(ctest_t *test) {
    mail_reply_draft draft = replies_refusal_request_make_draft(1, 1);
    CHECK(test, replies_bench_open());
    CHECK(test, replies_bench_seed_inbound(1, 1, 1, 1));
    CHECK(test, replies_bench_draft(&draft));
    replies_refusal_request_save();
    CHECK(test, replies_bench_draft(&draft));
    CHECK_EQ_U64(test, replies_bench_outputs(), 0);
    CHECK_EQ_U64(test, replies_bench_last_reject(NULL), 0);
    CHECK_EQ_MEM(test, &replies_refusal_request_snapshot, sizeof replies_refusal_request_snapshot,
                 replies_bench_book(), sizeof replies_refusal_request_snapshot);
}

static void t_replies_refusal_draft_derive_id_false_unreachable(ctest_t *test) {
    mail_reply_draft draft = replies_refusal_request_make_draft(1, 1);
    uint8_t reply_id[MAIL_ID_BYTES];
    CHECK(test, replies_bench_open());
    CHECK(test, replies_bench_seed_inbound(1, 1, 1, 1));
    CHECK(test, mail_replies_derive_id(draft.thread_id, draft.nonce, reply_id));
    CHECK(test, replies_bench_draft(&draft));
    CHECK_EQ_U64(test, replies_bench_outputs(), 1);
    CHECK_EQ_U64(test, replies_bench_output_kind(0), MAIL_REPLY_DRAFTED);
    CHECK_EQ_U64(test, replies_bench_last_reject(NULL), 0);
}

static void t_replies_refusal_edit_reserved_nonzero_refused_by_layout(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES] = {0};
    mail_reply_edit edit = replies_refusal_request_make_edit(reply_id, 1);
    edit.reserved[0] = 1;
    CHECK(test, replies_bench_open());
    replies_refusal_request_save();
    CHECK_EQ_I64(test, replies_refusal_request_step_stored_rc(MAIL_REPLY_EDIT, &edit, sizeof edit), EVTEST_INVALID);
    CHECK_EQ_U64(test, replies_bench_outputs(), 0);
    CHECK_EQ_MEM(test, &replies_refusal_request_snapshot, sizeof replies_refusal_request_snapshot,
                 replies_bench_book(), sizeof replies_refusal_request_snapshot);
}

static void t_replies_refusal_edit_text_bytes_above_max_bad_input(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_edit edit;
    CHECK(test, replies_refusal_request_seed_draft(1, 1, reply_id));
    edit = replies_refusal_request_make_edit(reply_id, 2);
    edit.text_bytes = 1048577;
    replies_refusal_request_save();
    CHECK_EQ_I64(test, replies_refusal_request_step_stored_rc(MAIL_REPLY_EDIT, &edit, sizeof edit), EVTEST_OK);
    replies_refusal_request_check_reject(test, MAIL_REPLY_REJECT_BAD_INPUT);
}

static void t_replies_refusal_edit_zero_text_hash_refused_bad_hash(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_edit edit;
    CHECK(test, replies_refusal_request_seed_draft(1, 1, reply_id));
    edit = replies_refusal_request_make_edit(reply_id, 2);
    memset(edit.text_hash, 0, sizeof edit.text_hash);
    replies_refusal_request_save();
    CHECK_EQ_I64(test, replies_refusal_request_step_stored_rc(MAIL_REPLY_EDIT, &edit, sizeof edit), EVTEST_OK);
    replies_refusal_request_check_reject(test, MAIL_REPLY_REJECT_BAD_HASH);
}

static void t_replies_refusal_edit_bad_author_refused_bad_author(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_edit edit;
    CHECK(test, replies_refusal_request_seed_draft(1, 1, reply_id));
    edit = replies_refusal_request_make_edit(reply_id, 2);
    edit.author_kind = 0;
    replies_refusal_request_save();
    CHECK_EQ_I64(test, replies_refusal_request_step_stored_rc(MAIL_REPLY_EDIT, &edit, sizeof edit), EVTEST_OK);
    replies_refusal_request_check_reject(test, MAIL_REPLY_REJECT_BAD_AUTHOR);
}

static void t_replies_refusal_edit_person_required_refused_person_required(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_edit edit;
    CHECK(test, replies_refusal_request_seed_draft(1, 1, reply_id));
    edit = replies_refusal_request_make_edit(reply_id, 2);
    edit.author_kind = MAIL_AUTHOR_PERSON;
    edit.person = 0;
    replies_refusal_request_save();
    CHECK_EQ_I64(test, replies_refusal_request_step_stored_rc(MAIL_REPLY_EDIT, &edit, sizeof edit), EVTEST_OK);
    replies_refusal_request_check_reject(test, MAIL_REPLY_REJECT_PERSON_REQUIRED);
}

static void t_replies_refusal_edit_not_found_refused_not_found(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES] = {0};
    mail_reply_edit edit = replies_refusal_request_make_edit(reply_id, 2);
    CHECK(test, replies_bench_open());
    replies_refusal_request_save();
    CHECK_EQ_I64(test, replies_refusal_request_step_stored_rc(MAIL_REPLY_EDIT, &edit, sizeof edit), EVTEST_OK);
    replies_refusal_request_check_reject(test, MAIL_REPLY_REJECT_NOT_FOUND);
}

static void t_replies_refusal_edit_swept_refused_bad_transition(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_edit edit;
    CHECK(test, replies_refusal_request_seed_draft(1, 1, reply_id));
    CHECK(test, replies_bench_fold_message_removed(1, reply_id, NULL, MAIL_REMOVE_OPEN_RETENTION));
    edit = replies_refusal_request_make_edit(reply_id, 2);
    replies_refusal_request_save();
    CHECK_EQ_I64(test, replies_refusal_request_step_stored_rc(MAIL_REPLY_EDIT, &edit, sizeof edit), EVTEST_OK);
    replies_refusal_request_check_reject(test, MAIL_REPLY_REJECT_BAD_TRANSITION);
}

static void t_replies_refusal_edit_unknown_refused_unknown_locked(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_edit edit;
    CHECK(test, replies_refusal_request_seed_draft(1, 1, reply_id));
    CHECK(test, replies_refusal_request_make_unknown(reply_id));
    edit = replies_refusal_request_make_edit(reply_id, 2);
    replies_refusal_request_save();
    CHECK_EQ_I64(test, replies_refusal_request_step_stored_rc(MAIL_REPLY_EDIT, &edit, sizeof edit), EVTEST_OK);
    replies_refusal_request_check_reject(test, MAIL_REPLY_REJECT_UNKNOWN_LOCKED);
}

static void t_replies_refusal_edit_sent_refused_bad_transition(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_edit edit;
    CHECK(test, replies_refusal_request_seed_draft(1, 1, reply_id));
    CHECK(test, replies_refusal_request_make_ready(reply_id));
    CHECK(test, replies_bench_send_outcome_sent(reply_id, 10));
    edit = replies_refusal_request_make_edit(reply_id, 2);
    replies_refusal_request_save();
    CHECK_EQ_I64(test, replies_refusal_request_step_stored_rc(MAIL_REPLY_EDIT, &edit, sizeof edit), EVTEST_OK);
    replies_refusal_request_check_reject(test, MAIL_REPLY_REJECT_BAD_TRANSITION);
}

static void t_replies_refusal_edit_revision_max_refused_bad_input(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_edit edit;
    CHECK(test, replies_refusal_request_seed_draft(1, 1, reply_id));
    CHECK(test, replies_refusal_request_set_revision_max(reply_id));
    edit = replies_refusal_request_make_edit(reply_id, 2);
    replies_refusal_request_save();
    CHECK_EQ_I64(test, replies_refusal_request_step_stored_rc(MAIL_REPLY_EDIT, &edit, sizeof edit), EVTEST_OK);
    replies_refusal_request_check_reject(test, MAIL_REPLY_REJECT_BAD_INPUT);
}

CTEST_SUITE("replies_refusal_request",
            {"draft_reserved_nonzero_refused_by_layout", t_replies_refusal_draft_reserved_nonzero_refused_by_layout},
            {"draft_text_bytes_above_max_bad_input", t_replies_refusal_draft_text_bytes_above_max_bad_input},
            {"draft_zero_thread_id_refused_thread_unknown", t_replies_refusal_draft_zero_thread_id_refused_thread_unknown},
            {"draft_unknown_thread_refused_thread_unknown", t_replies_refusal_draft_unknown_thread_refused_thread_unknown},
            {"draft_opened_thread_without_mark_refused_thread_unknown", t_replies_refusal_draft_opened_thread_without_mark_refused_thread_unknown},
            {"draft_zero_text_hash_refused_bad_hash", t_replies_refusal_draft_zero_text_hash_refused_bad_hash},
            {"draft_zero_nonce_refused_bad_input", t_replies_refusal_draft_zero_nonce_refused_bad_input},
            {"draft_bad_author_refused_bad_author", t_replies_refusal_draft_bad_author_refused_bad_author},
            {"draft_duplicate_no_refusal_code_16", t_replies_refusal_draft_duplicate_no_refusal_code_16},
            {"draft_derive_id_false_unreachable", t_replies_refusal_draft_derive_id_false_unreachable},
            {"edit_reserved_nonzero_refused_by_layout", t_replies_refusal_edit_reserved_nonzero_refused_by_layout},
            {"edit_text_bytes_above_max_bad_input", t_replies_refusal_edit_text_bytes_above_max_bad_input},
            {"edit_zero_text_hash_refused_bad_hash", t_replies_refusal_edit_zero_text_hash_refused_bad_hash},
            {"edit_bad_author_refused_bad_author", t_replies_refusal_edit_bad_author_refused_bad_author},
            {"edit_person_required_refused_person_required", t_replies_refusal_edit_person_required_refused_person_required},
            {"edit_not_found_refused_not_found", t_replies_refusal_edit_not_found_refused_not_found},
            {"edit_swept_refused_bad_transition", t_replies_refusal_edit_swept_refused_bad_transition},
            {"edit_unknown_refused_unknown_locked", t_replies_refusal_edit_unknown_refused_unknown_locked},
            {"edit_sent_refused_bad_transition", t_replies_refusal_edit_sent_refused_bad_transition},
            {"edit_revision_max_refused_bad_input", t_replies_refusal_edit_revision_max_refused_bad_input}
)
