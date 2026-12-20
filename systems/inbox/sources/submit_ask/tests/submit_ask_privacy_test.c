#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/submit_ask/tests/submit_ask_bench.h"

static void submit_ask_check_digest_refused(ctest_t *test, const char *needle) {
    sources_submit_answered ans;
    call_reply reply;
    sources_submit_refused ref;
    char text[260];
    CHECK_EQ_U64(test, submit_ask_bench_count_kind(SOURCES_MESSAGE_READY), 0);
    CHECK_EQ_U64(test, submit_ask_bench_count_kind(SOURCES_SUBMIT_REFUSED), 1);
    CHECK(test, submit_ask_bench_read_refused(0, &ref));
    CHECK_EQ_U64(test, ref.reason, 11);
    CHECK(test, submit_ask_bench_read_answered(0, &ans, text, sizeof text));
    CHECK_EQ_U64(test, ans.outcome, 4);
    CHECK_EQ_U64(test, ans.reason, 11);
    CHECK_EQ_STR(test, text, "refused: send a 64-character lowercase hex digest.");
    CHECK(test, submit_ask_bench_read_reply(0, &reply, text, sizeof text));
    CHECK_EQ_U64(test, reply.is_error, 1);
    CHECK_EQ_STR(test, text, "refused: send a 64-character lowercase hex digest.");
    if (needle != NULL) CHECK(test, submit_ask_bench_all_outputs_lack(needle));
}

static void t_inline_text_refused_with_upload_sentence(ctest_t *test) {
    static const char args[] =
        "{\"site\":\"mail_alpha\","
        "\"message_id\":\"1111111111111111111111111111111111111111111111111111111111111111\","
        "\"time_utc\":1769939600,"
        "\"sender\":\"2222222222222222222222222222222222222222222222222222222222222222\","
        "\"thread\":\"3333333333333333333333333333333333333333333333333333333333333333\","
        "\"text\":\"never-store-inline-sentinel\"}";
    sources_submit_answered ans;
    char text[260];
    CHECK(test, submit_ask_bench_open());
    CHECK(test, submit_ask_bench_configure_default());
    CHECK(test, submit_ask_bench_submit_json(SUBMIT_ASK_BENCH_WORKER_ONE, SUBMIT_ASK_BENCH_BASE_TIME_S, args));
    CHECK_EQ_U64(test, submit_ask_bench_count_kind(SOURCES_MESSAGE_READY), 0);
    CHECK(test, submit_ask_bench_read_answered(0, &ans, text, sizeof text));
    CHECK_EQ_U64(test, ans.reason, 4);
    CHECK_EQ_STR(test, text, "refused: upload the text and pass its blob reference.");
    CHECK(test, submit_ask_bench_all_outputs_lack("never-store-inline-sentinel"));
}

static void t_raw_id_sender_and_thread_refused_and_never_echoed(ctest_t *test) {
    static const char raw_id[] =
        "{\"site\":\"mail_alpha\",\"message_id\":\"guest-msg-42@example.invalid\",\"time_utc\":1769939600,"
        "\"sender\":\"2222222222222222222222222222222222222222222222222222222222222222\","
        "\"thread\":\"3333333333333333333333333333333333333333333333333333333333333333\","
        "\"text_blob\":{\"hash\":\"9999999999999999999999999999999999999999999999999999999999999999\",\"bytes\":44}}";
    static const char raw_sender[] =
        "{\"site\":\"mail_alpha\",\"message_id\":\"1111111111111111111111111111111111111111111111111111111111111111\","
        "\"time_utc\":1769939600,\"sender\":\"sender-sentinel@example.invalid\","
        "\"thread\":\"3333333333333333333333333333333333333333333333333333333333333333\","
        "\"text_blob\":{\"hash\":\"9999999999999999999999999999999999999999999999999999999999999999\",\"bytes\":44}}";
    static const char raw_thread[] =
        "{\"site\":\"mail_alpha\",\"message_id\":\"1111111111111111111111111111111111111111111111111111111111111111\","
        "\"time_utc\":1769939600,\"sender\":\"2222222222222222222222222222222222222222222222222222222222222222\","
        "\"thread\":\"thread-sentinel-99\","
        "\"text_blob\":{\"hash\":\"9999999999999999999999999999999999999999999999999999999999999999\",\"bytes\":44}}";
    CHECK(test, submit_ask_bench_open());
    CHECK(test, submit_ask_bench_configure_default());
    CHECK(test, submit_ask_bench_submit_json(SUBMIT_ASK_BENCH_WORKER_ONE, SUBMIT_ASK_BENCH_BASE_TIME_S, raw_id));
    submit_ask_check_digest_refused(test, "guest-msg-42@example.invalid");
    CHECK(test, submit_ask_bench_submit_json(SUBMIT_ASK_BENCH_WORKER_ONE, SUBMIT_ASK_BENCH_BASE_TIME_S, raw_sender));
    submit_ask_check_digest_refused(test, "sender-sentinel@example.invalid");
    CHECK(test, submit_ask_bench_submit_json(SUBMIT_ASK_BENCH_WORKER_ONE, SUBMIT_ASK_BENCH_BASE_TIME_S, raw_thread));
    submit_ask_check_digest_refused(test, "thread-sentinel-99");
}

static void t_uppercase_and_zero_digests_refused(ctest_t *test) {
    static const char upper_id[] =
        "{\"site\":\"mail_alpha\","
        "\"message_id\":\"AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA\","
        "\"time_utc\":1769939600,"
        "\"sender\":\"2222222222222222222222222222222222222222222222222222222222222222\","
        "\"thread\":\"3333333333333333333333333333333333333333333333333333333333333333\","
        "\"text_blob\":{\"hash\":\"9999999999999999999999999999999999999999999999999999999999999999\","
        "\"bytes\":44}}";
    static const char zero_id[] =
        "{\"site\":\"mail_alpha\","
        "\"message_id\":\"0000000000000000000000000000000000000000000000000000000000000000\","
        "\"time_utc\":1769939600,"
        "\"sender\":\"2222222222222222222222222222222222222222222222222222222222222222\","
        "\"thread\":\"3333333333333333333333333333333333333333333333333333333333333333\","
        "\"text_blob\":{\"hash\":\"9999999999999999999999999999999999999999999999999999999999999999\","
        "\"bytes\":44}}";
    CHECK(test, submit_ask_bench_open());
    CHECK(test, submit_ask_bench_configure_default());
    CHECK(test, submit_ask_bench_submit_json(SUBMIT_ASK_BENCH_WORKER_ONE, SUBMIT_ASK_BENCH_BASE_TIME_S, upper_id));
    submit_ask_check_digest_refused(test, "AAAA");
    CHECK(test, submit_ask_bench_submit_json(SUBMIT_ASK_BENCH_WORKER_ONE, SUBMIT_ASK_BENCH_BASE_TIME_S, zero_id));
    submit_ask_check_digest_refused(test, NULL);
}

static void t_short_digest_and_known_raw_refused(ctest_t *test) {
    static const char short_id[] =
        "{\"site\":\"mail_alpha\","
        "\"message_id\":\"111111111111111111111111111111111111111111111111111111111111111\","
        "\"time_utc\":1769939600,"
        "\"sender\":\"2222222222222222222222222222222222222222222222222222222222222222\","
        "\"thread\":\"3333333333333333333333333333333333333333333333333333333333333333\","
        "\"text_blob\":{\"hash\":\"9999999999999999999999999999999999999999999999999999999999999999\","
        "\"bytes\":44}}";
    static const char known_raw[] =
        "{\"site\":\"mail_alpha\",\"message_ids\":[\"raw-known@example.invalid\"]}";
    CHECK(test, submit_ask_bench_open());
    CHECK(test, submit_ask_bench_configure_default());
    CHECK(test, submit_ask_bench_submit_json(SUBMIT_ASK_BENCH_WORKER_ONE, SUBMIT_ASK_BENCH_BASE_TIME_S, short_id));
    submit_ask_check_digest_refused(test, "11111111");
    CHECK(test, submit_ask_bench_known_json(SUBMIT_ASK_BENCH_WORKER_ONE, SUBMIT_ASK_BENCH_BASE_TIME_S, known_raw));
    submit_ask_check_digest_refused(test, "raw-known@example.invalid");
}

static void t_bad_hash_and_unknown_time_refused_with_pinned_sentences(ctest_t *test) {
    static const char zero_hash[] =
        "{\"site\":\"mail_alpha\","
        "\"message_id\":\"1111111111111111111111111111111111111111111111111111111111111111\","
        "\"time_utc\":1769939600,"
        "\"sender\":\"2222222222222222222222222222222222222222222222222222222222222222\","
        "\"thread\":\"3333333333333333333333333333333333333333333333333333333333333333\","
        "\"text_blob\":{\"hash\":\"0000000000000000000000000000000000000000000000000000000000000000\","
        "\"bytes\":5}}";
    static const char unknown_arg[] =
        "{\"site\":\"mail_alpha\",\"secret_key_sentinel\":\"leak\"}";
    sources_submit_answered ans;
    char text[260];
    CHECK(test, submit_ask_bench_open());
    CHECK(test, submit_ask_bench_configure_default());
    CHECK(test, submit_ask_bench_submit_json(SUBMIT_ASK_BENCH_WORKER_ONE, SUBMIT_ASK_BENCH_BASE_TIME_S, zero_hash));
    CHECK(test, submit_ask_bench_read_answered(0, &ans, text, sizeof text));
    CHECK_EQ_U64(test, ans.reason, 6);
    CHECK_EQ_STR(test, text, "refused: invalid blob hash.");
    CHECK(test, submit_ask_bench_submit_json(SUBMIT_ASK_BENCH_WORKER_ONE, -1, zero_hash));
    CHECK(test, submit_ask_bench_read_answered(0, &ans, text, sizeof text));
    CHECK_EQ_U64(test, ans.reason, 7);
    CHECK_EQ_STR(test, text, "refused: invalid time.");
    CHECK(test, submit_ask_bench_submit_json(SUBMIT_ASK_BENCH_WORKER_ONE, SUBMIT_ASK_BENCH_BASE_TIME_S, unknown_arg));
    CHECK(test, submit_ask_bench_read_answered(0, &ans, text, sizeof text));
    CHECK_EQ_U64(test, ans.reason, 8);
    CHECK_EQ_STR(test, text, "refused: invalid argument.");
    CHECK(test, submit_ask_bench_all_outputs_lack("secret_key_sentinel"));
}

static void t_all_refusal_sentences_pinned(ctest_t *test) {
    CHECK_EQ_STR(test, submit_ask_reason_text(1), "refused: caller not permitted.");
    CHECK_EQ_STR(test, submit_ask_reason_text(2), "refused: slow down.");
    CHECK_EQ_STR(test, submit_ask_reason_text(3), "refused: unknown site.");
    CHECK_EQ_STR(test, submit_ask_reason_text(4), "refused: upload the text and pass its blob reference.");
    CHECK_EQ_STR(test, submit_ask_reason_text(5), "refused: text exceeds 1048576 bytes.");
    CHECK_EQ_STR(test, submit_ask_reason_text(6), "refused: invalid blob hash.");
    CHECK_EQ_STR(test, submit_ask_reason_text(7), "refused: invalid time.");
    CHECK_EQ_STR(test, submit_ask_reason_text(8), "refused: invalid argument.");
    CHECK_EQ_STR(test, submit_ask_reason_text(9), "refused: too many message ids (max 32).");
    CHECK_EQ_STR(test, submit_ask_reason_text(10), "refused: inbox submit is not available.");
    CHECK_EQ_STR(test, submit_ask_reason_text(11), "refused: send a 64-character lowercase hex digest.");
}

CTEST_SUITE("submit_ask_privacy",
            {"inline_text_refused_with_upload_sentence", t_inline_text_refused_with_upload_sentence},
            {"raw_id_sender_and_thread_refused_and_never_echoed",
             t_raw_id_sender_and_thread_refused_and_never_echoed},
            {"uppercase_and_zero_digests_refused", t_uppercase_and_zero_digests_refused},
            {"short_digest_and_known_raw_refused", t_short_digest_and_known_raw_refused},
            {"bad_hash_and_unknown_time_refused_with_pinned_sentences",
             t_bad_hash_and_unknown_time_refused_with_pinned_sentences},
            {"all_refusal_sentences_pinned", t_all_refusal_sentences_pinned})
