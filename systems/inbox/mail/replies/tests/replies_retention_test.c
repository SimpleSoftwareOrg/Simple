#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/mail/replies/tests/replies_bench.h"

static const uint64_t REPLIES_RET_DAY = 86400;
static mail_replies_book replies_ret_snapshot;

static mail_reply_draft replies_ret_make_draft(uint32_t thread_num, uint32_t nonce_num,
                                               uint32_t text_num, uint8_t author_kind) {
    mail_reply_draft req;
    memset(&req, 0, sizeof req);
    replies_bench_id(req.thread_id, 0x7A, thread_num);
    replies_bench_hash(req.text_hash, 0xD4, text_num);
    replies_bench_id(req.nonce, 0xB2, nonce_num);
    req.text_bytes = 72;
    req.author_kind = author_kind;
    req.person = author_kind == MAIL_AUTHOR_PERSON ? 5U : 0U;
    return req;
}

static bool replies_ret_setup_draft(uint32_t thread_num, uint32_t nonce_num,
                                    uint8_t author_kind, uint8_t out_id[16]) {
    mail_reply_draft draft = replies_ret_make_draft(thread_num, nonce_num, nonce_num, author_kind);
    if (!mail_replies_derive_id(draft.thread_id, draft.nonce, out_id)) return false;
    return replies_bench_draft(&draft);
}

static bool replies_ret_approve_current(const uint8_t reply_id[16], uint32_t person) {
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

static bool replies_ret_rewrite_to(const uint8_t reply_id[16], uint32_t text_num, uint32_t person) {
    mail_reply_rewrite req;
    memset(&req, 0, sizeof req);
    memcpy(req.reply_id, reply_id, 16);
    replies_bench_hash(req.text_hash, 0xD4, text_num);
    req.text_bytes = 88;
    req.person = person;
    return replies_bench_rewrite(&req);
}

static void t_draft_stays_at_seven_days_minus_one_and_sweeps_at_seven_days(ctest_t *test) {
    uint8_t reply_id[16];
    uint8_t saved_hash[32];
    uint8_t zero_mark[32] = {0};
    mail_message_removed fact;
    CHECK(test, replies_bench_open() && replies_bench_seed_inbound(1, 1, 1, 1));
    CHECK(test, replies_ret_setup_draft(1, 1, MAIL_AUTHOR_MODEL, reply_id));
    memcpy(saved_hash, mail_replies_find(replies_bench_book(), reply_id)->text_hash, 32);
    replies_bench_advance_seconds(7U * REPLIES_RET_DAY - 1U);
    CHECK(test, replies_bench_tick());
    CHECK_EQ_U64(test, replies_bench_outputs(), 0);
    CHECK_EQ_U64(test, mail_replies_blob_fate(replies_bench_book(), saved_hash), 1);
    replies_bench_advance_seconds(1U);
    CHECK(test, replies_bench_tick());
    CHECK_EQ_U64(test, replies_bench_count_output(MAIL_MESSAGE_REMOVED), 1);
    memcpy(&fact, replies_bench_output_payload(0), sizeof fact);
    CHECK_EQ_MEM(test, fact.message_id, 16, reply_id, 16);
    CHECK_EQ_MEM(test, fact.blob_hash, 32, saved_hash, 32);
    CHECK_EQ_U64(test, fact.reason, 1);
    const mail_reply_slot *slot = mail_replies_find(replies_bench_book(), reply_id);
    CHECK_EQ_U64(test, slot->swept, 1);
    CHECK_EQ_MEM(test, slot->text_hash, 32, saved_hash, 32);
    CHECK_EQ_MEM(test, slot->recipient_mark_hash, 32, zero_mark, 32);
    CHECK_EQ_U64(test, slot->text_bytes, 72);
    CHECK_EQ_U64(test, slot->disclosure, 1);
    CHECK_EQ_U64(test, slot->disclosure_version, 1);
    CHECK_EQ_U64(test, mail_replies_blob_fate(replies_bench_book(), saved_hash), 2);
}

static void t_approved_stays_at_ninety_days_minus_one_and_sweeps_at_ninety_days(ctest_t *test) {
    uint8_t reply_id[16];
    uint8_t saved_hash[32];
    mail_message_removed fact;
    CHECK(test, replies_bench_open());
    CHECK(test, replies_bench_seed_inbound(1, 2, 2, 2));
    CHECK(test, replies_ret_setup_draft(2, 2, MAIL_AUTHOR_PERSON, reply_id));
    memcpy(saved_hash, mail_replies_find(replies_bench_book(), reply_id)->text_hash, 32);
    CHECK(test, replies_ret_approve_current(reply_id, 9));
    replies_bench_advance_seconds(90U * REPLIES_RET_DAY - 1U);
    CHECK(test, replies_bench_tick());
    CHECK_EQ_U64(test, replies_bench_outputs(), 0);
    CHECK_EQ_U64(test, mail_replies_blob_fate(replies_bench_book(), saved_hash), 1);
    replies_bench_advance_seconds(1U);
    CHECK(test, replies_bench_tick());
    CHECK_EQ_U64(test, replies_bench_count_output(MAIL_MESSAGE_REMOVED), 1);
    memcpy(&fact, replies_bench_output_payload(0), sizeof fact);
    CHECK_EQ_U64(test, fact.reason, 2);
    CHECK_EQ_U64(test, mail_replies_find(replies_bench_book(), reply_id)->swept, 1);
    CHECK_EQ_U64(test, mail_replies_blob_fate(replies_bench_book(), saved_hash), 2);
}

static void t_sent_reply_sweeps_at_earlier_approved_bound(ctest_t *test) {
    uint8_t reply_id[16];
    CHECK(test, replies_bench_open());
    CHECK(test, replies_bench_seed_inbound(1, 3, 3, 3));
    CHECK(test, replies_ret_setup_draft(3, 3, MAIL_AUTHOR_PERSON, reply_id));
    CHECK(test, replies_ret_approve_current(reply_id, 9));
    replies_bench_advance_seconds(3600U);
    CHECK(test, replies_bench_send_outcome_sent(reply_id, 30));
    replies_bench_advance_seconds(90U * REPLIES_RET_DAY - 3601U);
    CHECK(test, replies_bench_tick());
    CHECK_EQ_U64(test, replies_bench_outputs(), 0);
    replies_bench_advance_seconds(1U);
    CHECK(test, replies_bench_tick());
    CHECK_EQ_U64(test, replies_bench_count_output(MAIL_MESSAGE_REMOVED), 1);
    CHECK_EQ_U64(test, mail_replies_find(replies_bench_book(), reply_id)->swept, 1);
}

static bool replies_ret_seed_short_pair(uint8_t draft_id[16], uint8_t approved_id[16]) {
    bool done = replies_bench_open();
    done = done && replies_bench_fold_retention(4, 10, 2);
    done = done && replies_bench_seed_inbound(4, 4, 4, 4);
    done = done && replies_bench_seed_inbound(4, 14, 14, 14);
    done = done && replies_ret_setup_draft(4, 4, MAIL_AUTHOR_PERSON, draft_id);
    done = done && replies_ret_setup_draft(14, 5, MAIL_AUTHOR_PERSON, approved_id);
    return done && replies_ret_approve_current(approved_id, 8);
}

static void t_shortened_retention_sweeps_draft_and_approved_earlier(ctest_t *test) {
    uint8_t draft_id[16];
    uint8_t approved_id[16];
    CHECK(test, replies_ret_seed_short_pair(draft_id, approved_id));
    replies_bench_advance_seconds(2U * REPLIES_RET_DAY - 1U);
    CHECK(test, replies_bench_tick());
    CHECK_EQ_U64(test, replies_bench_outputs(), 0);
    replies_bench_advance_seconds(1U);
    CHECK(test, replies_bench_tick());
    CHECK_EQ_U64(test, replies_bench_count_output(MAIL_MESSAGE_REMOVED), 1);
    CHECK_EQ_U64(test, mail_replies_find(replies_bench_book(), draft_id)->swept, 1);
    CHECK_EQ_U64(test, mail_replies_find(replies_bench_book(), approved_id)->swept, 0);
    replies_bench_advance_seconds(8U * REPLIES_RET_DAY - 1U);
    CHECK(test, replies_bench_tick());
    CHECK_EQ_U64(test, replies_bench_outputs(), 0);
    replies_bench_advance_seconds(1U);
    CHECK(test, replies_bench_tick());
    CHECK_EQ_U64(test, mail_replies_find(replies_bench_book(), approved_id)->swept, 1);
}

static void t_retention_setting_cannot_lengthen_beyond_note(ctest_t *test) {
    uint8_t draft_id[16];
    uint8_t approved_id[16];
    CHECK(test, replies_bench_open());
    CHECK(test, replies_bench_fold_retention(5, 180, 30));
    CHECK(test, replies_bench_seed_inbound(5, 5, 5, 5));
    CHECK(test, replies_bench_seed_inbound(5, 15, 15, 15));
    CHECK(test, replies_ret_setup_draft(5, 6, MAIL_AUTHOR_PERSON, draft_id));
    CHECK(test, replies_ret_setup_draft(15, 7, MAIL_AUTHOR_PERSON, approved_id));
    CHECK(test, replies_ret_approve_current(approved_id, 8));
    replies_bench_advance_seconds(7U * REPLIES_RET_DAY);
    CHECK(test, replies_bench_tick());
    CHECK_EQ_U64(test, mail_replies_find(replies_bench_book(), draft_id)->swept, 1);
    CHECK_EQ_U64(test, mail_replies_find(replies_bench_book(), approved_id)->swept, 0);
    replies_bench_advance_seconds(83U * REPLIES_RET_DAY);
    CHECK(test, replies_bench_tick());
    CHECK_EQ_U64(test, mail_replies_find(replies_bench_book(), approved_id)->swept, 1);
}

static void t_superseded_draft_and_withdraw_sweep_at_once(ctest_t *test) {
    uint8_t first_id[16];
    uint8_t second_id[16];
    uint8_t third_id[16];
    uint8_t first_hash[32];
    uint8_t second_hash[32];
    CHECK(test, replies_bench_open());
    CHECK(test, replies_bench_seed_inbound(1, 6, 6, 6));
    CHECK(test, replies_ret_setup_draft(6, 10, MAIL_AUTHOR_PERSON, first_id));
    CHECK(test, replies_ret_setup_draft(6, 11, MAIL_AUTHOR_MODEL, second_id));
    CHECK(test, replies_ret_setup_draft(6, 12, MAIL_AUTHOR_PERSON, third_id));
    memcpy(first_hash, mail_replies_find(replies_bench_book(), first_id)->text_hash, 32);
    memcpy(second_hash, mail_replies_find(replies_bench_book(), second_id)->text_hash, 32);
    CHECK(test, replies_ret_approve_current(first_id, 7));
    CHECK_EQ_U64(test, replies_bench_count_output(MAIL_MESSAGE_REMOVED), 2);
    CHECK_EQ_U64(test, mail_replies_find(replies_bench_book(), second_id)->swept, 1);
    CHECK_EQ_U64(test, mail_replies_find(replies_bench_book(), third_id)->swept, 1);
    CHECK_EQ_U64(test, mail_replies_blob_fate(replies_bench_book(), second_hash), 2);
    CHECK_EQ_U64(test, mail_replies_blob_fate(replies_bench_book(), first_hash), 1);
    CHECK(test, replies_bench_withdraw(first_id, 7));
    CHECK_EQ_U64(test, replies_bench_count_output(MAIL_MESSAGE_REMOVED), 1);
    CHECK_EQ_U64(test, mail_replies_blob_fate(replies_bench_book(), first_hash), 2);
}

static void t_dropped_and_erased_thread_sweeps_draft_on_tick(ctest_t *test) {
    uint8_t msg_id[16];
    uint8_t draft_id[16];
    uint8_t erase_thread_id[16];
    uint8_t erase_draft_id[16];
    CHECK(test, replies_bench_open());
    CHECK(test, replies_bench_seed_inbound(1, 7, 70, 7));
    CHECK(test, replies_ret_setup_draft(7, 20, MAIL_AUTHOR_PERSON, draft_id));
    replies_bench_id(msg_id, 0x3C, 70);
    CHECK(test, replies_bench_fold_message_dropped(1, msg_id, 3));
    CHECK(test, replies_bench_tick());
    CHECK_EQ_U64(test, mail_replies_find(replies_bench_book(), draft_id)->swept, 1);
    CHECK(test, replies_bench_seed_inbound(1, 8, 80, 8));
    CHECK(test, replies_ret_setup_draft(8, 21, MAIL_AUTHOR_MODEL, erase_draft_id));
    replies_bench_id(erase_thread_id, 0x7A, 8);
    CHECK(test, replies_bench_fold_thread_erased(erase_thread_id, 1));
    CHECK(test, replies_bench_tick());
    CHECK_EQ_U64(test, mail_replies_find(replies_bench_book(), erase_draft_id)->swept, 1);
}

static void t_approval_and_rewrite_of_swept_draft_are_refused(ctest_t *test) {
    uint8_t reply_id[16];
    CHECK(test, replies_bench_open());
    CHECK(test, replies_bench_seed_inbound(1, 9, 9, 9));
    CHECK(test, replies_ret_setup_draft(9, 30, MAIL_AUTHOR_PERSON, reply_id));
    replies_bench_advance_seconds(7U * REPLIES_RET_DAY);
    CHECK(test, replies_bench_tick());
    CHECK(test, replies_ret_approve_current(reply_id, 5));
    CHECK_EQ_U64(test, replies_bench_last_reject(NULL), MAIL_REPLY_REJECT_BAD_TRANSITION);
    CHECK_EQ_U64(test, mail_replies_find(replies_bench_book(), reply_id)->state, 1);
    CHECK(test, replies_ret_rewrite_to(reply_id, 99, 5));
    CHECK_EQ_U64(test, replies_bench_last_reject(NULL), MAIL_REPLY_REJECT_BAD_TRANSITION);
}

static void t_disclosure_survives_rewrites_and_fresh_person_draft_has_none(ctest_t *test) {
    uint8_t model_id[16];
    uint8_t fresh_id[16];
    const mail_reply_slot *slot;
    mail_reply_approved approved;
    mail_reply_ready ready;
    CHECK(test, replies_bench_open());
    CHECK(test, replies_bench_seed_inbound(1, 10, 10, 10));
    CHECK(test, replies_ret_setup_draft(10, 40, MAIL_AUTHOR_MODEL, model_id));
    CHECK(test, replies_ret_rewrite_to(model_id, 101, 6));
    CHECK(test, replies_ret_rewrite_to(model_id, 102, 6));
    slot = mail_replies_find(replies_bench_book(), model_id);
    CHECK_EQ_U64(test, slot->disclosure, 1);
    CHECK_EQ_U64(test, slot->model_drafted, 1);
    CHECK_EQ_U64(test, slot->disclosure_version, 1);
    CHECK(test, replies_ret_approve_current(model_id, 6));
    memcpy(&approved, replies_bench_output_payload(0), sizeof approved);
    memcpy(&ready, replies_bench_output_payload(1), sizeof ready);
    CHECK_EQ_U64(test, approved.disclosure, 1);
    CHECK_EQ_U64(test, ready.disclosure, 1);
    CHECK(test, replies_bench_withdraw(model_id, 6));
    CHECK(test, replies_ret_setup_draft(10, 41, MAIL_AUTHOR_PERSON, fresh_id));
    slot = mail_replies_find(replies_bench_book(), fresh_id);
    CHECK_EQ_U64(test, slot->disclosure, 0);
    CHECK_EQ_U64(test, slot->model_drafted, 0);
    CHECK_EQ_U64(test, slot->disclosure_version, 0);
}

static void t_forged_rewrite_cannot_clear_disclosure(ctest_t *test) {
    uint8_t reply_id[16];
    mail_reply_revised forged;
    CHECK(test, replies_bench_open());
    CHECK(test, replies_bench_seed_inbound(1, 11, 11, 11));
    CHECK(test, replies_ret_setup_draft(11, 50, MAIL_AUTHOR_MODEL, reply_id));
    memset(&forged, 0, sizeof forged);
    memcpy(forged.reply_id, reply_id, 16);
    replies_bench_hash(forged.text_hash, 0xD4, 200);
    forged.revision = 2;
    forged.text_bytes = 55;
    forged.person = 7;
    forged.author_kind = MAIL_AUTHOR_PERSON;
    forged.disclosure = 0;
    CHECK(test, replies_bench_fold_stored(MAIL_REPLY_REWRITTEN, &forged, sizeof forged));
    CHECK_EQ_U64(test, mail_replies_find(replies_bench_book(), reply_id)->revision, 1);
    CHECK_EQ_U64(test, mail_replies_find(replies_bench_book(), reply_id)->disclosure, 1);
    CHECK_EQ_U64(test, mail_replies_find(replies_bench_book(), reply_id)->disclosure_version, 1);
}

static void t_shared_blob_stays_live_until_last_reply_swept(ctest_t *test) {
    mail_reply_draft first = replies_ret_make_draft(12, 60, 777, MAIL_AUTHOR_PERSON);
    mail_reply_draft second = replies_ret_make_draft(12, 61, 777, MAIL_AUTHOR_MODEL);
    uint8_t first_id[16];
    uint8_t second_id[16];
    CHECK(test, replies_bench_open());
    CHECK(test, replies_bench_seed_inbound(1, 12, 12, 12));
    CHECK(test, mail_replies_derive_id(first.thread_id, first.nonce, first_id));
    CHECK(test, mail_replies_derive_id(second.thread_id, second.nonce, second_id));
    CHECK(test, replies_bench_draft(&first));
    CHECK(test, replies_bench_draft(&second));
    CHECK(test, replies_bench_withdraw(first_id, 4));
    CHECK_EQ_U64(test, mail_replies_blob_fate(replies_bench_book(), first.text_hash), 1);
    replies_bench_advance_seconds(7U * REPLIES_RET_DAY);
    CHECK(test, replies_bench_tick());
    CHECK_EQ_U64(test, mail_replies_blob_fate(replies_bench_book(), first.text_hash), 2);
}

static bool replies_ret_seed_old_log_drafts(uint32_t count) {
    uint8_t mark[32];
    uint8_t thread_id[16];
    replies_bench_hash(mark, 0x5E, 99);
    replies_bench_id(thread_id, 0x7A, 13);
    if (!replies_bench_seed_inbound_at(1, 13, 13, mark)) return false;
    for (uint32_t index = 1; index <= count; index++) {
        mail_reply_drafted drafted;
        memset(&drafted, 0, sizeof drafted);
        replies_bench_id(drafted.reply_id, 0xCC, index);
        memcpy(drafted.thread_id, thread_id, 16);
        memcpy(drafted.recipient_mark_hash, mark, 32);
        replies_bench_hash(drafted.text_hash, 0xD8, index);
        drafted.created_utc = replies_bench_now_sec();
        drafted.text_bytes = 48;
        drafted.person = 0;
        drafted.channel = 1;
        drafted.author_kind = MAIL_AUTHOR_MODEL;
        drafted.disclosure = 1;
        if (!replies_bench_fold_stored(MAIL_REPLY_DRAFTED, &drafted, sizeof drafted)) return false;
    }
    return true;
}

static void t_old_log_folds_then_sweeps_bounded_at_32_per_tick(ctest_t *test) {
    CHECK(test, replies_bench_open());
    CHECK(test, replies_ret_seed_old_log_drafts(40));
    memcpy(&replies_ret_snapshot, replies_bench_book(), sizeof replies_ret_snapshot);
    CHECK(test, replies_bench_refold());
    CHECK_EQ_MEM(test, replies_bench_book(), sizeof replies_ret_snapshot,
                 &replies_ret_snapshot, sizeof replies_ret_snapshot);
    replies_bench_advance_seconds(7U * REPLIES_RET_DAY);
    CHECK(test, replies_bench_tick());
    CHECK_EQ_U64(test, replies_bench_count_output(MAIL_MESSAGE_REMOVED), 32);
    CHECK(test, replies_bench_tick());
    CHECK_EQ_U64(test, replies_bench_count_output(MAIL_MESSAGE_REMOVED), 8);
    CHECK(test, replies_bench_tick());
    CHECK_EQ_U64(test, replies_bench_outputs(), 0);
}

CTEST_SUITE("replies_retention",
            {"draft_stays_7d_minus_1_and_sweeps_at_7d",
             t_draft_stays_at_seven_days_minus_one_and_sweeps_at_seven_days},
            {"approved_stays_90d_minus_1_and_sweeps_at_90d",
             t_approved_stays_at_ninety_days_minus_one_and_sweeps_at_ninety_days},
            {"sent_reply_sweeps_at_earlier_approved_bound", t_sent_reply_sweeps_at_earlier_approved_bound},
            {"shortened_retention_sweeps_draft_and_approved",
             t_shortened_retention_sweeps_draft_and_approved_earlier},
            {"retention_setting_cannot_lengthen_beyond_note", t_retention_setting_cannot_lengthen_beyond_note},
            {"superseded_draft_and_withdraw_sweep_at_once", t_superseded_draft_and_withdraw_sweep_at_once},
            {"dropped_and_erased_thread_sweeps_draft_on_tick",
             t_dropped_and_erased_thread_sweeps_draft_on_tick},
            {"approval_and_rewrite_of_swept_draft_are_refused",
             t_approval_and_rewrite_of_swept_draft_are_refused},
            {"disclosure_survives_rewrites_fresh_person_none",
             t_disclosure_survives_rewrites_and_fresh_person_draft_has_none},
            {"forged_rewrite_cannot_clear_disclosure", t_forged_rewrite_cannot_clear_disclosure},
            {"shared_blob_stays_live_until_last_reply_swept", t_shared_blob_stays_live_until_last_reply_swept},
            {"old_log_folds_then_sweeps_bounded_at_32",
             t_old_log_folds_then_sweeps_bounded_at_32_per_tick})
