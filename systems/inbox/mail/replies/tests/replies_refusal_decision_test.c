#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/mail/replies/tests/replies_bench.h"

static mail_replies_book replies_refusal_decision_snapshot;

static evtest_rc replies_refusal_decision_step_stored_rc(uint16_t kind, const void *payload, uint32_t length) {
    evtest_event event = {.kind = kind, .len = length, .payload = payload,
                          .time_us = replies_bench_now_sec() * 1000000, .stored = true};
    return evtest_kit_step(replies_bench_kit(), &event);
}

static void replies_refusal_decision_save(void) {
    memcpy(&replies_refusal_decision_snapshot, replies_bench_book(), sizeof replies_refusal_decision_snapshot);
}

static void replies_refusal_decision_check_reject(ctest_t *test, uint8_t code) {
    CHECK_EQ_U64(test, replies_bench_outputs(), 1);
    CHECK_EQ_U64(test, replies_bench_output_kind(0), MAIL_REPLY_REJECTED);
    CHECK_EQ_U64(test, replies_bench_last_reject(NULL), code);
    replies_refusal_decision_snapshot.rejected_count += 1U;
    CHECK_EQ_MEM(test, &replies_refusal_decision_snapshot, sizeof replies_refusal_decision_snapshot,
                 replies_bench_book(), sizeof replies_refusal_decision_snapshot);
}

static mail_reply_draft replies_refusal_decision_make_draft(uint32_t thread_num, uint32_t nonce_num) {
    mail_reply_draft draft;
    memset(&draft, 0, sizeof draft);
    replies_bench_id(draft.thread_id, 0x7A, thread_num);
    replies_bench_hash(draft.text_hash, 0xD7, nonce_num);
    replies_bench_id(draft.nonce, 0xAA, nonce_num);
    draft.text_bytes = 64;
    draft.author_kind = MAIL_AUTHOR_PERSON;
    draft.person = 5;
    return draft;
}

static bool replies_refusal_decision_seed_draft(uint32_t thread_num, uint32_t nonce_num, uint8_t out_id[16]) {
    mail_reply_draft draft = replies_refusal_decision_make_draft(thread_num, nonce_num);
    if (!replies_bench_open()) return false;
    if (!replies_bench_seed_inbound(1, thread_num, nonce_num, thread_num)) return false;
    if (!mail_replies_derive_id(draft.thread_id, draft.nonce, out_id)) return false;
    return replies_bench_draft(&draft);
}

static bool replies_refusal_decision_make_ready(const uint8_t reply_id[16]) {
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

static bool replies_refusal_decision_build_approve(const uint8_t reply_id[16], uint32_t person,
                                                   mail_reply_approve *out_approve) {
    const mail_reply_slot *slot = mail_replies_find(replies_bench_book(), reply_id);
    if (slot == NULL) return false;
    memset(out_approve, 0, sizeof *out_approve);
    memcpy(out_approve->reply_id, reply_id, MAIL_ID_BYTES);
    memcpy(out_approve->expected_hash, slot->text_hash, MAIL_HASH_BYTES);
    out_approve->revision = slot->revision;
    out_approve->person = person;
    return true;
}

static bool replies_refusal_decision_corrupt_disclosure(const uint8_t reply_id[16]) {
    replies_refusal_decision_save();
    for (uint32_t index = 0; index < MAIL_REPLIES_CAP; index++) {
        mail_reply_slot *slot = &replies_refusal_decision_snapshot.replies[index];
        if (slot->state == MAIL_REPLY_STATE_EMPTY) continue;
        if (memcmp(slot->reply_id, reply_id, MAIL_ID_BYTES) != 0) continue;
        slot->disclosure = slot->model_drafted == 0U ? 1U : 0U;
        return evtest_kit_preset(replies_bench_kit(), "mail.replies", &replies_refusal_decision_snapshot,
                                 sizeof replies_refusal_decision_snapshot) == EVTEST_OK;
    }
    return false;
}

static bool replies_refusal_decision_corrupt_thread(const uint8_t reply_id[16], bool remove_thread) {
    uint8_t thread_id[MAIL_ID_BYTES];
    const mail_reply_slot *reply = mail_replies_find(replies_bench_book(), reply_id);
    if (reply == NULL) return false;
    memcpy(thread_id, reply->thread_id, MAIL_ID_BYTES);
    replies_refusal_decision_save();
    for (uint32_t index = 0; index < MAIL_REPLIES_THREADS_CAP; index++) {
        mail_reply_thread_slot *thread = &replies_refusal_decision_snapshot.threads[index];
        if (thread->used == 0U) continue;
        if (memcmp(thread->thread_id, thread_id, MAIL_ID_BYTES) != 0) continue;
        if (remove_thread) thread->used = 0U;
        else thread->has_inbound = 0U;
        return evtest_kit_preset(replies_bench_kit(), "mail.replies", &replies_refusal_decision_snapshot,
                                 sizeof replies_refusal_decision_snapshot) == EVTEST_OK;
    }
    return false;
}

static void t_replies_refusal_approve_reserved_nonzero_refused_by_layout(ctest_t *test) {
    mail_reply_approve approve;
    memset(&approve, 0, sizeof approve);
    approve.revision = 1;
    approve.person = 1;
    approve.reserved[0] = 1;
    CHECK(test, replies_bench_open());
    replies_refusal_decision_save();
    CHECK_EQ_I64(test, replies_refusal_decision_step_stored_rc(MAIL_REPLY_APPROVE, &approve, sizeof approve),
                 EVTEST_INVALID);
    CHECK_EQ_U64(test, replies_bench_outputs(), 0);
    CHECK_EQ_MEM(test, &replies_refusal_decision_snapshot, sizeof replies_refusal_decision_snapshot,
                 replies_bench_book(), sizeof replies_refusal_decision_snapshot);
}

static void t_replies_refusal_approve_person_zero_refused_person_required(ctest_t *test) {
    mail_reply_approve approve;
    memset(&approve, 0, sizeof approve);
    approve.revision = 1;
    approve.person = 0;
    CHECK(test, replies_bench_open());
    replies_refusal_decision_save();
    CHECK_EQ_I64(test, replies_refusal_decision_step_stored_rc(MAIL_REPLY_APPROVE, &approve, sizeof approve),
                 EVTEST_OK);
    replies_refusal_decision_check_reject(test, MAIL_REPLY_REJECT_PERSON_REQUIRED);
}

static void t_replies_refusal_approve_revision_zero_refused_bad_input(ctest_t *test) {
    mail_reply_approve approve;
    memset(&approve, 0, sizeof approve);
    approve.person = 1;
    CHECK(test, replies_bench_open());
    replies_refusal_decision_save();
    CHECK_EQ_I64(test, replies_refusal_decision_step_stored_rc(MAIL_REPLY_APPROVE, &approve, sizeof approve),
                 EVTEST_OK);
    replies_refusal_decision_check_reject(test, MAIL_REPLY_REJECT_BAD_INPUT);
}

static void t_replies_refusal_approve_not_found_refused_not_found(ctest_t *test) {
    mail_reply_approve approve;
    memset(&approve, 0, sizeof approve);
    approve.revision = 1;
    approve.person = 1;
    CHECK(test, replies_bench_open());
    replies_refusal_decision_save();
    CHECK_EQ_I64(test, replies_refusal_decision_step_stored_rc(MAIL_REPLY_APPROVE, &approve, sizeof approve),
                 EVTEST_OK);
    replies_refusal_decision_check_reject(test, MAIL_REPLY_REJECT_NOT_FOUND);
}

static void t_replies_refusal_approve_disclosure_mismatch_refused_bad_input(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_approve approve;
    CHECK(test, replies_refusal_decision_seed_draft(1, 1, reply_id));
    CHECK(test, replies_refusal_decision_build_approve(reply_id, 9, &approve));
    CHECK(test, replies_refusal_decision_corrupt_disclosure(reply_id));
    CHECK_EQ_I64(test, replies_refusal_decision_step_stored_rc(MAIL_REPLY_APPROVE, &approve, sizeof approve),
                 EVTEST_OK);
    replies_refusal_decision_check_reject(test, MAIL_REPLY_REJECT_BAD_INPUT);
}

static void t_replies_refusal_approve_ready_refused_bad_transition(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_approve approve;
    CHECK(test, replies_refusal_decision_seed_draft(1, 1, reply_id));
    CHECK(test, replies_refusal_decision_make_ready(reply_id));
    CHECK(test, replies_refusal_decision_build_approve(reply_id, 9, &approve));
    replies_refusal_decision_save();
    CHECK_EQ_I64(test, replies_refusal_decision_step_stored_rc(MAIL_REPLY_APPROVE, &approve, sizeof approve),
                 EVTEST_OK);
    replies_refusal_decision_check_reject(test, MAIL_REPLY_REJECT_BAD_TRANSITION);
}

static void t_replies_refusal_approve_thread_without_inbound_refused_thread_unknown(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_approve approve;
    CHECK(test, replies_refusal_decision_seed_draft(1, 1, reply_id));
    CHECK(test, replies_refusal_decision_build_approve(reply_id, 9, &approve));
    CHECK(test, replies_refusal_decision_corrupt_thread(reply_id, false));
    CHECK_EQ_I64(test, replies_refusal_decision_step_stored_rc(MAIL_REPLY_APPROVE, &approve, sizeof approve),
                 EVTEST_OK);
    replies_refusal_decision_check_reject(test, MAIL_REPLY_REJECT_THREAD_UNKNOWN);
}

static void t_replies_refusal_approve_missing_thread_refused_thread_unknown(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_approve approve;
    CHECK(test, replies_refusal_decision_seed_draft(1, 1, reply_id));
    CHECK(test, replies_refusal_decision_build_approve(reply_id, 9, &approve));
    CHECK(test, replies_refusal_decision_corrupt_thread(reply_id, true));
    CHECK_EQ_I64(test, replies_refusal_decision_step_stored_rc(MAIL_REPLY_APPROVE, &approve, sizeof approve),
                 EVTEST_OK);
    replies_refusal_decision_check_reject(test, MAIL_REPLY_REJECT_THREAD_UNKNOWN);
}

static void t_replies_refusal_withdraw_reserved_nonzero_refused_by_layout(ctest_t *test) {
    mail_reply_withdraw withdraw;
    memset(&withdraw, 0, sizeof withdraw);
    withdraw.person = 1;
    withdraw.reserved[0] = 1;
    CHECK(test, replies_bench_open());
    replies_refusal_decision_save();
    CHECK_EQ_I64(test, replies_refusal_decision_step_stored_rc(MAIL_REPLY_WITHDRAW, &withdraw, sizeof withdraw),
                 EVTEST_INVALID);
    CHECK_EQ_U64(test, replies_bench_outputs(), 0);
    CHECK_EQ_MEM(test, &replies_refusal_decision_snapshot, sizeof replies_refusal_decision_snapshot,
                 replies_bench_book(), sizeof replies_refusal_decision_snapshot);
}

static void t_replies_refusal_withdraw_person_zero_refused_person_required(ctest_t *test) {
    mail_reply_withdraw withdraw;
    memset(&withdraw, 0, sizeof withdraw);
    withdraw.person = 0;
    CHECK(test, replies_bench_open());
    replies_refusal_decision_save();
    CHECK_EQ_I64(test, replies_refusal_decision_step_stored_rc(MAIL_REPLY_WITHDRAW, &withdraw, sizeof withdraw),
                 EVTEST_OK);
    replies_refusal_decision_check_reject(test, MAIL_REPLY_REJECT_PERSON_REQUIRED);
}

static void t_replies_refusal_withdraw_not_found_refused_not_found(ctest_t *test) {
    mail_reply_withdraw withdraw;
    memset(&withdraw, 0, sizeof withdraw);
    withdraw.person = 1;
    CHECK(test, replies_bench_open());
    replies_refusal_decision_save();
    CHECK_EQ_I64(test, replies_refusal_decision_step_stored_rc(MAIL_REPLY_WITHDRAW, &withdraw, sizeof withdraw),
                 EVTEST_OK);
    replies_refusal_decision_check_reject(test, MAIL_REPLY_REJECT_NOT_FOUND);
}

CTEST_SUITE("replies_refusal_decision",
            {"approve_reserved_nonzero_refused_by_layout", t_replies_refusal_approve_reserved_nonzero_refused_by_layout},
            {"approve_person_zero_refused_person_required", t_replies_refusal_approve_person_zero_refused_person_required},
            {"approve_revision_zero_refused_bad_input", t_replies_refusal_approve_revision_zero_refused_bad_input},
            {"approve_not_found_refused_not_found", t_replies_refusal_approve_not_found_refused_not_found},
            {"approve_disclosure_mismatch_refused_bad_input", t_replies_refusal_approve_disclosure_mismatch_refused_bad_input},
            {"approve_ready_refused_bad_transition", t_replies_refusal_approve_ready_refused_bad_transition},
            {"approve_thread_without_inbound_refused_thread_unknown", t_replies_refusal_approve_thread_without_inbound_refused_thread_unknown},
            {"approve_missing_thread_refused_thread_unknown", t_replies_refusal_approve_missing_thread_refused_thread_unknown},
            {"withdraw_reserved_nonzero_refused_by_layout", t_replies_refusal_withdraw_reserved_nonzero_refused_by_layout},
            {"withdraw_person_zero_refused_person_required", t_replies_refusal_withdraw_person_zero_refused_person_required},
            {"withdraw_not_found_refused_not_found", t_replies_refusal_withdraw_not_found_refused_not_found}
)
