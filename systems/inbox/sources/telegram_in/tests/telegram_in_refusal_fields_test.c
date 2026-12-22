#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "systems/inbox/sources/telegram_in/tests/telegram_in_bench.h"

static char telegram_in_refusal_fields_long_body[20000];
static char telegram_in_refusal_fields_limit_body[20000];

static void telegram_in_refusal_fields_check_bad(ctest_t *test, const char *body) {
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

static bool telegram_in_refusal_fields_fill_limit_text(char *room, size_t capacity) {
    core_buf_t buffer;
    if (room == NULL || capacity == 0 || !core_buf_init(&buffer, room, capacity)) return false;
    core_buf_put_str(&buffer, core_str_from_cstr(
        "{\"ok\":true,\"result\":[{\"update_id\":1,\"message\":{\"message_id\":1,"
        "\"chat\":{\"id\":1,\"type\":\"private\"},\"text\":\""));
    for (uint32_t index = 0; index < 16384U; index++) core_buf_put_char(&buffer, 'a');
    core_buf_put_str(&buffer, core_str_from_cstr("\"}}]}"));
    return !core_buf_overflow(&buffer);
}

static void t_telegram_in_message_id_non_number_refused(ctest_t *test) {
    telegram_in_refusal_fields_check_bad(test,
        "{\"ok\":true,\"result\":[{\"update_id\":1,\"message\":{\"message_id\":\"1\"}}]}");
}

static void t_telegram_in_message_id_negative_refused(ctest_t *test) {
    telegram_in_refusal_fields_check_bad(test,
        "{\"ok\":true,\"result\":[{\"update_id\":1,\"message\":{\"message_id\":-1}}]}");
}

static void t_telegram_in_message_id_above_int64_refused(ctest_t *test) {
    telegram_in_refusal_fields_check_bad(test,
        "{\"ok\":true,\"result\":[{\"update_id\":1,\"message\":{\"message_id\":9223372036854775808}}]}");
}

static void t_telegram_in_date_non_number_refused(ctest_t *test) {
    telegram_in_refusal_fields_check_bad(test,
        "{\"ok\":true,\"result\":[{\"update_id\":1,\"message\":{\"message_id\":1,\"date\":\"1\"}}]}");
}

static void t_telegram_in_date_negative_refused(ctest_t *test) {
    telegram_in_refusal_fields_check_bad(test,
        "{\"ok\":true,\"result\":[{\"update_id\":1,\"message\":{\"message_id\":1,\"date\":-1}}]}");
}

static void t_telegram_in_message_thread_id_non_number_refused(ctest_t *test) {
    telegram_in_refusal_fields_check_bad(test,
        "{\"ok\":true,\"result\":[{\"update_id\":1,\"message\":{\"message_id\":1,"
        "\"message_thread_id\":\"1\"}}]}");
}

static void t_telegram_in_message_thread_id_negative_refused(ctest_t *test) {
    telegram_in_refusal_fields_check_bad(test,
        "{\"ok\":true,\"result\":[{\"update_id\":1,\"message\":{\"message_id\":1,\"message_thread_id\":-1}}]}");
}

static void t_telegram_in_message_text_not_string_refused(ctest_t *test) {
    telegram_in_refusal_fields_check_bad(test,
        "{\"ok\":true,\"result\":[{\"update_id\":1,\"message\":{\"message_id\":1,\"text\":1}}]}");
}

static void t_telegram_in_message_caption_not_string_refused(ctest_t *test) {
    telegram_in_refusal_fields_check_bad(test,
        "{\"ok\":true,\"result\":[{\"update_id\":1,\"message\":{\"message_id\":1,\"caption\":1}}]}");
}

static void t_telegram_in_message_unknown_key_missing_value_refused(ctest_t *test) {
    telegram_in_refusal_fields_check_bad(test,
        "{\"ok\":true,\"result\":[{\"update_id\":1,\"message\":{\"message_id\":1,\"extra\":}}]}");
}

static void t_telegram_in_message_missing_required_fields_dropped(ctest_t *test) {
    ev_head head;
    const unsigned char *payload = NULL;
    sources_poll_ended ended;
    telegram_in_counts counts;
    CHECK(test, telegram_in_bench_open());
    CHECK(test, telegram_in_bench_add_chat(1));
    CHECK(test, telegram_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK(test, telegram_in_bench_answer_inline(200,
          "{\"ok\":true,\"result\":[{\"update_id\":1,\"message\":{}}]}"));
    CHECK(test, telegram_in_bench_find_kind(SOURCES_POLL_ENDED, 0, &head, &payload));
    memcpy(&ended, payload, sizeof ended);
    counts = telegram_in_last_counts(telegram_in_bench_poll());
    CHECK_EQ_U64(test, ended.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_I64(test, telegram_in_offset(telegram_in_bench_poll()), 2);
    CHECK_EQ_U64(test, counts.updates, 1);
    CHECK_EQ_U64(test, counts.dropped, 1);
    CHECK_EQ_U64(test, counts.no_text, 0);
    CHECK_EQ_U64(test, telegram_in_bench_count_kind(SOURCES_MESSAGE_READY), 0);
}

static void t_telegram_in_text_above_scratch_limit_dropped_not_refused(ctest_t *test) {
    ev_head head;
    const unsigned char *payload = NULL;
    sources_poll_ended ended;
    telegram_in_counts counts;
    CHECK(test, telegram_in_bench_fill_long_text(telegram_in_refusal_fields_long_body,
                                                 sizeof telegram_in_refusal_fields_long_body,
                                                 "{\"ok\":true,\"result\":[{\"update_id\":1,\"message\":"
                                                 "{\"message_id\":1,\"chat\":{\"id\":1,\"type\":\"private\"},"
                                                 "\"text\":\"", "\"}}]}"));
    CHECK(test, telegram_in_bench_open());
    CHECK(test, telegram_in_bench_add_chat(1));
    CHECK(test, telegram_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK(test, telegram_in_bench_answer_inline(200, telegram_in_refusal_fields_long_body));
    CHECK(test, telegram_in_bench_find_kind(SOURCES_POLL_ENDED, 0, &head, &payload));
    memcpy(&ended, payload, sizeof ended);
    counts = telegram_in_last_counts(telegram_in_bench_poll());
    CHECK_EQ_U64(test, ended.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_I64(test, telegram_in_offset(telegram_in_bench_poll()), 2);
    CHECK_EQ_U64(test, counts.updates, 1);
    CHECK_EQ_U64(test, counts.dropped, 1);
    CHECK_EQ_U64(test, counts.no_text, 1);
    CHECK_EQ_U64(test, telegram_in_bench_count_kind(SOURCES_MESSAGE_READY), 0);
}

static void t_telegram_in_text_at_scratch_limit_accepted(ctest_t *test) {
    ev_head head;
    const unsigned char *payload = NULL;
    sources_message_ready ready;
    telegram_in_counts counts;
    CHECK(test, telegram_in_refusal_fields_fill_limit_text(telegram_in_refusal_fields_limit_body,
                                                           sizeof telegram_in_refusal_fields_limit_body));
    CHECK(test, telegram_in_bench_open());
    CHECK(test, telegram_in_bench_add_chat(1));
    CHECK(test, telegram_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK(test, telegram_in_bench_answer_inline(200, telegram_in_refusal_fields_limit_body));
    CHECK(test, telegram_in_bench_find_kind(SOURCES_MESSAGE_READY, 0, &head, &payload));
    memcpy(&ready, payload, sizeof ready);
    counts = telegram_in_last_counts(telegram_in_bench_poll());
    CHECK_EQ_U64(test, ready.text_bytes, 16384);
    CHECK_EQ_U64(test, counts.accepted, 1);
    CHECK_EQ_I64(test, telegram_in_offset(telegram_in_bench_poll()), 2);
}

CTEST_SUITE("telegram_in_refusal_fields",
            {"message_id_non_number_refused", t_telegram_in_message_id_non_number_refused},
            {"message_id_negative_refused", t_telegram_in_message_id_negative_refused},
            {"message_id_above_int64_refused", t_telegram_in_message_id_above_int64_refused},
            {"date_non_number_refused", t_telegram_in_date_non_number_refused},
            {"date_negative_refused", t_telegram_in_date_negative_refused},
            {"message_thread_id_non_number_refused", t_telegram_in_message_thread_id_non_number_refused},
            {"message_thread_id_negative_refused", t_telegram_in_message_thread_id_negative_refused},
            {"message_text_not_string_refused", t_telegram_in_message_text_not_string_refused},
            {"message_caption_not_string_refused", t_telegram_in_message_caption_not_string_refused},
            {"message_unknown_key_missing_value_refused", t_telegram_in_message_unknown_key_missing_value_refused},
            {"message_missing_required_fields_dropped", t_telegram_in_message_missing_required_fields_dropped},
            {"text_above_scratch_limit_dropped_not_refused",
             t_telegram_in_text_above_scratch_limit_dropped_not_refused},
            {"text_at_scratch_limit_accepted", t_telegram_in_text_at_scratch_limit_accepted})
