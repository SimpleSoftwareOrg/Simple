#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/mail/replies/tests/replies_bench.h"

static mail_reply_draft replies_policy_make_draft(uint32_t thread_num, uint32_t nonce_num,
                                                  uint32_t text_num, uint8_t author_kind) {
    mail_reply_draft req;
    memset(&req, 0, sizeof req);
    replies_bench_id(req.thread_id, 0x7A, thread_num);
    replies_bench_hash(req.text_hash, 0xD0, text_num);
    replies_bench_id(req.nonce, 0xA2, nonce_num);
    req.text_bytes = 80;
    req.author_kind = author_kind;
    req.person = author_kind == MAIL_AUTHOR_PERSON ? 4U : 0U;
    return req;
}

static bool replies_policy_approve_current(const uint8_t reply_id[16], uint32_t person) {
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

static bool replies_policy_setup_draft(uint32_t thread_num, uint32_t nonce_num,
                                       uint8_t author_kind, uint8_t out_id[16]) {
    mail_reply_draft draft = replies_policy_make_draft(thread_num, nonce_num, nonce_num, author_kind);
    if (!mail_replies_derive_id(draft.thread_id, draft.nonce, out_id)) return false;
    return replies_bench_draft(&draft);
}

static bool replies_policy_edit_text(const uint8_t reply_id[16], uint32_t text_num,
                                     uint8_t author_kind, uint32_t person) {
    mail_reply_edit edit;
    memset(&edit, 0, sizeof edit);
    memcpy(edit.reply_id, reply_id, 16);
    replies_bench_hash(edit.text_hash, 0xD0, text_num);
    edit.text_bytes = 90;
    edit.author_kind = author_kind;
    edit.person = person;
    return replies_bench_edit(&edit);
}

static void t_replies_window_allows_edge_minus_one_and_refuses_edge(ctest_t *test) {
    uint8_t first_id[16];
    uint8_t second_id[16];
    int64_t expected_close = (int64_t)REPLIES_BENCH_BASE_UTC + 86400;
    int64_t detail_utc = 0;
    CHECK(test, replies_bench_open());
    CHECK(test, replies_bench_set_window(1, 86400));
    CHECK(test, replies_bench_seed_inbound(1, 1, 10, 10));
    CHECK(test, replies_bench_seed_inbound(1, 10, 11, 11));
    CHECK(test, replies_policy_setup_draft(1, 1, MAIL_AUTHOR_PERSON, first_id));
    CHECK(test, replies_policy_setup_draft(10, 2, MAIL_AUTHOR_PERSON, second_id));
    replies_bench_advance_seconds(86399);
    CHECK(test, replies_policy_approve_current(first_id, 3));
    CHECK_EQ_U64(test, replies_bench_count_output(MAIL_REPLY_READY), 1);
    replies_bench_advance_seconds(1);
    CHECK(test, replies_policy_approve_current(second_id, 3));
    CHECK_EQ_U64(test, replies_bench_last_reject(&detail_utc), MAIL_REPLY_REJECT_WINDOW_CLOSED);
    CHECK_EQ_I64(test, detail_utc, expected_close);
    CHECK_EQ_U64(test, mail_replies_find(replies_bench_book(), second_id)->state, 1);
}

static void t_replies_window_zero_default_has_no_limit(ctest_t *test) {
    mail_reply_draft draft = replies_policy_make_draft(2, 1, 3, MAIL_AUTHOR_PERSON);
    uint8_t reply_id[16];
    CHECK(test, replies_bench_open());
    CHECK_EQ_U64(test, mail_replies_window_s(replies_bench_book(), 2), 0);
    CHECK(test, replies_bench_seed_inbound(2, 2, 20, 20));
    CHECK(test, mail_replies_derive_id(draft.thread_id, draft.nonce, reply_id));
    CHECK(test, replies_bench_draft(&draft));
    replies_bench_advance_seconds(400U * 86400U);
    CHECK(test, replies_policy_approve_current(reply_id, 6));
    CHECK_EQ_U64(test, replies_bench_count_output(MAIL_REPLY_READY), 1);
}

static void t_replies_new_inbound_reopens_answer_window(ctest_t *test) {
    mail_reply_draft draft = replies_policy_make_draft(3, 1, 4, MAIL_AUTHOR_PERSON);
    uint8_t reply_id[16];
    CHECK(test, replies_bench_open());
    CHECK(test, replies_bench_set_window(1, 3600));
    CHECK(test, replies_bench_seed_inbound(1, 3, 30, 30));
    CHECK(test, mail_replies_derive_id(draft.thread_id, draft.nonce, reply_id));
    CHECK(test, replies_bench_draft(&draft));
    replies_bench_advance_seconds(3600);
    CHECK(test, replies_policy_approve_current(reply_id, 3));
    CHECK_EQ_U64(test, replies_bench_last_reject(NULL), MAIL_REPLY_REJECT_WINDOW_CLOSED);
    CHECK(test, replies_bench_seed_inbound(1, 3, 31, 30));
    CHECK(test, replies_policy_approve_current(reply_id, 3));
    CHECK_EQ_U64(test, replies_bench_count_output(MAIL_REPLY_READY), 1);
}

static void t_replies_disclosure_sticky_on_edit_and_cleared_only_by_rewrite(ctest_t *test) {
    mail_reply_rewrite rewrite;
    uint8_t reply_id[16];
    const mail_reply_slot *slot;
    CHECK(test, replies_bench_open());
    CHECK(test, replies_bench_seed_inbound(1, 4, 40, 40));
    CHECK(test, replies_policy_setup_draft(4, 1, MAIL_AUTHOR_MODEL, reply_id));
    CHECK_EQ_U64(test, mail_replies_find(replies_bench_book(), reply_id)->disclosure, 1);
    CHECK(test, replies_policy_edit_text(reply_id, 6, MAIL_AUTHOR_PERSON, 7));
    slot = mail_replies_find(replies_bench_book(), reply_id);
    CHECK_EQ_U64(test, slot->disclosure, 1);
    memset(&rewrite, 0, sizeof rewrite);
    memcpy(rewrite.reply_id, reply_id, 16);
    memcpy(rewrite.text_hash, slot->text_hash, 32);
    rewrite.text_bytes = 90;
    rewrite.person = 7;
    CHECK(test, replies_bench_rewrite(&rewrite));
    CHECK_EQ_U64(test, replies_bench_last_reject(NULL), MAIL_REPLY_REJECT_SAME_HASH);
    replies_bench_hash(rewrite.text_hash, 0xD0, 7);
    CHECK(test, replies_bench_rewrite(&rewrite));
    slot = mail_replies_find(replies_bench_book(), reply_id);
    CHECK_EQ_U64(test, slot->disclosure, 1);
    CHECK_EQ_U64(test, slot->model_drafted, 1);
    CHECK_EQ_U64(test, slot->disclosure_version, 1);
    CHECK_EQ_U64(test, slot->author_kind, 1);
    CHECK_EQ_U64(test, slot->revision, 3);
}

static void t_replies_model_edit_sets_disclosure_and_forged_clear_ignored(ctest_t *test) {
    mail_reply_draft draft = replies_policy_make_draft(5, 1, 8, MAIL_AUTHOR_PERSON);
    mail_reply_edit edit;
    mail_reply_revised forged;
    uint8_t reply_id[16];
    CHECK(test, replies_bench_open());
    CHECK(test, replies_bench_seed_inbound(1, 5, 50, 50));
    CHECK(test, mail_replies_derive_id(draft.thread_id, draft.nonce, reply_id));
    CHECK(test, replies_bench_draft(&draft));
    CHECK_EQ_U64(test, mail_replies_find(replies_bench_book(), reply_id)->disclosure, 0);
    memset(&edit, 0, sizeof edit);
    memcpy(edit.reply_id, reply_id, 16);
    replies_bench_hash(edit.text_hash, 0xD0, 9);
    edit.text_bytes = 100;
    edit.author_kind = MAIL_AUTHOR_MODEL;
    edit.person = 0;
    CHECK(test, replies_bench_edit(&edit));
    CHECK_EQ_U64(test, mail_replies_find(replies_bench_book(), reply_id)->disclosure, 1);
    memset(&forged, 0, sizeof forged);
    memcpy(forged.reply_id, reply_id, 16);
    replies_bench_hash(forged.text_hash, 0xD0, 10);
    forged.revision = 3;
    forged.text_bytes = 100;
    forged.person = 7;
    forged.author_kind = MAIL_AUTHOR_PERSON;
    forged.disclosure = 0;
    CHECK(test, replies_bench_fold_stored(MAIL_REPLY_EDITED, &forged, sizeof forged));
    CHECK_EQ_U64(test, mail_replies_find(replies_bench_book(), reply_id)->disclosure, 1);
    CHECK_EQ_U64(test, mail_replies_find(replies_bench_book(), reply_id)->revision, 2);
}

static bool replies_policy_fold_forged_draft(const uint8_t thread_id[16], const uint8_t mark[32],
                                             const uint8_t forged_id[16]) {
    mail_reply_drafted forged;
    memset(&forged, 0, sizeof forged);
    memcpy(forged.reply_id, forged_id, 16);
    memcpy(forged.thread_id, thread_id, 16);
    memcpy(forged.recipient_mark_hash, mark, 32);
    replies_bench_hash(forged.text_hash, 0xD0, 13);
    forged.channel = 1;
    forged.author_kind = MAIL_AUTHOR_PERSON;
    forged.person = 9;
    return replies_bench_fold_stored(MAIL_REPLY_DRAFTED, &forged, sizeof forged);
}

static void t_replies_recipient_fixed_to_thread_mark_and_cannot_redirect(ctest_t *test) {
    uint8_t thread_id[16];
    uint8_t mark_one[32];
    uint8_t mark_two[32];
    uint8_t reply_id[16];
    uint8_t forged_id[16];
    const mail_reply_slot *slot;
    CHECK(test, replies_bench_open());
    replies_bench_id(thread_id, 0x7A, 6);
    replies_bench_hash(mark_one, 0x5E, 101);
    replies_bench_hash(mark_two, 0x5E, 202);
    CHECK(test, replies_bench_seed_inbound_at(1, 6, 60, mark_one));
    CHECK(test, replies_bench_seed_inbound_at(1, 7, 70, mark_two));
    CHECK(test, replies_bench_seed_inbound_at(1, 6, 61, mark_two));
    CHECK(test, replies_policy_setup_draft(6, 1, MAIL_AUTHOR_PERSON, reply_id));
    slot = mail_replies_find(replies_bench_book(), reply_id);
    CHECK_EQ_MEM(test, slot->recipient_mark_hash, 32, mark_one, 32);
    CHECK(test, replies_policy_approve_current(reply_id, 9));
    replies_bench_id(forged_id, 0xFE, 1);
    CHECK(test, replies_policy_fold_forged_draft(thread_id, mark_two, forged_id));
    CHECK(test, mail_replies_find(replies_bench_book(), forged_id) == NULL);
}

static bool replies_policy_fold_approved_for_ready(const mail_reply_draft *draft, const uint8_t reply_id[16]) {
    mail_reply_approved approved;
    memset(&approved, 0, sizeof approved);
    memcpy(approved.reply_id, reply_id, 16);
    memcpy(approved.approved_hash, draft->text_hash, 32);
    approved.revision = 1;
    approved.person = 4;
    approved.disclosure = 1;
    return replies_bench_fold_stored(MAIL_REPLY_APPROVED, &approved, sizeof approved);
}

static void t_replies_forged_ready_cannot_redirect_or_clear_disclosure(ctest_t *test) {
    mail_reply_draft draft = replies_policy_make_draft(8, 1, 14, MAIL_AUTHOR_MODEL);
    uint8_t mark_one[32];
    uint8_t mark_two[32];
    uint8_t reply_id[16];
    mail_reply_ready ready;
    CHECK(test, replies_bench_open());
    replies_bench_hash(mark_one, 0x5E, 301);
    replies_bench_hash(mark_two, 0x5E, 302);
    CHECK(test, replies_bench_seed_inbound_at(1, 8, 80, mark_one));
    CHECK(test, mail_replies_derive_id(draft.thread_id, draft.nonce, reply_id));
    CHECK(test, replies_bench_draft(&draft));
    CHECK(test, replies_policy_fold_approved_for_ready(&draft, reply_id));
    memset(&ready, 0, sizeof ready);
    memcpy(ready.reply_id, reply_id, 16);
    memcpy(ready.thread_id, draft.thread_id, 16);
    memcpy(ready.recipient_mark_hash, mark_two, 32);
    memcpy(ready.text_hash, draft.text_hash, 32);
    ready.revision = 1;
    ready.text_bytes = 80;
    ready.approved_by = 4;
    ready.channel = 1;
    ready.disclosure = 0;
    CHECK(test, replies_bench_fold_stored(MAIL_REPLY_READY, &ready, sizeof ready));
    CHECK_EQ_U64(test, mail_replies_find(replies_bench_book(), reply_id)->state, 2);
}

static bool replies_policy_draft_for_thread(const uint8_t thread_id[16], uint32_t nonce_num,
                                            uint8_t out_reply_id[16]) {
    mail_reply_draft req;
    memset(&req, 0, sizeof req);
    memcpy(req.thread_id, thread_id, 16);
    replies_bench_hash(req.text_hash, 0xD5, nonce_num);
    replies_bench_id(req.nonce, 0xA8, nonce_num);
    req.text_bytes = 40;
    req.author_kind = MAIL_AUTHOR_PERSON;
    req.person = 4;
    if (!mail_replies_derive_id(thread_id, req.nonce, out_reply_id)) return false;
    return replies_bench_draft(&req);
}

static void t_record_window_refuses_with_reason_17_when_channel_is_zero(ctest_t *test) {
    uint8_t thread_id[16];
    uint8_t reply_id[16];
    int64_t closes = (int64_t)REPLIES_BENCH_BASE_UTC + 3600;
    int64_t detail = 0;
    CHECK(test, replies_bench_open());
    CHECK(test, replies_bench_seed_receive(3, 1, 1, thread_id));
    CHECK(test, replies_bench_fold_window(3, 1, closes));
    CHECK(test, replies_policy_draft_for_thread(thread_id, 1, reply_id));
    replies_bench_advance_seconds(3600);
    CHECK(test, replies_policy_approve_current(reply_id, 4));
    CHECK_EQ_U64(test, replies_bench_last_reject(&detail), 17);
    CHECK_EQ_I64(test, detail, closes);
    CHECK(test, mail_replies_reason_text(17)[0] != '\0');
    CHECK(test, strcmp(mail_replies_reason_text(17), mail_replies_reason_text(12)) != 0);
}

static void t_earlier_channel_window_refuses_with_reason_12(ctest_t *test) {
    uint8_t thread_id[16];
    uint8_t reply_id[16];
    int64_t channel_close = (int64_t)REPLIES_BENCH_BASE_UTC + 1800;
    int64_t detail = 0;
    CHECK(test, replies_bench_open());
    CHECK(test, replies_bench_set_window(3, 1800));
    CHECK(test, replies_bench_seed_receive(3, 2, 2, thread_id));
    CHECK(test, replies_bench_fold_window(3, 2, (int64_t)REPLIES_BENCH_BASE_UTC + 7200));
    CHECK(test, replies_policy_draft_for_thread(thread_id, 2, reply_id));
    replies_bench_advance_seconds(1800);
    CHECK(test, replies_policy_approve_current(reply_id, 4));
    CHECK_EQ_U64(test, replies_bench_last_reject(&detail), 12);
    CHECK_EQ_I64(test, detail, channel_close);
}

static void t_later_inbound_moves_record_window_and_refold_keeps_it(ctest_t *test) {
    uint8_t thread_id[16];
    uint8_t reply_id[16];
    int64_t first_close = (int64_t)REPLIES_BENCH_BASE_UTC + 1000;
    int64_t second_close = (int64_t)REPLIES_BENCH_BASE_UTC + 5000;
    int64_t out_close = 0;
    CHECK(test, replies_bench_open());
    CHECK(test, replies_bench_seed_receive(3, 3, 3, thread_id));
    CHECK(test, replies_bench_fold_window(3, 3, first_close));
    replies_bench_advance_seconds(100);
    CHECK(test, replies_bench_seed_receive(3, 4, 3, thread_id));
    CHECK(test, replies_bench_fold_window(3, 4, second_close));
    CHECK(test, replies_bench_refold());
    CHECK(test, mail_replies_window_closes_utc(replies_bench_book(),
                                               mail_replies_find_thread(replies_bench_book(), thread_id),
                                               &out_close));
    CHECK_EQ_I64(test, out_close, second_close);
    CHECK(test, replies_policy_draft_for_thread(thread_id, 3, reply_id));
    replies_bench_advance_seconds(1500);
    CHECK(test, replies_policy_approve_current(reply_id, 4));
    CHECK_EQ_U64(test, replies_bench_count_output(MAIL_REPLY_READY), 1);
}

CTEST_SUITE("replies_policy",
            {"window_allows_edge_minus_one_and_refuses_edge", t_replies_window_allows_edge_minus_one_and_refuses_edge},
            {"window_zero_default_has_no_limit", t_replies_window_zero_default_has_no_limit},
            {"new_inbound_reopens_answer_window", t_replies_new_inbound_reopens_answer_window},
            {"disclosure_sticky_on_edit_and_cleared_only_by_rewrite",
             t_replies_disclosure_sticky_on_edit_and_cleared_only_by_rewrite},
            {"model_edit_sets_disclosure_and_forged_clear_ignored",
             t_replies_model_edit_sets_disclosure_and_forged_clear_ignored},
            {"recipient_fixed_to_thread_mark_and_cannot_redirect",
             t_replies_recipient_fixed_to_thread_mark_and_cannot_redirect},
            {"forged_ready_cannot_redirect_or_clear_disclosure",
             t_replies_forged_ready_cannot_redirect_or_clear_disclosure},
            {"record_window_refuses_with_reason_17_when_channel_is_zero",
             t_record_window_refuses_with_reason_17_when_channel_is_zero},
            {"earlier_channel_window_refuses_with_reason_12",
             t_earlier_channel_window_refuses_with_reason_12},
            {"later_inbound_moves_record_window_and_refold_keeps_it",
             t_later_inbound_moves_record_window_and_refold_keeps_it})
