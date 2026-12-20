#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/submit_ask/tests/submit_ask_bench.h"

static char submit_ask_sub_text[260];

static void submit_ask_check_ready_digests(ctest_t *test) {
    sources_message_ready ready;
    uint8_t want_id[32];
    uint8_t want_sender[32];
    uint8_t want_thread[32];
    uint8_t want_blob[32];
    memset(want_id, 0x11, sizeof want_id);
    memset(want_sender, 0x22, sizeof want_sender);
    memset(want_thread, 0x33, sizeof want_thread);
    memset(want_blob, 0xAB, sizeof want_blob);
    CHECK(test, submit_ask_bench_read_ready(0, &ready));
    CHECK_EQ_U64(test, ready.channel, 7);
    CHECK_EQ_U64(test, ready.text_bytes, 142);
    CHECK_EQ_MEM(test, ready.ext_id_hash, 32, want_id, 32);
    CHECK_EQ_MEM(test, ready.sender_hash, 32, want_sender, 32);
    CHECK_EQ_MEM(test, ready.thread_key_hash, 32, want_thread, 32);
    CHECK_EQ_MEM(test, ready.text_hash, 32, want_blob, 32);
}

static void submit_ask_check_stored_event(ctest_t *test) {
    sources_submit_seen seen;
    sources_submit_answered ans;
    call_reply reply;
    CHECK_EQ_U64(test, submit_ask_bench_count_kind(SOURCES_MESSAGE_READY), 1);
    CHECK_EQ_U64(test, submit_ask_bench_count_kind(SOURCES_SUBMIT_SEEN), 1);
    submit_ask_check_ready_digests(test);
    CHECK(test, submit_ask_bench_read_seen(0, &seen));
    CHECK_EQ_I64(test, seen.message_utc, 1769939500);
    CHECK_EQ_I64(test, seen.submitted_utc, SUBMIT_ASK_BENCH_BASE_TIME_S);
    CHECK(test, submit_ask_bench_read_answered(0, &ans, submit_ask_sub_text, sizeof submit_ask_sub_text));
    CHECK_EQ_U64(test, ans.outcome, 1);
    CHECK_EQ_STR(test, submit_ask_sub_text, "stored");
    CHECK(test, submit_ask_bench_read_reply(0, &reply, submit_ask_sub_text, sizeof submit_ask_sub_text));
    CHECK_EQ_U64(test, reply.is_error, 0);
    CHECK_EQ_STR(test, submit_ask_sub_text, "stored");
}

static void t_submit_stores_message_ready_with_mail_channel(ctest_t *test) {
    static const char args[] =
        "{\"site\":\"mail_alpha\","
        "\"message_id\":\"1111111111111111111111111111111111111111111111111111111111111111\","
        "\"time_utc\":1769939500,"
        "\"sender\":\"2222222222222222222222222222222222222222222222222222222222222222\","
        "\"thread\":\"3333333333333333333333333333333333333333333333333333333333333333\","
        "\"text_blob\":{\"hash\":\"abababababababababababababababababababababababababababababababab\","
        "\"bytes\":142}}";
    CHECK(test, submit_ask_bench_open());
    CHECK(test, submit_ask_bench_configure_default());
    CHECK(test, submit_ask_bench_submit_json(SUBMIT_ASK_BENCH_WORKER_ONE, SUBMIT_ASK_BENCH_BASE_TIME_S, args));
    submit_ask_check_stored_event(test);
    CHECK_EQ_U64(test, submit_ask_accepted_count(submit_ask_bench_book()), 1);
    CHECK_EQ_U64(test, submit_ask_dedup_count(submit_ask_bench_book()), 1);
}

static void t_repeat_submit_answers_known_and_emits_no_message(ctest_t *test) {
    static const char args[] =
        "{\"site\":\"mail_alpha\","
        "\"message_id\":\"4444444444444444444444444444444444444444444444444444444444444444\","
        "\"time_utc\":1769939600,"
        "\"sender\":\"5555555555555555555555555555555555555555555555555555555555555555\","
        "\"thread\":\"6666666666666666666666666666666666666666666666666666666666666666\","
        "\"text_blob\":{\"hash\":\"cdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcd\","
        "\"bytes\":88}}";
    sources_submit_answered ans;
    char text[260];
    CHECK(test, submit_ask_bench_open());
    CHECK(test, submit_ask_bench_configure_default());
    CHECK(test, submit_ask_bench_submit_json(SUBMIT_ASK_BENCH_WORKER_ONE, SUBMIT_ASK_BENCH_BASE_TIME_S, args));
    CHECK(test, submit_ask_bench_submit_json(SUBMIT_ASK_BENCH_WORKER_ONE, SUBMIT_ASK_BENCH_BASE_TIME_S + 1, args));
    CHECK_EQ_U64(test, submit_ask_bench_count_kind(SOURCES_MESSAGE_READY), 0);
    CHECK_EQ_U64(test, submit_ask_bench_count_kind(SOURCES_SUBMIT_SEEN), 0);
    CHECK(test, submit_ask_bench_read_answered(0, &ans, text, sizeof text));
    CHECK_EQ_U64(test, ans.outcome, 2);
    CHECK_EQ_STR(test, text, "known");
    CHECK_EQ_U64(test, submit_ask_accepted_count(submit_ask_bench_book()), 1);
}

static void t_same_id_on_different_site_is_not_duplicate(ctest_t *test) {
    static const char first[] =
        "{\"site\":\"mail_alpha\","
        "\"message_id\":\"7777777777777777777777777777777777777777777777777777777777777777\","
        "\"time_utc\":1769939600,"
        "\"sender\":\"1212121212121212121212121212121212121212121212121212121212121212\","
        "\"thread\":\"3434343434343434343434343434343434343434343434343434343434343434\","
        "\"text_blob\":{\"hash\":\"1111111111111111111111111111111111111111111111111111111111111111\","
        "\"bytes\":12}}";
    static const char second[] =
        "{\"site\":\"mail_beta\","
        "\"message_id\":\"7777777777777777777777777777777777777777777777777777777777777777\","
        "\"time_utc\":1769939601,"
        "\"sender\":\"1212121212121212121212121212121212121212121212121212121212121212\","
        "\"thread\":\"3434343434343434343434343434343434343434343434343434343434343434\","
        "\"text_blob\":{\"hash\":\"2222222222222222222222222222222222222222222222222222222222222222\","
        "\"bytes\":12}}";
    CHECK(test, submit_ask_bench_open());
    CHECK(test, submit_ask_bench_configure_default());
    CHECK(test, submit_ask_bench_submit_json(SUBMIT_ASK_BENCH_WORKER_ONE, SUBMIT_ASK_BENCH_BASE_TIME_S, first));
    CHECK(test, submit_ask_bench_submit_json(SUBMIT_ASK_BENCH_WORKER_ONE, SUBMIT_ASK_BENCH_BASE_TIME_S, second));
    CHECK_EQ_U64(test, submit_ask_bench_count_kind(SOURCES_MESSAGE_READY), 1);
    CHECK_EQ_U64(test, submit_ask_accepted_count(submit_ask_bench_book()), 2);
}

static const char submit_ask_known_first[] =
    "{\"site\":\"mail_alpha\",\"message_id\":\"a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1\","
    "\"time_utc\":1769939600,\"sender\":\"b1b1b1b1b1b1b1b1b1b1b1b1b1b1b1b1b1b1b1b1b1b1b1b1b1b1b1b1b1b1b1b1\","
    "\"thread\":\"c1c1c1c1c1c1c1c1c1c1c1c1c1c1c1c1c1c1c1c1c1c1c1c1c1c1c1c1c1c1c1c1\","
    "\"text_blob\":{\"hash\":\"3333333333333333333333333333333333333333333333333333333333333333\",\"bytes\":5}}";

static const char submit_ask_known_third[] =
    "{\"site\":\"mail_alpha\",\"message_id\":\"a3a3a3a3a3a3a3a3a3a3a3a3a3a3a3a3a3a3a3a3a3a3a3a3a3a3a3a3a3a3a3a3\","
    "\"time_utc\":1769939600,\"sender\":\"b1b1b1b1b1b1b1b1b1b1b1b1b1b1b1b1b1b1b1b1b1b1b1b1b1b1b1b1b1b1b1b1\","
    "\"thread\":\"c1c1c1c1c1c1c1c1c1c1c1c1c1c1c1c1c1c1c1c1c1c1c1c1c1c1c1c1c1c1c1c1\","
    "\"text_blob\":{\"hash\":\"4444444444444444444444444444444444444444444444444444444444444444\",\"bytes\":5}}";

static const char submit_ask_known_query[] =
    "{\"site\":\"mail_alpha\",\"message_ids\":["
    "\"a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1\","
    "\"a2a2a2a2a2a2a2a2a2a2a2a2a2a2a2a2a2a2a2a2a2a2a2a2a2a2a2a2a2a2a2a2\","
    "\"a3a3a3a3a3a3a3a3a3a3a3a3a3a3a3a3a3a3a3a3a3a3a3a3a3a3a3a3a3a3a3a3\","
    "\"a4a4a4a4a4a4a4a4a4a4a4a4a4a4a4a4a4a4a4a4a4a4a4a4a4a4a4a4a4a4a4a4\"]}";

static void t_inbox_known_returns_exact_bits_and_stores_nothing(ctest_t *test) {
    sources_submit_answered ans;
    char text[260];
    CHECK(test, submit_ask_bench_open());
    CHECK(test, submit_ask_bench_configure_default());
    CHECK(test, submit_ask_bench_submit_json(SUBMIT_ASK_BENCH_WORKER_ONE, SUBMIT_ASK_BENCH_BASE_TIME_S,
                                             submit_ask_known_first));
    CHECK(test, submit_ask_bench_submit_json(SUBMIT_ASK_BENCH_WORKER_ONE, SUBMIT_ASK_BENCH_BASE_TIME_S,
                                             submit_ask_known_third));
    CHECK(test, submit_ask_bench_known_json(SUBMIT_ASK_BENCH_WORKER_ONE, SUBMIT_ASK_BENCH_BASE_TIME_S,
                                            submit_ask_known_query));
    CHECK_EQ_U64(test, submit_ask_bench_count_kind(SOURCES_MESSAGE_READY), 0);
    CHECK_EQ_U64(test, submit_ask_bench_count_kind(SOURCES_SUBMIT_SEEN), 0);
    CHECK(test, submit_ask_bench_read_answered(0, &ans, text, sizeof text));
    CHECK_EQ_U64(test, ans.outcome, 3);
    CHECK_EQ_U64(test, ans.known_bits, 5);
    CHECK_EQ_STR(test, text, "1010");
}

static void t_restart_refold_preserves_dedup_and_settings(ctest_t *test) {
    static const char args[] =
        "{\"site\":\"mail_alpha\","
        "\"message_id\":\"d1d1d1d1d1d1d1d1d1d1d1d1d1d1d1d1d1d1d1d1d1d1d1d1d1d1d1d1d1d1d1d1\","
        "\"time_utc\":1769939600,"
        "\"sender\":\"e1e1e1e1e1e1e1e1e1e1e1e1e1e1e1e1e1e1e1e1e1e1e1e1e1e1e1e1e1e1e1e1\","
        "\"thread\":\"f1f1f1f1f1f1f1f1f1f1f1f1f1f1f1f1f1f1f1f1f1f1f1f1f1f1f1f1f1f1f1f1\","
        "\"text_blob\":{\"hash\":\"5555555555555555555555555555555555555555555555555555555555555555\","
        "\"bytes\":10}}";
    sources_submit_answered ans;
    char text[260];
    CHECK(test, submit_ask_bench_open());
    CHECK(test, submit_ask_bench_configure_default());
    CHECK(test, submit_ask_bench_submit_json(SUBMIT_ASK_BENCH_WORKER_ONE, SUBMIT_ASK_BENCH_BASE_TIME_S, args));
    CHECK(test, submit_ask_bench_refold());
    CHECK_EQ_U64(test, submit_ask_dedup_count(submit_ask_bench_book()), 1);
    CHECK(test, submit_ask_bench_submit_json(SUBMIT_ASK_BENCH_WORKER_ONE, SUBMIT_ASK_BENCH_BASE_TIME_S + 2, args));
    CHECK(test, submit_ask_bench_read_answered(0, &ans, text, sizeof text));
    CHECK_EQ_U64(test, ans.outcome, 2);
    CHECK_EQ_STR(test, text, "known");
}

CTEST_SUITE("submit_ask_submit",
            {"submit_stores_message_ready_with_mail_channel",
             t_submit_stores_message_ready_with_mail_channel},
            {"repeat_submit_answers_known_and_emits_no_message",
             t_repeat_submit_answers_known_and_emits_no_message},
            {"same_id_on_different_site_is_not_duplicate",
             t_same_id_on_different_site_is_not_duplicate},
            {"inbox_known_returns_exact_bits_and_stores_nothing",
             t_inbox_known_returns_exact_bits_and_stores_nothing},
            {"restart_refold_preserves_dedup_and_settings",
             t_restart_refold_preserves_dedup_and_settings})
