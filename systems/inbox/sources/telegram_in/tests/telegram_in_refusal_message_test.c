#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/telegram_in/tests/telegram_in_bench.h"

static char telegram_in_refusal_message_long_body[20000];

static void telegram_in_refusal_message_check_bad(ctest_t *test, const char *body) {
    ev_head head;
    const unsigned char *payload = NULL;
    sources_poll_ended ended;
    CHECK(test, telegram_in_bench_open());
    CHECK(test, telegram_in_bench_add_chat(1));
    CHECK(test, telegram_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK(test, telegram_in_bench_answer_inline(200, body));
    CHECK(test, telegram_in_bench_find_kind(SOURCES_POLL_ENDED, 0, &head, &payload));
    memcpy(&ended, payload, sizeof ended);
    CHECK_EQ_U64(test, ended.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, telegram_in_bench_count_kind(SOURCES_MESSAGE_READY), 0);
    CHECK_EQ_U64(test, telegram_in_bench_count_kind(SOURCES_OFFSET_ADVANCED), 0);
    CHECK_EQ_I64(test, telegram_in_offset(telegram_in_bench_poll()), 0);
}

static void t_telegram_in_message_not_object_refused(ctest_t *test) {
    telegram_in_refusal_message_check_bad(test, "{\"ok\":true,\"result\":[{\"update_id\":1,\"message\":1}]}");
}

static void t_telegram_in_channel_post_not_object_refused(ctest_t *test) {
    telegram_in_refusal_message_check_bad(test, "{\"ok\":true,\"result\":[{\"update_id\":1,\"channel_post\":1}]}");
}

static void t_telegram_in_message_object_trailing_comma_refused(ctest_t *test) {
    telegram_in_refusal_message_check_bad(test,
        "{\"ok\":true,\"result\":[{\"update_id\":1,\"message\":{\"message_id\":1,}}]}");
}

static void t_telegram_in_chat_not_object_refused(ctest_t *test) {
    telegram_in_refusal_message_check_bad(test,
        "{\"ok\":true,\"result\":[{\"update_id\":1,\"message\":{\"message_id\":1,\"chat\":1}}]}");
}

static void t_telegram_in_chat_id_non_number_refused(ctest_t *test) {
    telegram_in_refusal_message_check_bad(test,
        "{\"ok\":true,\"result\":[{\"update_id\":1,\"message\":{\"message_id\":1,"
        "\"chat\":{\"id\":\"1\",\"type\":\"private\"}}}]}");
}

static void t_telegram_in_chat_id_above_int64_refused(ctest_t *test) {
    telegram_in_refusal_message_check_bad(test,
        "{\"ok\":true,\"result\":[{\"update_id\":1,\"message\":{\"message_id\":1,"
        "\"chat\":{\"id\":9223372036854775808,\"type\":\"private\"}}}]}");
}

static void t_telegram_in_chat_type_non_string_refused(ctest_t *test) {
    telegram_in_refusal_message_check_bad(test,
        "{\"ok\":true,\"result\":[{\"update_id\":1,\"message\":{\"message_id\":1,"
        "\"chat\":{\"id\":1,\"type\":1}}}]}");
}

static void t_telegram_in_chat_type_overlong_refused(ctest_t *test) {
    CHECK(test, telegram_in_bench_fill_long_text(telegram_in_refusal_message_long_body,
                                                 sizeof telegram_in_refusal_message_long_body,
                                                 "{\"ok\":true,\"result\":[{\"update_id\":1,\"message\":"
                                                 "{\"message_id\":1,\"chat\":{\"id\":1,\"type\":\"",
                                                 "\"},\"text\":\"x\"}}]}"));
    telegram_in_refusal_message_check_bad(test, telegram_in_refusal_message_long_body);
}

static void t_telegram_in_chat_trailing_comma_refused(ctest_t *test) {
    telegram_in_refusal_message_check_bad(test,
        "{\"ok\":true,\"result\":[{\"update_id\":1,\"message\":{\"message_id\":1,"
        "\"chat\":{\"id\":1,\"type\":\"private\",}}}]}");
}

static void t_telegram_in_chat_unknown_key_missing_value_refused(ctest_t *test) {
    telegram_in_refusal_message_check_bad(test,
        "{\"ok\":true,\"result\":[{\"update_id\":1,\"message\":{\"message_id\":1,"
        "\"chat\":{\"id\":1,\"type\":\"private\",\"extra\":}}}]}");
}

static void t_telegram_in_from_not_object_refused(ctest_t *test) {
    telegram_in_refusal_message_check_bad(test,
        "{\"ok\":true,\"result\":[{\"update_id\":1,\"message\":{\"message_id\":1,\"from\":1}}]}");
}

static void t_telegram_in_from_id_non_number_refused(ctest_t *test) {
    telegram_in_refusal_message_check_bad(test,
        "{\"ok\":true,\"result\":[{\"update_id\":1,\"message\":{\"message_id\":1,\"from\":{\"id\":\"1\"}}}]}");
}

static void t_telegram_in_from_object_trailing_comma_refused(ctest_t *test) {
    telegram_in_refusal_message_check_bad(test,
        "{\"ok\":true,\"result\":[{\"update_id\":1,\"message\":{\"message_id\":1,\"from\":{\"id\":1,}}}]}");
}

static void t_telegram_in_from_unknown_key_missing_value_refused(ctest_t *test) {
    telegram_in_refusal_message_check_bad(test,
        "{\"ok\":true,\"result\":[{\"update_id\":1,\"message\":{\"message_id\":1,"
        "\"from\":{\"id\":1,\"extra\":}}}]}");
}

static void t_telegram_in_reply_to_message_not_object_refused(ctest_t *test) {
    telegram_in_refusal_message_check_bad(test,
        "{\"ok\":true,\"result\":[{\"update_id\":1,\"message\":{\"message_id\":1,\"reply_to_message\":1}}]}");
}

static void t_telegram_in_reply_message_id_non_number_refused(ctest_t *test) {
    telegram_in_refusal_message_check_bad(test,
        "{\"ok\":true,\"result\":[{\"update_id\":1,\"message\":{\"message_id\":1,"
        "\"reply_to_message\":{\"message_id\":\"1\"}}}]}");
}

static void t_telegram_in_reply_object_trailing_comma_refused(ctest_t *test) {
    telegram_in_refusal_message_check_bad(test,
        "{\"ok\":true,\"result\":[{\"update_id\":1,\"message\":{\"message_id\":1,"
        "\"reply_to_message\":{\"message_id\":1,}}}]}");
}

CTEST_SUITE("telegram_in_refusal_message",
            {"message_not_object_refused", t_telegram_in_message_not_object_refused},
            {"channel_post_not_object_refused", t_telegram_in_channel_post_not_object_refused},
            {"message_object_trailing_comma_refused", t_telegram_in_message_object_trailing_comma_refused},
            {"chat_not_object_refused", t_telegram_in_chat_not_object_refused},
            {"chat_id_non_number_refused", t_telegram_in_chat_id_non_number_refused},
            {"chat_id_above_int64_refused", t_telegram_in_chat_id_above_int64_refused},
            {"chat_type_non_string_refused", t_telegram_in_chat_type_non_string_refused},
            {"chat_type_overlong_refused", t_telegram_in_chat_type_overlong_refused},
            {"chat_trailing_comma_refused", t_telegram_in_chat_trailing_comma_refused},
            {"chat_unknown_key_missing_value_refused", t_telegram_in_chat_unknown_key_missing_value_refused},
            {"from_not_object_refused", t_telegram_in_from_not_object_refused},
            {"from_id_non_number_refused", t_telegram_in_from_id_non_number_refused},
            {"from_object_trailing_comma_refused", t_telegram_in_from_object_trailing_comma_refused},
            {"from_unknown_key_missing_value_refused", t_telegram_in_from_unknown_key_missing_value_refused},
            {"reply_to_message_not_object_refused", t_telegram_in_reply_to_message_not_object_refused},
            {"reply_message_id_non_number_refused", t_telegram_in_reply_message_id_non_number_refused},
            {"reply_object_trailing_comma_refused", t_telegram_in_reply_object_trailing_comma_refused})
