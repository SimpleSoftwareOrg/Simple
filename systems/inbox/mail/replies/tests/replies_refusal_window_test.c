#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/mail/replies/tests/replies_bench.h"

static mail_replies_book replies_refusal_window_snapshot;

static evtest_rc replies_refusal_window_step_stored_rc(uint16_t kind, const void *payload, uint32_t length) {
    evtest_event event = {.kind = kind, .len = length, .payload = payload,
                          .time_us = replies_bench_now_sec() * 1000000, .stored = true};
    return evtest_kit_step(replies_bench_kit(), &event);
}

static void replies_refusal_window_save(void) {
    memcpy(&replies_refusal_window_snapshot, replies_bench_book(), sizeof replies_refusal_window_snapshot);
}

static void replies_refusal_window_check_reject(ctest_t *test, uint8_t code) {
    CHECK_EQ_U64(test, replies_bench_outputs(), 1);
    CHECK_EQ_U64(test, replies_bench_output_kind(0), MAIL_REPLY_REJECTED);
    CHECK_EQ_U64(test, replies_bench_last_reject(NULL), code);
    replies_refusal_window_snapshot.rejected_count += 1U;
    CHECK_EQ_MEM(test, &replies_refusal_window_snapshot, sizeof replies_refusal_window_snapshot,
                 replies_bench_book(), sizeof replies_refusal_window_snapshot);
}

static mail_reply_draft replies_refusal_window_make_draft(uint32_t thread_num, uint32_t nonce_num) {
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

static bool replies_refusal_window_seed_draft(uint32_t thread_num, uint32_t nonce_num, uint8_t out_id[16]) {
    mail_reply_draft draft = replies_refusal_window_make_draft(thread_num, nonce_num);
    if (!replies_bench_open()) return false;
    if (!replies_bench_seed_inbound(1, thread_num, nonce_num, thread_num)) return false;
    if (!mail_replies_derive_id(draft.thread_id, draft.nonce, out_id)) return false;
    return replies_bench_draft(&draft);
}

static void t_replies_refusal_resolve_reserved_nonzero_refused_by_layout(ctest_t *test) {
    mail_reply_resolve_unknown resolve;
    memset(&resolve, 0, sizeof resolve);
    resolve.person = 1;
    resolve.resolution = MAIL_RESOLVE_SENT;
    resolve.reserved[0] = 1;
    CHECK(test, replies_bench_open());
    replies_refusal_window_save();
    CHECK_EQ_I64(test, replies_refusal_window_step_stored_rc(MAIL_REPLY_RESOLVE_UNKNOWN, &resolve, sizeof resolve),
                 EVTEST_INVALID);
    CHECK_EQ_U64(test, replies_bench_outputs(), 0);
    CHECK_EQ_MEM(test, &replies_refusal_window_snapshot, sizeof replies_refusal_window_snapshot,
                 replies_bench_book(), sizeof replies_refusal_window_snapshot);
}

static void t_replies_refusal_resolve_person_zero_refused_person_required(ctest_t *test) {
    mail_reply_resolve_unknown resolve;
    memset(&resolve, 0, sizeof resolve);
    resolve.person = 0;
    resolve.resolution = MAIL_RESOLVE_SENT;
    CHECK(test, replies_bench_open());
    replies_refusal_window_save();
    CHECK_EQ_I64(test, replies_refusal_window_step_stored_rc(MAIL_REPLY_RESOLVE_UNKNOWN, &resolve, sizeof resolve),
                 EVTEST_OK);
    replies_refusal_window_check_reject(test, MAIL_REPLY_REJECT_PERSON_REQUIRED);
}

static void t_replies_refusal_resolve_resolution_zero_refused_bad_input(ctest_t *test) {
    mail_reply_resolve_unknown resolve;
    memset(&resolve, 0, sizeof resolve);
    resolve.person = 1;
    resolve.resolution = 0;
    CHECK(test, replies_bench_open());
    replies_refusal_window_save();
    CHECK_EQ_I64(test, replies_refusal_window_step_stored_rc(MAIL_REPLY_RESOLVE_UNKNOWN, &resolve, sizeof resolve),
                 EVTEST_OK);
    replies_refusal_window_check_reject(test, MAIL_REPLY_REJECT_BAD_INPUT);
}

static void t_replies_refusal_resolve_not_found_refused_not_found(ctest_t *test) {
    mail_reply_resolve_unknown resolve;
    memset(&resolve, 0, sizeof resolve);
    replies_bench_hash(resolve.far_id_hash, 0xF2, 1);
    resolve.person = 1;
    resolve.resolution = MAIL_RESOLVE_SENT;
    CHECK(test, replies_bench_open());
    replies_refusal_window_save();
    CHECK_EQ_I64(test, replies_refusal_window_step_stored_rc(MAIL_REPLY_RESOLVE_UNKNOWN, &resolve, sizeof resolve),
                 EVTEST_OK);
    replies_refusal_window_check_reject(test, MAIL_REPLY_REJECT_NOT_FOUND);
}

static void t_replies_refusal_resolve_drafted_refused_bad_transition(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_resolve_unknown resolve;
    CHECK(test, replies_refusal_window_seed_draft(1, 1, reply_id));
    memset(&resolve, 0, sizeof resolve);
    memcpy(resolve.reply_id, reply_id, MAIL_ID_BYTES);
    replies_bench_hash(resolve.far_id_hash, 0xF2, 1);
    resolve.person = 1;
    resolve.resolution = MAIL_RESOLVE_SENT;
    replies_refusal_window_save();
    CHECK_EQ_I64(test, replies_refusal_window_step_stored_rc(MAIL_REPLY_RESOLVE_UNKNOWN, &resolve, sizeof resolve),
                 EVTEST_OK);
    replies_refusal_window_check_reject(test, MAIL_REPLY_REJECT_BAD_TRANSITION);
}

static void t_replies_refusal_set_window_reserved_nonzero_refused_by_layout(ctest_t *test) {
    mail_answer_window_set window;
    memset(&window, 0, sizeof window);
    window.channel = 1;
    window.reserved[0] = 1;
    CHECK(test, replies_bench_open());
    replies_refusal_window_save();
    CHECK_EQ_I64(test, replies_refusal_window_step_stored_rc(MAIL_SET_ANSWER_WINDOW, &window, sizeof window),
                 EVTEST_INVALID);
    CHECK_EQ_U64(test, replies_bench_outputs(), 0);
    CHECK_EQ_MEM(test, &replies_refusal_window_snapshot, sizeof replies_refusal_window_snapshot,
                 replies_bench_book(), sizeof replies_refusal_window_snapshot);
}

static void t_replies_refusal_set_window_channel_zero_refused_bad_channel(ctest_t *test) {
    mail_answer_window_set window;
    memset(&window, 0, sizeof window);
    window.channel = 0;
    CHECK(test, replies_bench_open());
    replies_refusal_window_save();
    CHECK_EQ_I64(test, replies_refusal_window_step_stored_rc(MAIL_SET_ANSWER_WINDOW, &window, sizeof window),
                 EVTEST_OK);
    replies_refusal_window_check_reject(test, MAIL_REPLY_REJECT_BAD_CHANNEL);
}

static void t_replies_refusal_set_window_channel_above_max_refused_bad_channel(ctest_t *test) {
    mail_answer_window_set window;
    memset(&window, 0, sizeof window);
    window.channel = 17;
    CHECK(test, replies_bench_open());
    replies_refusal_window_save();
    CHECK_EQ_I64(test, replies_refusal_window_step_stored_rc(MAIL_SET_ANSWER_WINDOW, &window, sizeof window),
                 EVTEST_OK);
    replies_refusal_window_check_reject(test, MAIL_REPLY_REJECT_BAD_CHANNEL);
}

static void t_replies_refusal_set_window_above_max_refused_bad_window(ctest_t *test) {
    mail_answer_window_set window;
    memset(&window, 0, sizeof window);
    window.channel = 1;
    window.window_s = 31536001;
    CHECK(test, replies_bench_open());
    replies_refusal_window_save();
    CHECK_EQ_I64(test, replies_refusal_window_step_stored_rc(MAIL_SET_ANSWER_WINDOW, &window, sizeof window),
                 EVTEST_OK);
    replies_refusal_window_check_reject(test, MAIL_REPLY_REJECT_BAD_WINDOW);
}

static void t_replies_refusal_reply_sent_reserved_nonzero_refused_by_layout(ctest_t *test) {
    mail_reply_sent sent;
    memset(&sent, 0, sizeof sent);
    replies_bench_hash(sent.far_id_hash, 0xF3, 1);
    sent.reserved[0] = 1;
    CHECK(test, replies_bench_open());
    replies_refusal_window_save();
    CHECK_EQ_I64(test, replies_refusal_window_step_stored_rc(MAIL_REPLY_SENT, &sent, sizeof sent), EVTEST_INVALID);
    CHECK_EQ_U64(test, replies_bench_outputs(), 0);
    CHECK_EQ_MEM(test, &replies_refusal_window_snapshot, sizeof replies_refusal_window_snapshot,
                 replies_bench_book(), sizeof replies_refusal_window_snapshot);
}

static void t_replies_refusal_reply_sent_zero_far_hash_refused_bad_hash(ctest_t *test) {
    mail_reply_sent sent;
    memset(&sent, 0, sizeof sent);
    CHECK(test, replies_bench_open());
    replies_refusal_window_save();
    CHECK_EQ_I64(test, replies_refusal_window_step_stored_rc(MAIL_REPLY_SENT, &sent, sizeof sent), EVTEST_OK);
    replies_refusal_window_check_reject(test, MAIL_REPLY_REJECT_BAD_HASH);
}

static void t_replies_refusal_reply_sent_not_found_refused_not_found(ctest_t *test) {
    mail_reply_sent sent;
    memset(&sent, 0, sizeof sent);
    replies_bench_hash(sent.far_id_hash, 0xF3, 1);
    CHECK(test, replies_bench_open());
    replies_refusal_window_save();
    CHECK_EQ_I64(test, replies_refusal_window_step_stored_rc(MAIL_REPLY_SENT, &sent, sizeof sent), EVTEST_OK);
    replies_refusal_window_check_reject(test, MAIL_REPLY_REJECT_NOT_FOUND);
}

static void t_replies_refusal_reply_sent_drafted_refused_bad_transition(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_sent sent;
    CHECK(test, replies_refusal_window_seed_draft(1, 1, reply_id));
    memset(&sent, 0, sizeof sent);
    memcpy(sent.reply_id, reply_id, MAIL_ID_BYTES);
    replies_bench_hash(sent.far_id_hash, 0xF3, 1);
    sent.sent_utc = replies_bench_now_sec();
    replies_refusal_window_save();
    CHECK_EQ_I64(test, replies_refusal_window_step_stored_rc(MAIL_REPLY_SENT, &sent, sizeof sent), EVTEST_OK);
    replies_refusal_window_check_reject(test, MAIL_REPLY_REJECT_BAD_TRANSITION);
}

CTEST_SUITE("replies_refusal_window",
            {"resolve_reserved_nonzero_refused_by_layout", t_replies_refusal_resolve_reserved_nonzero_refused_by_layout},
            {"resolve_person_zero_refused_person_required", t_replies_refusal_resolve_person_zero_refused_person_required},
            {"resolve_resolution_zero_refused_bad_input", t_replies_refusal_resolve_resolution_zero_refused_bad_input},
            {"resolve_not_found_refused_not_found", t_replies_refusal_resolve_not_found_refused_not_found},
            {"resolve_drafted_refused_bad_transition", t_replies_refusal_resolve_drafted_refused_bad_transition},
            {"set_window_reserved_nonzero_refused_by_layout", t_replies_refusal_set_window_reserved_nonzero_refused_by_layout},
            {"set_window_channel_zero_refused_bad_channel", t_replies_refusal_set_window_channel_zero_refused_bad_channel},
            {"set_window_channel_above_max_refused_bad_channel", t_replies_refusal_set_window_channel_above_max_refused_bad_channel},
            {"set_window_above_max_refused_bad_window", t_replies_refusal_set_window_above_max_refused_bad_window},
            {"reply_sent_reserved_nonzero_refused_by_layout", t_replies_refusal_reply_sent_reserved_nonzero_refused_by_layout},
            {"reply_sent_zero_far_hash_refused_bad_hash", t_replies_refusal_reply_sent_zero_far_hash_refused_bad_hash},
            {"reply_sent_not_found_refused_not_found", t_replies_refusal_reply_sent_not_found_refused_not_found},
            {"reply_sent_drafted_refused_bad_transition", t_replies_refusal_reply_sent_drafted_refused_bad_transition}
)
