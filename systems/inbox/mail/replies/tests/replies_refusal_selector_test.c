#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/mail/replies/tests/replies_bench.h"

static mail_replies_book replies_refusal_selector_snapshot;

static mail_replies_book *replies_refusal_selector_preset(void) {
    memcpy(&replies_refusal_selector_snapshot, replies_bench_book(), sizeof replies_refusal_selector_snapshot);
    return &replies_refusal_selector_snapshot;
}

static bool replies_refusal_selector_apply(const mail_replies_book *book) {
    return evtest_kit_preset(replies_bench_kit(), "mail.replies", book, sizeof *book) == EVTEST_OK;
}

static void t_replies_refusal_selector_find_null_and_unknown_return_null(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES] = {0};
    CHECK(test, replies_bench_open());
    CHECK(test, mail_replies_find(NULL, reply_id) == NULL);
    CHECK(test, mail_replies_find(replies_bench_book(), NULL) == NULL);
    CHECK(test, mail_replies_find(replies_bench_book(), reply_id) == NULL);
}

static void t_replies_refusal_selector_find_thread_null_and_unknown_return_null(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES] = {0};
    CHECK(test, replies_bench_open());
    CHECK(test, mail_replies_find_thread(NULL, thread_id) == NULL);
    CHECK(test, mail_replies_find_thread(replies_bench_book(), NULL) == NULL);
    CHECK(test, mail_replies_find_thread(replies_bench_book(), thread_id) == NULL);
}

static void t_replies_refusal_selector_in_flight_null_and_unknown_return_null(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES] = {0};
    CHECK(test, replies_bench_open());
    CHECK(test, mail_replies_in_flight(NULL, thread_id) == NULL);
    CHECK(test, mail_replies_in_flight(replies_bench_book(), NULL) == NULL);
    CHECK(test, mail_replies_in_flight(replies_bench_book(), thread_id) == NULL);
}

static void t_replies_refusal_selector_waiting_approval_null_and_zero_return_zero(ctest_t *test) {
    const mail_reply_slot *listed[1];
    CHECK(test, replies_bench_open());
    CHECK_EQ_U64(test, mail_replies_waiting_approval(NULL, listed, 1), 0);
    CHECK_EQ_U64(test, mail_replies_waiting_approval(replies_bench_book(), NULL, 1), 0);
    CHECK_EQ_U64(test, mail_replies_waiting_approval(replies_bench_book(), listed, 0), 0);
}

static void t_replies_refusal_selector_for_thread_null_and_zero_return_zero(ctest_t *test) {
    const mail_reply_slot *listed[1];
    uint8_t thread_id[MAIL_ID_BYTES] = {0};
    CHECK(test, replies_bench_open());
    CHECK_EQ_U64(test, mail_replies_for_thread(NULL, thread_id, listed, 1), 0);
    CHECK_EQ_U64(test, mail_replies_for_thread(replies_bench_book(), NULL, listed, 1), 0);
    CHECK_EQ_U64(test, mail_replies_for_thread(replies_bench_book(), thread_id, NULL, 1), 0);
    CHECK_EQ_U64(test, mail_replies_for_thread(replies_bench_book(), thread_id, listed, 0), 0);
}

static void t_replies_refusal_selector_removal_queue_null_and_zero_return_zero(ctest_t *test) {
    mail_reply_removal_item queue[1];
    CHECK(test, replies_bench_open());
    CHECK_EQ_U64(test, mail_replies_removal_queue(NULL, 0, queue, 1), 0);
    CHECK_EQ_U64(test, mail_replies_removal_queue(replies_bench_book(), 0, NULL, 1), 0);
    CHECK_EQ_U64(test, mail_replies_removal_queue(replies_bench_book(), 0, queue, 0), 0);
}

static void t_replies_refusal_selector_blob_fate_null_and_zero_return_unknown(ctest_t *test) {
    uint8_t hash[MAIL_HASH_BYTES] = {0};
    CHECK(test, replies_bench_open());
    CHECK_EQ_U64(test, mail_replies_blob_fate(NULL, hash), MAIL_REPLIES_FATE_UNKNOWN);
    CHECK_EQ_U64(test, mail_replies_blob_fate(replies_bench_book(), NULL), MAIL_REPLIES_FATE_UNKNOWN);
    CHECK_EQ_U64(test, mail_replies_blob_fate(replies_bench_book(), hash), MAIL_REPLIES_FATE_UNKNOWN);
}

static void t_replies_refusal_selector_window_s_null_and_bad_channel_return_default(ctest_t *test) {
    CHECK(test, replies_bench_open());
    CHECK_EQ_U64(test, mail_replies_window_s(NULL, 1), MAIL_REPLIES_WINDOW_DEFAULT_S);
    CHECK_EQ_U64(test, mail_replies_window_s(replies_bench_book(), 0), MAIL_REPLIES_WINDOW_DEFAULT_S);
    CHECK_EQ_U64(test, mail_replies_window_s(replies_bench_book(), 17), MAIL_REPLIES_WINDOW_DEFAULT_S);
    CHECK(test, replies_bench_set_window(1, 3600));
    CHECK_EQ_U64(test, mail_replies_window_s(replies_bench_book(), 1), 3600);
    CHECK_EQ_U64(test, mail_replies_window_s(replies_bench_book(), 17), MAIL_REPLIES_WINDOW_DEFAULT_S);
}

static void t_replies_refusal_selector_window_s_above_max_clamped(ctest_t *test) {
    mail_replies_book *book;
    CHECK(test, replies_bench_open());
    book = replies_refusal_selector_preset();
    book->windows[0].window_s = 31536001;
    book->windows[0].configured = 1U;
    CHECK(test, replies_refusal_selector_apply(book));
    CHECK_EQ_U64(test, mail_replies_window_s(replies_bench_book(), 1), MAIL_ANSWER_WINDOW_MAX_S);
}

static void t_replies_refusal_selector_window_closes_null_or_no_window_returns_false(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    int64_t closes = 1234;
    const mail_reply_thread_slot *thread;
    CHECK(test, replies_bench_open());
    CHECK(test, !mail_replies_window_closes_utc(NULL, NULL, &closes));
    CHECK(test, replies_bench_seed_inbound(1, 1, 1, 1));
    replies_bench_id(thread_id, 0x7A, 1);
    thread = mail_replies_find_thread(replies_bench_book(), thread_id);
    CHECK(test, !mail_replies_window_closes_utc(replies_bench_book(), NULL, &closes));
    CHECK(test, !mail_replies_window_closes_utc(replies_bench_book(), thread, &closes));
    CHECK_EQ_I64(test, closes, 1234);
}

static void t_replies_refusal_selector_window_closes_without_inbound_returns_false(ctest_t *test) {
    mail_thread_opened opened;
    uint8_t thread_id[MAIL_ID_BYTES];
    const mail_reply_thread_slot *thread;
    int64_t closes = 1234;
    memset(&opened, 0, sizeof opened);
    replies_bench_id(opened.thread_id, 0x7A, 2);
    opened.opened_utc = replies_bench_now_sec();
    opened.channel = 1;
    CHECK(test, replies_bench_open());
    CHECK(test, replies_bench_fold_stored(MAIL_THREAD_OPENED, &opened, sizeof opened));
    replies_bench_id(thread_id, 0x7A, 2);
    thread = mail_replies_find_thread(replies_bench_book(), thread_id);
    CHECK(test, !mail_replies_window_closes_utc(replies_bench_book(), thread, &closes));
    CHECK_EQ_I64(test, closes, 1234);
}

static void t_replies_refusal_selector_deadline_null_returns_max(ctest_t *test) {
    uint8_t reason = 99;
    CHECK(test, replies_bench_open());
    CHECK_EQ_I64(test, mail_replies_deadline(NULL, NULL, &reason), INT64_MAX);
    CHECK_EQ_U64(test, reason, 99);
    CHECK_EQ_I64(test, mail_replies_deadline(replies_bench_book(), NULL, &reason), INT64_MAX);
    CHECK_EQ_U64(test, reason, 99);
}

CTEST_SUITE("replies_refusal_selector",
            {"find_null_and_unknown_return_null", t_replies_refusal_selector_find_null_and_unknown_return_null},
            {"find_thread_null_and_unknown_return_null",
             t_replies_refusal_selector_find_thread_null_and_unknown_return_null},
            {"in_flight_null_and_unknown_return_null",
             t_replies_refusal_selector_in_flight_null_and_unknown_return_null},
            {"waiting_approval_null_and_zero_return_zero",
             t_replies_refusal_selector_waiting_approval_null_and_zero_return_zero},
            {"for_thread_null_and_zero_return_zero",
             t_replies_refusal_selector_for_thread_null_and_zero_return_zero},
            {"removal_queue_null_and_zero_return_zero",
             t_replies_refusal_selector_removal_queue_null_and_zero_return_zero},
            {"blob_fate_null_and_zero_return_unknown",
             t_replies_refusal_selector_blob_fate_null_and_zero_return_unknown},
            {"window_s_null_and_bad_channel_return_default",
             t_replies_refusal_selector_window_s_null_and_bad_channel_return_default},
            {"window_s_above_max_clamped", t_replies_refusal_selector_window_s_above_max_clamped},
            {"window_closes_null_or_no_window_returns_false",
             t_replies_refusal_selector_window_closes_null_or_no_window_returns_false},
            {"window_closes_without_inbound_returns_false",
             t_replies_refusal_selector_window_closes_without_inbound_returns_false},
            {"deadline_null_returns_max", t_replies_refusal_selector_deadline_null_returns_max})
