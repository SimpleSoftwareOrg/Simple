#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/mail/waiting_summary/tests/waiting_summary_bench.h"

static const int64_t WAITING_SUMMARY_TEST_BASE = 1769940000;
static const uint32_t WAITING_SUMMARY_TEST_DAY = 86400U;
static mail_replies_book waiting_summary_test_replies;
static waiting_summary_bench waiting_summary_day_bench;
static waiting_summary_bench_message waiting_summary_day_messages[3];
static uint8_t waiting_summary_day_reply_id[MAIL_ID_BYTES];

static mail_waiting_summary waiting_summary_make(uint32_t waiting_count, int64_t oldest_utc,
                                                 uint32_t replies_count) {
    mail_waiting_summary summary = {.oldest_received_utc = oldest_utc, .waiting_count = waiting_count,
                                    .replies_pending_count = replies_count};
    return summary;
}

static void waiting_summary_check(ctest_t *test, const waiting_summary_bench *bench,
                                  const mail_waiting_summary *expected, uint64_t emitted) {
    mail_waiting_summary actual;
    mail_waiting_for_posting posted;
    CHECK_EQ_U64(test, waiting_summary_bench_output_count(bench, MAIL_WAITING_SUMMARY), emitted);
    CHECK_EQ_U64(test, waiting_summary_bench_output_count(bench, MAIL_WAITING_FOR_POSTING), emitted);
    if (emitted == 0U) return;
    CHECK(test, waiting_summary_bench_output_summary(bench, &actual));
    CHECK(test, waiting_summary_bench_posted_summary(bench, &posted));
    CHECK_EQ_U64(test, actual.waiting_count, expected->waiting_count);
    CHECK_EQ_I64(test, actual.oldest_received_utc, expected->oldest_received_utc);
    CHECK_EQ_U64(test, actual.replies_pending_count, expected->replies_pending_count);
    CHECK_EQ_U64(test, posted.waiting_count, expected->waiting_count);
    CHECK_EQ_I64(test, posted.oldest_received_utc, expected->oldest_received_utc);
    CHECK_EQ_U64(test, posted.replies_pending_count, expected->replies_pending_count);
}

static void waiting_summary_day_early(ctest_t *test, uint32_t hour, int64_t now) {
    if (hour == 1U) CHECK(test, waiting_summary_bench_receive(&waiting_summary_day_bench, now, 1U,
                                                              &waiting_summary_day_messages[0]));
    else if (hour == 2U) CHECK(test, waiting_summary_bench_mark(&waiting_summary_day_bench, now, MAIL_MARK_SEEN,
                                                                waiting_summary_day_messages[0].message_id));
    else if (hour == 3U) CHECK(test, waiting_summary_bench_receive(&waiting_summary_day_bench, now, 2U,
                                                                   &waiting_summary_day_messages[1]));
    else if (hour == 4U) CHECK(test, waiting_summary_bench_mark(&waiting_summary_day_bench, now, MAIL_MARK_ANSWERED,
                                                                waiting_summary_day_messages[0].message_id));
}

static void waiting_summary_day_reply(ctest_t *test, uint32_t hour, int64_t now) {
    if (hour == 5U) {
        CHECK(test, waiting_summary_bench_draft_reply(&waiting_summary_day_bench, now,
                                                      waiting_summary_day_messages[1].thread_id, 0x33U));
    } else if (hour == 6U) {
        CHECK(test, waiting_summary_bench_reply_id(waiting_summary_day_messages[1].thread_id, 0x33U,
                                                   waiting_summary_day_reply_id));
        CHECK(test, waiting_summary_bench_approve_reply(&waiting_summary_day_bench, now,
                                                        waiting_summary_day_reply_id, 0x33U));
    } else if (hour == 7U) {
        CHECK(test, waiting_summary_bench_reply_unknown(&waiting_summary_day_bench, now,
                                                        waiting_summary_day_reply_id, 1U));
    } else if (hour == 8U) {
        CHECK(test, waiting_summary_bench_resolve_unknown(&waiting_summary_day_bench, now,
                                                          waiting_summary_day_reply_id, MAIL_RESOLVE_SENT));
    }
}

static void waiting_summary_day_late(ctest_t *test, uint32_t hour, int64_t now) {
    if (hour == 9U) CHECK(test, waiting_summary_bench_receive(&waiting_summary_day_bench, now, 3U,
                                                              &waiting_summary_day_messages[2]));
    else if (hour == 10U) CHECK(test, waiting_summary_bench_mark(&waiting_summary_day_bench, now, MAIL_MARK_DROPPED,
                                                                 waiting_summary_day_messages[2].message_id));
}

static void waiting_summary_day_act(ctest_t *test, uint32_t hour, int64_t now) {
    if (hour >= 1U && hour <= 4U) waiting_summary_day_early(test, hour, now);
    else if (hour >= 5U && hour <= 8U) waiting_summary_day_reply(test, hour, now);
    else if (hour >= 9U && hour <= 10U) waiting_summary_day_late(test, hour, now);
}

static void t_new_seen_answered_counts(ctest_t *test) {
    static waiting_summary_bench bench;
    waiting_summary_bench_message first;
    mail_waiting_summary expected = waiting_summary_make(0, 0, 0);
    CHECK(test, waiting_summary_bench_open(&bench));
    CHECK(test, waiting_summary_bench_start(&bench, WAITING_SUMMARY_TEST_BASE));
    CHECK(test, waiting_summary_bench_tick(&bench, WAITING_SUMMARY_TEST_BASE));
    waiting_summary_check(test, &bench, &expected, 1);
    CHECK(test, waiting_summary_bench_receive(&bench, WAITING_SUMMARY_TEST_BASE + 5, 1, &first));
    CHECK(test, waiting_summary_bench_mark(&bench, WAITING_SUMMARY_TEST_BASE + 6, MAIL_MARK_SEEN, first.message_id));
    CHECK(test, waiting_summary_bench_tick(&bench, WAITING_SUMMARY_TEST_BASE + 60));
    expected = waiting_summary_make(1, WAITING_SUMMARY_TEST_BASE + 5, 0);
    waiting_summary_check(test, &bench, &expected, 1);
    CHECK(test, waiting_summary_bench_mark(&bench, WAITING_SUMMARY_TEST_BASE + 61, MAIL_MARK_ANSWERED,
                                           first.message_id));
    CHECK(test, waiting_summary_bench_tick(&bench, WAITING_SUMMARY_TEST_BASE + 120));
    expected = waiting_summary_make(0, 0, 0);
    waiting_summary_check(test, &bench, &expected, 1);
}

static void t_dropped_counts(ctest_t *test) {
    static waiting_summary_bench bench;
    waiting_summary_bench_message second;
    mail_waiting_summary expected;
    int64_t start = WAITING_SUMMARY_TEST_BASE + 200;
    CHECK(test, waiting_summary_bench_open(&bench));
    CHECK(test, waiting_summary_bench_start(&bench, start));
    CHECK(test, waiting_summary_bench_receive(&bench, start + 5, 2, &second));
    CHECK(test, waiting_summary_bench_tick(&bench, start + 60));
    expected = waiting_summary_make(1, start + 5, 0);
    waiting_summary_check(test, &bench, &expected, 1);
    CHECK(test, waiting_summary_bench_mark(&bench, start + 61, MAIL_MARK_DROPPED, second.message_id));
    CHECK(test, waiting_summary_bench_tick(&bench, start + 120));
    expected = waiting_summary_make(0, 0, 0);
    waiting_summary_check(test, &bench, &expected, 1);
}

static void t_removed_message_counts(ctest_t *test) {
    static waiting_summary_bench bench;
    waiting_summary_bench_message third;
    mail_waiting_summary expected;
    int64_t start = WAITING_SUMMARY_TEST_BASE + 400;
    int64_t deadline = start + 5 + (int64_t)WAITING_SUMMARY_TEST_DAY * 30;
    CHECK(test, waiting_summary_bench_open(&bench));
    CHECK(test, waiting_summary_bench_start(&bench, start));
    CHECK(test, waiting_summary_bench_receive(&bench, start + 5, 3, &third));
    CHECK(test, waiting_summary_bench_tick(&bench, start + 60));
    expected = waiting_summary_make(1, start + 5, 0);
    waiting_summary_check(test, &bench, &expected, 1);
    CHECK(test, waiting_summary_bench_tick(&bench, deadline));
    expected = waiting_summary_make(0, 0, 0);
    waiting_summary_check(test, &bench, &expected, 1);
    CHECK(test, waiting_summary_bench_tick(&bench, deadline + 60));
    waiting_summary_check(test, &bench, &expected, 0);
}

static void t_oldest_moves_when_oldest_answered(ctest_t *test) {
    static waiting_summary_bench bench;
    waiting_summary_bench_message first;
    waiting_summary_bench_message second;
    mail_waiting_summary expected;
    int64_t start = WAITING_SUMMARY_TEST_BASE + 800;
    CHECK(test, waiting_summary_bench_open(&bench));
    CHECK(test, waiting_summary_bench_start(&bench, start));
    CHECK(test, waiting_summary_bench_receive(&bench, start + 5, 1, &first));
    CHECK(test, waiting_summary_bench_receive(&bench, start + 20, 2, &second));
    CHECK(test, waiting_summary_bench_tick(&bench, start + 60));
    expected = waiting_summary_make(2, start + 5, 0);
    waiting_summary_check(test, &bench, &expected, 1);
    CHECK(test, waiting_summary_bench_mark(&bench, start + 61, MAIL_MARK_ANSWERED, first.message_id));
    CHECK(test, waiting_summary_bench_tick(&bench, start + 120));
    expected = waiting_summary_make(1, start + 20, 0);
    waiting_summary_check(test, &bench, &expected, 1);
}

static void t_no_emit_without_change(ctest_t *test) {
    static waiting_summary_bench bench;
    waiting_summary_bench_message first;
    mail_waiting_summary expected = waiting_summary_make(0, 0, 0);
    CHECK(test, waiting_summary_bench_open(&bench));
    CHECK(test, waiting_summary_bench_start(&bench, WAITING_SUMMARY_TEST_BASE));
    CHECK(test, waiting_summary_bench_tick(&bench, WAITING_SUMMARY_TEST_BASE));
    waiting_summary_check(test, &bench, &expected, 1);
    CHECK(test, waiting_summary_bench_tick(&bench, WAITING_SUMMARY_TEST_BASE + 60));
    waiting_summary_check(test, &bench, &expected, 0);
    CHECK(test, waiting_summary_bench_receive(&bench, WAITING_SUMMARY_TEST_BASE + 61, 1, &first));
    CHECK(test, waiting_summary_bench_tick(&bench, WAITING_SUMMARY_TEST_BASE + 120));
    expected = waiting_summary_make(1, WAITING_SUMMARY_TEST_BASE + 61, 0);
    waiting_summary_check(test, &bench, &expected, 1);
    CHECK(test, waiting_summary_bench_tick(&bench, WAITING_SUMMARY_TEST_BASE + 180));
    waiting_summary_check(test, &bench, &expected, 0);
    CHECK(test, waiting_summary_bench_mark(&bench, WAITING_SUMMARY_TEST_BASE + 181, MAIL_MARK_SEEN, first.message_id));
    CHECK(test, waiting_summary_bench_tick(&bench, WAITING_SUMMARY_TEST_BASE + 240));
    waiting_summary_check(test, &bench, &expected, 0);
}

static void t_reply_states_counted(ctest_t *test) {
    mail_waiting_summary summary;
    memset(&waiting_summary_test_replies, 0, sizeof waiting_summary_test_replies);
    waiting_summary_test_replies.replies[0].state = MAIL_REPLY_STATE_DRAFTED;
    waiting_summary_test_replies.replies[1].state = MAIL_REPLY_STATE_APPROVED;
    waiting_summary_test_replies.replies[2].state = MAIL_REPLY_STATE_READY;
    waiting_summary_test_replies.replies[3].state = MAIL_REPLY_STATE_SENT;
    waiting_summary_test_replies.replies[4].state = MAIL_REPLY_STATE_FAILED;
    waiting_summary_test_replies.replies[5].state = MAIL_REPLY_STATE_UNKNOWN;
    waiting_summary_test_replies.replies[6].state = MAIL_REPLY_STATE_WITHDRAWN;
    waiting_summary_test_replies.replies[7].state = MAIL_REPLY_STATE_READY;
    waiting_summary_test_replies.replies[7].swept = 1U;
    summary = waiting_summary_compute(NULL, &waiting_summary_test_replies);
    CHECK_EQ_U64(test, summary.replies_pending_count, 3);
    CHECK_EQ_U64(test, summary.waiting_count, 0);
}

static void waiting_summary_seed_approved_reply(ctest_t *test, waiting_summary_bench *bench,
                                                int64_t start, uint8_t reply_id[MAIL_ID_BYTES]) {
    waiting_summary_bench_message message;
    CHECK(test, waiting_summary_bench_open(bench));
    CHECK(test, waiting_summary_bench_start(bench, start));
    CHECK(test, waiting_summary_bench_receive(bench, start + 5, 9, &message));
    CHECK(test, waiting_summary_bench_reply_id(message.thread_id, 0x33U, reply_id));
    CHECK(test, waiting_summary_bench_draft_reply(bench, start + 6, message.thread_id, 0x33U));
    CHECK(test, waiting_summary_bench_approve_reply(bench, start + 61, reply_id, 0x33U));
}

static void t_reply_draft_not_counted(ctest_t *test) {
    static waiting_summary_bench bench;
    waiting_summary_bench_message message;
    mail_waiting_summary expected;
    uint8_t reply_id[MAIL_ID_BYTES];
    int64_t start = WAITING_SUMMARY_TEST_BASE + 1200;
    CHECK(test, waiting_summary_bench_open(&bench));
    CHECK(test, waiting_summary_bench_start(&bench, start));
    CHECK(test, waiting_summary_bench_receive(&bench, start + 5, 9, &message));
    CHECK(test, waiting_summary_bench_reply_id(message.thread_id, 0x33U, reply_id));
    CHECK(test, waiting_summary_bench_draft_reply(&bench, start + 6, message.thread_id, 0x33U));
    CHECK(test, waiting_summary_bench_tick(&bench, start + 60));
    expected = waiting_summary_make(1, start + 5, 0);
    waiting_summary_check(test, &bench, &expected, 1);
}

static void t_reply_approve_and_unknown_counts(ctest_t *test) {
    static waiting_summary_bench bench;
    mail_waiting_summary expected;
    uint8_t reply_id[MAIL_ID_BYTES];
    int64_t start = WAITING_SUMMARY_TEST_BASE + 1400;
    waiting_summary_seed_approved_reply(test, &bench, start, reply_id);
    CHECK(test, waiting_summary_bench_tick(&bench, start + 120));
    expected = waiting_summary_make(1, start + 5, 1);
    waiting_summary_check(test, &bench, &expected, 1);
    CHECK(test, waiting_summary_bench_reply_unknown(&bench, start + 121, reply_id, 1U));
    CHECK(test, waiting_summary_bench_tick(&bench, start + 180));
    waiting_summary_check(test, &bench, &expected, 0);
    CHECK(test, waiting_summary_bench_resolve_unknown(&bench, start + 181, reply_id, MAIL_RESOLVE_SENT));
    CHECK(test, waiting_summary_bench_tick(&bench, start + 240));
    expected = waiting_summary_make(0, 0, 0);
    waiting_summary_check(test, &bench, &expected, 1);
}

static void t_restart_emits_once_even_when_unchanged(ctest_t *test) {
    static waiting_summary_bench bench;
    waiting_summary_bench_message first;
    mail_waiting_summary expected;
    int64_t start = WAITING_SUMMARY_TEST_BASE + 1600;
    CHECK(test, waiting_summary_bench_open(&bench));
    CHECK(test, waiting_summary_bench_start(&bench, start));
    CHECK(test, waiting_summary_bench_receive(&bench, start + 5, 1, &first));
    CHECK(test, waiting_summary_bench_tick(&bench, start + 60));
    expected = waiting_summary_make(1, start + 5, 0);
    waiting_summary_check(test, &bench, &expected, 1);
    CHECK(test, waiting_summary_bench_start(&bench, start + 120));
    CHECK(test, waiting_summary_bench_tick(&bench, start + 180));
    waiting_summary_check(test, &bench, &expected, 1);
    CHECK(test, waiting_summary_bench_tick(&bench, start + 240));
    waiting_summary_check(test, &bench, &expected, 0);
}

static void t_old_log_replays_same_state_and_emits_once(ctest_t *test) {
    static waiting_summary_bench bench;
    mail_waiting_summary expected;
    int64_t start = WAITING_SUMMARY_TEST_BASE + 2000;
    CHECK(test, waiting_summary_bench_open(&bench));
    CHECK(test, waiting_summary_bench_fold_old_log(&bench, start + 7, 4));
    CHECK(test, waiting_summary_bench_refold_matches(&bench));
    CHECK(test, waiting_summary_bench_start(&bench, start + 60));
    CHECK(test, waiting_summary_bench_tick(&bench, start + 60));
    expected = waiting_summary_make(1, start + 7, 1);
    waiting_summary_check(test, &bench, &expected, 1);
    CHECK(test, waiting_summary_bench_tick(&bench, start + 120));
    waiting_summary_check(test, &bench, &expected, 0);
    CHECK(test, waiting_summary_bench_refold_matches(&bench));
}

static void t_entry_bytes_pinned(ctest_t *test) {
    static const unsigned char expected_bytes[16] = {
        0x25, 0x24, 0x7f, 0x69, 0x00, 0x00, 0x00, 0x00,
        0x01, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00};
    static waiting_summary_bench bench;
    waiting_summary_bench_message message;
    mail_waiting_summary summary;
    unsigned char bytes[16];
    uint8_t reply_id[MAIL_ID_BYTES];
    int64_t start = WAITING_SUMMARY_TEST_BASE;
    CHECK_EQ_U64(test, sizeof(mail_waiting_summary), 16);
    CHECK_EQ_U64(test, offsetof(mail_waiting_summary, oldest_received_utc), 0);
    CHECK_EQ_U64(test, offsetof(mail_waiting_summary, waiting_count), 8);
    CHECK_EQ_U64(test, offsetof(mail_waiting_summary, replies_pending_count), 12);
    CHECK(test, waiting_summary_bench_open(&bench));
    CHECK(test, waiting_summary_bench_start(&bench, start));
    CHECK(test, waiting_summary_bench_receive(&bench, start + 5, 1, &message));
    CHECK(test, waiting_summary_bench_reply_id(message.thread_id, 0x33U, reply_id));
    CHECK(test, waiting_summary_bench_draft_reply(&bench, start + 6, message.thread_id, 0x33U));
    CHECK(test, waiting_summary_bench_approve_reply(&bench, start + 7, reply_id, 0x33U));
    CHECK(test, waiting_summary_bench_tick(&bench, start + 60));
    CHECK(test, waiting_summary_bench_output_summary(&bench, &summary));
    CHECK_EQ_U64(test, summary.waiting_count, 1);
    CHECK_EQ_I64(test, summary.oldest_received_utc, WAITING_SUMMARY_TEST_BASE + 5);
    CHECK_EQ_U64(test, summary.replies_pending_count, 1);
    CHECK(test, waiting_summary_bench_output_bytes(&bench, bytes));
    CHECK_EQ_MEM(test, bytes, 16, expected_bytes, 16);
}

static void t_posting_entry_is_emitted_with_summary(ctest_t *test) {
    static waiting_summary_bench bench;
    waiting_summary_bench_message message;
    unsigned char summary_bytes[MAIL_WAITING_SUMMARY_BYTES];
    unsigned char posting_bytes[MAIL_WAITING_FOR_POSTING_BYTES];
    int64_t start = WAITING_SUMMARY_TEST_BASE + 4000;
    CHECK(test, waiting_summary_bench_open(&bench));
    CHECK(test, waiting_summary_bench_start(&bench, start));
    CHECK(test, waiting_summary_bench_receive(&bench, start + 5, 1, &message));
    CHECK(test, waiting_summary_bench_tick(&bench, start + 60));
    CHECK_EQ_U64(test, waiting_summary_bench_output_count(&bench, MAIL_WAITING_SUMMARY), 1);
    CHECK_EQ_U64(test, waiting_summary_bench_output_count(&bench, MAIL_WAITING_FOR_POSTING), 1);
    CHECK(test, waiting_summary_bench_output_bytes(&bench, summary_bytes));
    CHECK(test, waiting_summary_bench_posted_raw(&bench, posting_bytes));
    CHECK_EQ_MEM(test, summary_bytes, MAIL_WAITING_SUMMARY_BYTES, posting_bytes, MAIL_WAITING_FOR_POSTING_BYTES);
}

static void t_scripted_day_emits_eight(ctest_t *test) {
    uint32_t total = 0U;
    CHECK(test, waiting_summary_bench_open(&waiting_summary_day_bench));
    CHECK(test, waiting_summary_bench_start(&waiting_summary_day_bench, WAITING_SUMMARY_TEST_BASE));
    for (uint32_t hour = 0U; hour < 24U; hour++) {
        int64_t now = WAITING_SUMMARY_TEST_BASE + (int64_t)hour * 3600;
        uint32_t emitted;
        waiting_summary_day_act(test, hour, now);
        CHECK(test, waiting_summary_bench_tick(&waiting_summary_day_bench, now));
        emitted = waiting_summary_bench_output_count(&waiting_summary_day_bench, MAIL_WAITING_SUMMARY);
        CHECK(test, emitted <= 1U);
        total += emitted;
    }
    CHECK_EQ_U64(test, total, 8);
    CHECK_EQ_U64(test, waiting_summary_bench_book(&waiting_summary_day_bench)->emitted.waiting_count, 0);
    CHECK_EQ_U64(test, waiting_summary_bench_book(&waiting_summary_day_bench)->emitted.replies_pending_count, 0);
}

CTEST_SUITE("waiting_summary",
            {"posting_entry_is_emitted_with_summary", t_posting_entry_is_emitted_with_summary},
            {"new_seen_answered_counts", t_new_seen_answered_counts},
            {"dropped_counts", t_dropped_counts},
            {"removed_message_counts", t_removed_message_counts},
            {"oldest_moves_when_oldest_answered", t_oldest_moves_when_oldest_answered},
            {"no_emit_without_change", t_no_emit_without_change},
            {"reply_states_counted", t_reply_states_counted},
            {"reply_draft_not_counted", t_reply_draft_not_counted},
            {"reply_approve_and_unknown_counts", t_reply_approve_and_unknown_counts},
            {"restart_emits_once_even_when_unchanged", t_restart_emits_once_even_when_unchanged},
            {"old_log_replays_same_state_and_emits_once", t_old_log_replays_same_state_and_emits_once},
            {"entry_bytes_pinned", t_entry_bytes_pinned},
            {"scripted_day_emits_eight", t_scripted_day_emits_eight})
