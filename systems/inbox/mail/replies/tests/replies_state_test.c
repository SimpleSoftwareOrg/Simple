#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/mail/replies/tests/replies_bench.h"

static mail_replies_book replies_state_snapshot;

static mail_reply_draft replies_state_make_draft(uint32_t thread_num, uint32_t nonce_num,
                                                 uint32_t text_num, uint8_t author_kind) {
    mail_reply_draft req;
    memset(&req, 0, sizeof req);
    replies_bench_id(req.thread_id, 0x7A, thread_num);
    replies_bench_hash(req.text_hash, 0xD0, text_num);
    replies_bench_id(req.nonce, 0xA1, nonce_num);
    req.text_bytes = 96;
    req.author_kind = author_kind;
    req.person = author_kind == MAIL_AUTHOR_PERSON ? 7U : 0U;
    return req;
}

static bool replies_state_approve_current(const uint8_t reply_id[16], uint32_t person) {
    const mail_reply_slot *slot = mail_replies_find(replies_bench_book(), reply_id);
    mail_reply_approve req;
    if (slot == NULL) return false;
    memset(&req, 0, sizeof req);
    memcpy(req.reply_id, reply_id, 16);
    memcpy(req.expected_hash, slot->text_hash, 32);
    req.revision = slot->revision;
    req.person = person;
    return replies_bench_approve(&req);
}

static void t_replies_draft_approve_ready_and_sent(ctest_t *test) {
    mail_reply_draft draft = replies_state_make_draft(1, 1, 1, MAIL_AUTHOR_MODEL);
    uint8_t reply_id[16];
    uint8_t msg_id[16];
    mail_mark_state mark;
    const mail_reply_slot *slot;
    CHECK(test, replies_bench_open());
    CHECK(test, replies_bench_seed_inbound(1, 1, 100, 50));
    CHECK(test, mail_replies_derive_id(draft.thread_id, draft.nonce, reply_id));
    CHECK(test, replies_bench_draft(&draft));
    CHECK_EQ_U64(test, replies_bench_outputs(), 1);
    CHECK_EQ_U64(test, replies_bench_output_kind(0), MAIL_REPLY_DRAFTED);
    CHECK(test, replies_state_approve_current(reply_id, 12));
    CHECK_EQ_U64(test, replies_bench_count_output(MAIL_REPLY_APPROVED), 1);
    CHECK_EQ_U64(test, replies_bench_count_output(MAIL_REPLY_READY), 1);
    slot = mail_replies_find(replies_bench_book(), reply_id);
    CHECK(test, slot != NULL);
    CHECK_EQ_U64(test, slot->state, 3);
    CHECK_EQ_U64(test, slot->approved_by, 12);
    CHECK(test, replies_bench_send_outcome_sent(reply_id, 77));
    CHECK_EQ_U64(test, replies_bench_count_output(MAIL_MARK_ANSWERED), 1);
    memcpy(&mark, replies_bench_output_payload(0), sizeof mark);
    replies_bench_id(msg_id, 0x3C, 100);
    CHECK_EQ_MEM(test, mark.message_id, 16, msg_id, 16);
    CHECK_EQ_U64(test, mark.person, 12);
    CHECK_EQ_U64(test, mail_replies_find(replies_bench_book(), reply_id)->state, 4);
}

static void t_replies_edit_after_approval_returns_to_drafted(ctest_t *test) {
    mail_reply_draft draft = replies_state_make_draft(2, 2, 10, MAIL_AUTHOR_PERSON);
    mail_reply_edit edit;
    uint8_t reply_id[16];
    const mail_reply_slot *slot;
    CHECK(test, replies_bench_open());
    CHECK(test, replies_bench_seed_inbound(1, 2, 200, 60));
    CHECK(test, mail_replies_derive_id(draft.thread_id, draft.nonce, reply_id));
    CHECK(test, replies_bench_draft(&draft));
    CHECK(test, replies_state_approve_current(reply_id, 9));
    CHECK_EQ_U64(test, mail_replies_find(replies_bench_book(), reply_id)->state, 3);
    memset(&edit, 0, sizeof edit);
    memcpy(edit.reply_id, reply_id, 16);
    replies_bench_hash(edit.text_hash, 0xD0, 11);
    edit.text_bytes = 120;
    edit.author_kind = MAIL_AUTHOR_PERSON;
    edit.person = 9;
    CHECK(test, replies_bench_edit(&edit));
    slot = mail_replies_find(replies_bench_book(), reply_id);
    CHECK_EQ_U64(test, slot->state, 1);
    CHECK_EQ_U64(test, slot->revision, 2);
    CHECK_EQ_U64(test, slot->approved_by, 0);
    CHECK(test, mail_replies_in_flight(replies_bench_book(), draft.thread_id) == NULL);
}

static void t_replies_failed_and_withdraw_moves(ctest_t *test) {
    mail_reply_draft draft = replies_state_make_draft(3, 3, 20, MAIL_AUTHOR_PERSON);
    uint8_t reply_id[16];
    const mail_reply_slot *slot;
    CHECK(test, replies_bench_open());
    CHECK(test, replies_bench_seed_inbound(1, 3, 300, 70));
    CHECK(test, mail_replies_derive_id(draft.thread_id, draft.nonce, reply_id));
    CHECK(test, replies_bench_draft(&draft));
    CHECK(test, replies_state_approve_current(reply_id, 5));
    CHECK(test, replies_bench_send_outcome_failed(reply_id, MAIL_REPLY_FAIL_REFUSED));
    slot = mail_replies_find(replies_bench_book(), reply_id);
    CHECK_EQ_U64(test, slot->state, 5);
    CHECK_EQ_U64(test, slot->fail_reason, 1);
    CHECK(test, replies_bench_withdraw(reply_id, 5));
    slot = mail_replies_find(replies_bench_book(), reply_id);
    CHECK_EQ_U64(test, slot->state, 7);
    CHECK(test, replies_bench_withdraw(reply_id, 5));
    CHECK_EQ_U64(test, replies_bench_last_reject(NULL), MAIL_REPLY_REJECT_BAD_TRANSITION);
}

static void t_replies_unknown_stays_locked_until_person_resolves_sent(ctest_t *test) {
    mail_reply_draft draft = replies_state_make_draft(4, 4, 30, MAIL_AUTHOR_PERSON);
    mail_reply_resolve_unknown resolve;
    uint8_t reply_id[16];
    const mail_reply_slot *slot;
    CHECK(test, replies_bench_open());
    CHECK(test, replies_bench_seed_inbound(1, 4, 400, 80));
    CHECK(test, mail_replies_derive_id(draft.thread_id, draft.nonce, reply_id));
    CHECK(test, replies_bench_draft(&draft));
    CHECK(test, replies_state_approve_current(reply_id, 8));
    CHECK(test, replies_bench_send_outcome_unknown(reply_id, MAIL_REPLY_UNK_TIMEOUT));
    CHECK(test, replies_state_approve_current(reply_id, 8));
    CHECK_EQ_U64(test, replies_bench_last_reject(NULL), MAIL_REPLY_REJECT_UNKNOWN_LOCKED);
    CHECK(test, replies_bench_withdraw(reply_id, 8));
    CHECK_EQ_U64(test, replies_bench_last_reject(NULL), MAIL_REPLY_REJECT_UNKNOWN_LOCKED);
    memset(&resolve, 0, sizeof resolve);
    memcpy(resolve.reply_id, reply_id, 16);
    replies_bench_hash(resolve.far_id_hash, 0xF1, 99);
    resolve.person = 15;
    resolve.resolution = MAIL_RESOLVE_SENT;
    CHECK(test, replies_bench_resolve(&resolve));
    CHECK_EQ_U64(test, replies_bench_count_output(MAIL_REPLY_READY), 0);
    CHECK_EQ_U64(test, replies_bench_count_output(MAIL_REPLY_RESOLVED), 1);
    CHECK_EQ_U64(test, replies_bench_count_output(MAIL_MARK_ANSWERED), 1);
    slot = mail_replies_find(replies_bench_book(), reply_id);
    CHECK_EQ_U64(test, slot->state, 4);
    CHECK_EQ_U64(test, slot->resolved_by, 15);
    CHECK_EQ_U64(test, slot->resolved_by_person, 1);
}

static void t_replies_unknown_resolved_not_sent_never_ready(ctest_t *test) {
    mail_reply_draft draft = replies_state_make_draft(5, 5, 40, MAIL_AUTHOR_PERSON);
    mail_reply_resolve_unknown resolve;
    uint8_t reply_id[16];
    const mail_reply_slot *slot;
    CHECK(test, replies_bench_open());
    CHECK(test, replies_bench_seed_inbound(1, 5, 500, 90));
    CHECK(test, mail_replies_derive_id(draft.thread_id, draft.nonce, reply_id));
    CHECK(test, replies_bench_draft(&draft));
    CHECK(test, replies_state_approve_current(reply_id, 8));
    CHECK(test, replies_bench_send_outcome_unknown(reply_id, MAIL_REPLY_UNK_LOST));
    memset(&resolve, 0, sizeof resolve);
    memcpy(resolve.reply_id, reply_id, 16);
    resolve.person = 16;
    resolve.resolution = MAIL_RESOLVE_NOT_SENT;
    CHECK(test, replies_bench_resolve(&resolve));
    CHECK_EQ_U64(test, replies_bench_count_output(MAIL_REPLY_READY), 0);
    CHECK_EQ_U64(test, replies_bench_count_output(MAIL_MARK_ANSWERED), 0);
    slot = mail_replies_find(replies_bench_book(), reply_id);
    CHECK_EQ_U64(test, slot->state, 5);
    CHECK_EQ_U64(test, slot->fail_reason, 4);
    CHECK_EQ_U64(test, slot->resolved_by, 16);
}

static void t_replies_restart_refold_identical_and_idempotent(ctest_t *test) {
    mail_reply_draft draft = replies_state_make_draft(6, 6, 50, MAIL_AUTHOR_MODEL);
    uint8_t reply_id[16];
    CHECK(test, replies_bench_open());
    CHECK(test, replies_bench_seed_inbound(1, 6, 600, 95));
    CHECK(test, mail_replies_derive_id(draft.thread_id, draft.nonce, reply_id));
    CHECK(test, replies_bench_draft(&draft));
    CHECK(test, replies_bench_draft(&draft));
    CHECK_EQ_U64(test, replies_bench_outputs(), 0);
    CHECK(test, replies_state_approve_current(reply_id, 4));
    memcpy(&replies_state_snapshot, replies_bench_book(), sizeof replies_state_snapshot);
    CHECK(test, replies_bench_refold());
    CHECK_EQ_MEM(test, replies_bench_book(), sizeof replies_state_snapshot,
                 &replies_state_snapshot, sizeof replies_state_snapshot);
}

static void t_replies_selectors_list_waiting_and_thread_order(ctest_t *test) {
    mail_reply_draft first = replies_state_make_draft(7, 1, 1, MAIL_AUTHOR_MODEL);
    mail_reply_draft second = replies_state_make_draft(7, 2, 2, MAIL_AUTHOR_PERSON);
    const mail_reply_slot *waiting[4];
    const mail_reply_slot *ordered[4];
    uint8_t first_id[16];
    uint8_t second_id[16];
    CHECK(test, replies_bench_open());
    CHECK(test, replies_bench_seed_inbound(1, 7, 700, 11));
    CHECK(test, mail_replies_derive_id(first.thread_id, first.nonce, first_id));
    CHECK(test, mail_replies_derive_id(second.thread_id, second.nonce, second_id));
    CHECK(test, replies_bench_draft(&first));
    replies_bench_advance_seconds(10);
    CHECK(test, replies_bench_draft(&second));
    CHECK_EQ_U64(test, mail_replies_waiting_approval(replies_bench_book(), waiting, 4), 2);
    CHECK_EQ_MEM(test, waiting[0]->reply_id, 16, first_id, 16);
    CHECK_EQ_MEM(test, waiting[1]->reply_id, 16, second_id, 16);
    CHECK(test, replies_state_approve_current(first_id, 2));
    CHECK_EQ_U64(test, mail_replies_waiting_approval(replies_bench_book(), waiting, 4), 1);
    CHECK_EQ_U64(test, mail_replies_for_thread(replies_bench_book(), first.thread_id, ordered, 4), 2);
    CHECK_EQ_MEM(test, ordered[0]->reply_id, 16, first_id, 16);
    CHECK_EQ_MEM(test, ordered[1]->reply_id, 16, second_id, 16);
    CHECK(test, mail_replies_in_flight(replies_bench_book(), first.thread_id) != NULL);
    CHECK_EQ_MEM(test, mail_replies_in_flight(replies_bench_book(), first.thread_id)->reply_id, 16, first_id, 16);
}

static void t_replies_refusals_bad_person_and_hash_mismatch(ctest_t *test) {
    mail_reply_draft draft = replies_state_make_draft(8, 8, 60, MAIL_AUTHOR_MODEL);
    mail_reply_approve approve;
    uint8_t reply_id[16];
    CHECK(test, replies_bench_open());
    CHECK(test, replies_bench_seed_inbound(1, 8, 800, 12));
    draft.person = 3;
    CHECK(test, replies_bench_draft(&draft));
    CHECK_EQ_U64(test, replies_bench_last_reject(NULL), MAIL_REPLY_REJECT_PERSON_REQUIRED);
    draft.person = 0;
    CHECK(test, mail_replies_derive_id(draft.thread_id, draft.nonce, reply_id));
    CHECK(test, replies_bench_draft(&draft));
    memset(&approve, 0, sizeof approve);
    memcpy(approve.reply_id, reply_id, 16);
    replies_bench_hash(approve.expected_hash, 0xD0, 999);
    approve.revision = 1;
    approve.person = 7;
    CHECK(test, replies_bench_approve(&approve));
    CHECK_EQ_U64(test, replies_bench_last_reject(NULL), MAIL_REPLY_REJECT_HASH_MISMATCH);
    replies_bench_hash(approve.expected_hash, 0xD0, 60);
    approve.revision = 2;
    CHECK(test, replies_bench_approve(&approve));
    CHECK_EQ_U64(test, replies_bench_last_reject(NULL), MAIL_REPLY_REJECT_HASH_MISMATCH);
}

static void t_replies_unsupported_returns_ready_to_approved(ctest_t *test) {
    mail_reply_draft draft = replies_state_make_draft(9, 9, 70, MAIL_AUTHOR_PERSON);
    mail_reply_unsupported unsupported;
    uint8_t reply_id[16];
    const mail_reply_slot *slot;
    CHECK(test, replies_bench_open());
    CHECK(test, replies_bench_seed_inbound(3, 9, 900, 15));
    CHECK(test, mail_replies_derive_id(draft.thread_id, draft.nonce, reply_id));
    CHECK(test, replies_bench_draft(&draft));
    CHECK(test, replies_state_approve_current(reply_id, 6));
    CHECK(test, mail_replies_in_flight(replies_bench_book(), draft.thread_id) != NULL);
    memset(&unsupported, 0, sizeof unsupported);
    memcpy(unsupported.reply_id, reply_id, 16);
    unsupported.detail_utc = replies_bench_now_sec();
    unsupported.channel = 3;
    CHECK(test, replies_bench_fold_stored(MAIL_REPLY_UNSUPPORTED, &unsupported, sizeof unsupported));
    slot = mail_replies_find(replies_bench_book(), reply_id);
    CHECK(test, slot != NULL);
    CHECK_EQ_U64(test, slot->state, 2);
    CHECK(test, mail_replies_in_flight(replies_bench_book(), draft.thread_id) == NULL);
}

CTEST_SUITE("replies_state",
            {"draft_approve_ready_and_sent", t_replies_draft_approve_ready_and_sent},
            {"edit_after_approval_returns_to_drafted", t_replies_edit_after_approval_returns_to_drafted},
            {"failed_and_withdraw_moves", t_replies_failed_and_withdraw_moves},
            {"unknown_stays_locked_until_person_resolves_sent",
             t_replies_unknown_stays_locked_until_person_resolves_sent},
            {"unknown_resolved_not_sent_never_ready", t_replies_unknown_resolved_not_sent_never_ready},
            {"restart_refold_identical_and_idempotent", t_replies_restart_refold_identical_and_idempotent},
            {"selectors_list_waiting_and_thread_order", t_replies_selectors_list_waiting_and_thread_order},
            {"refusals_bad_person_and_hash_mismatch", t_replies_refusals_bad_person_and_hash_mismatch},
            {"unsupported_returns_ready_to_approved", t_replies_unsupported_returns_ready_to_approved})
