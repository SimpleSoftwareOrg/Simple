#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/telegram_in/tests/telegram_in_bench.h"

static char telegram_in_refusal_update_long_body[20000];
static char telegram_in_refusal_update_many_body[4096];

static void telegram_in_refusal_update_check_bad(ctest_t *test, const char *body) {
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
    CHECK_EQ_U64(test, telegram_in_bench_count_kind(SOURCES_TEXT_SPAN), 0);
    CHECK_EQ_U64(test, telegram_in_bench_count_kind(SOURCES_RECIPIENT_BLOB), 0);
    CHECK_EQ_U64(test, telegram_in_bench_count_kind(SOURCES_OFFSET_ADVANCED), 0);
    CHECK_EQ_I64(test, telegram_in_offset(telegram_in_bench_poll()), 0);
}

static void t_telegram_in_result_element_not_object_refused(ctest_t *test) {
    telegram_in_refusal_update_check_bad(test, "{\"ok\":true,\"result\":[1]}");
}

static void t_telegram_in_result_above_64_updates_refused(ctest_t *test) {
    telegram_in_counts counts;
    CHECK(test, telegram_in_bench_fill_many_updates(telegram_in_refusal_update_many_body,
                                                    sizeof telegram_in_refusal_update_many_body, 65));
    telegram_in_refusal_update_check_bad(test, telegram_in_refusal_update_many_body);
    counts = telegram_in_last_counts(telegram_in_bench_poll());
    CHECK_EQ_U64(test, counts.updates, 64);
    CHECK_EQ_U64(test, counts.dropped, 64);
}

static void t_telegram_in_update_object_trailing_comma_refused(ctest_t *test) {
    telegram_in_refusal_update_check_bad(test, "{\"ok\":true,\"result\":[{\"update_id\":1,}]}");
}

static void t_telegram_in_update_missing_update_id_refused(ctest_t *test) {
    telegram_in_refusal_update_check_bad(test, "{\"ok\":true,\"result\":[{\"message\":{}}]}");
}

static void t_telegram_in_update_id_non_number_refused(ctest_t *test) {
    telegram_in_refusal_update_check_bad(test, "{\"ok\":true,\"result\":[{\"update_id\":\"1\"}]}");
}

static void t_telegram_in_update_id_non_integer_refused(ctest_t *test) {
    telegram_in_refusal_update_check_bad(test, "{\"ok\":true,\"result\":[{\"update_id\":1.5}]}");
}

static void t_telegram_in_update_id_negative_refused(ctest_t *test) {
    telegram_in_refusal_update_check_bad(test, "{\"ok\":true,\"result\":[{\"update_id\":-1}]}");
}

static void t_telegram_in_update_id_int64_max_refused(ctest_t *test) {
    telegram_in_refusal_update_check_bad(test, "{\"ok\":true,\"result\":[{\"update_id\":9223372036854775807}]}");
}

static void t_telegram_in_update_id_above_int64_refused(ctest_t *test) {
    telegram_in_refusal_update_check_bad(test, "{\"ok\":true,\"result\":[{\"update_id\":9223372036854775808}]}");
}

static void t_telegram_in_update_id_below_int64_refused(ctest_t *test) {
    telegram_in_refusal_update_check_bad(test, "{\"ok\":true,\"result\":[{\"update_id\":-9223372036854775809}]}");
}

static void t_telegram_in_update_id_overlong_number_refused(ctest_t *test) {
    CHECK(test, telegram_in_bench_fill_long_number(telegram_in_refusal_update_long_body,
                                                   sizeof telegram_in_refusal_update_long_body,
                                                   "{\"ok\":true,\"result\":[{\"update_id\":", "}]}"));
    telegram_in_refusal_update_check_bad(test, telegram_in_refusal_update_long_body);
}

CTEST_SUITE("telegram_in_refusal_update",
            {"result_element_not_object_refused", t_telegram_in_result_element_not_object_refused},
            {"result_above_64_updates_refused", t_telegram_in_result_above_64_updates_refused},
            {"update_object_trailing_comma_refused", t_telegram_in_update_object_trailing_comma_refused},
            {"update_missing_update_id_refused", t_telegram_in_update_missing_update_id_refused},
            {"update_id_non_number_refused", t_telegram_in_update_id_non_number_refused},
            {"update_id_non_integer_refused", t_telegram_in_update_id_non_integer_refused},
            {"update_id_negative_refused", t_telegram_in_update_id_negative_refused},
            {"update_id_int64_max_refused", t_telegram_in_update_id_int64_max_refused},
            {"update_id_above_int64_refused", t_telegram_in_update_id_above_int64_refused},
            {"update_id_below_int64_refused", t_telegram_in_update_id_below_int64_refused},
            {"update_id_overlong_number_refused", t_telegram_in_update_id_overlong_number_refused})
