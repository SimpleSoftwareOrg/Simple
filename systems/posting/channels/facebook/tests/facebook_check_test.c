#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/facebook/tests/facebook_bench.h"

static facebook_parse_work parse_work;
static facebook_parse_output check_out;
static char check_body[600];

static const facebook_parse_output *run_check(int64_t start_s, const char *prefix, const char *body) {
    facebook_parse_input input;
    size_t prefix_len = strlen(prefix);
    memset(&input, 0, sizeof input);
    input.go_seq = 88;
    input.call_start_us = start_s * 1000000;
    input.operation = 4;
    input.http_status = 200;
    input.driver_outcome = FACEBOOK_DRIVER_ANSWERED;
    input.exchanged = 1;
    input.prefix_bytes = (uint8_t)(prefix_len <= 64 ? prefix_len : 64);
    memcpy(input.prefix, prefix, input.prefix_bytes);
    input.body = core_str_from_cstr(body);
    facebook_parse_answer(&input, &parse_work, &check_out);
    return &check_out;
}

static void t_check_finds_post_at_or_after_start_by_first_64_bytes(ctest_t *test) {
    static const char prefix[] = "Opening night begins with live music at eight pm sharp in hall A";
    static const char body[] =
        "{\"data\":["
        "{\"id\":\"100000000001_111\",\"message\":\"Opening night begins with live music at eight pm sharp in hall A extra\","
        "\"created_time\":\"2026-01-31T19:59:59+0000\"},"
        "{\"id\":\"100000000001_222\",\"message\":\"Opening night begins with live music at eight pm sharp in hall A later\","
        "\"created_time\":\"2026-01-31T20:00:00+0000\"}"
        "]}";
    const facebook_parse_output *reply = run_check(BENCH_TIME_S, prefix, body);
    CHECK_EQ_U64(test, reply->result.outcome, 0);
    CHECK_EQ_U64(test, reply->done_arg.check_verdict, 1);
    CHECK_EQ_MEM(test, reply->done_arg.remote_id, reply->done_arg.remote_id_bytes, "100000000001_222", 16);
}

static void t_check_clean_miss_is_absent(ctest_t *test) {
    static const char body[] =
        "{\"data\":[{\"id\":\"100000000001_222\",\"message\":\"Different post\",\"created_time\":\"2026-01-31T20:05:00+0000\"}]}";
    const facebook_parse_output *reply = run_check(BENCH_TIME_S, "Expected text", body);
    CHECK_EQ_U64(test, reply->result.outcome, 0);
    CHECK_EQ_U64(test, reply->done_arg.check_verdict, 2);
    CHECK_EQ_U64(test, reply->done_arg.remote_id_bytes, 0);
}

static void t_check_matches_cyrillic_prefix_and_overlong_message(ctest_t *test) {
    char expected[65];
    core_buf_t buf;
    const facebook_parse_output *reply;
    bench_fill_cyrillic(expected, 32);
    expected[64] = '\0';
    CHECK(test, core_buf_init(&buf, check_body, sizeof check_body));
    core_buf_put_str(&buf, core_str_from_cstr("{\"data\":[{\"id\":\"100000000001_333\",\"message\":\""));
    core_buf_put(&buf, expected, 64);
    for (size_t index = 0; index < 300; index++) core_buf_put_char(&buf, 'x');
    core_buf_put_str(&buf, core_str_from_cstr("\",\"created_time\":\"2026-01-31T20:00:00+0000\"}]}"));
    check_body[core_buf_len(&buf)] = '\0';
    reply = run_check(BENCH_TIME_S, expected, check_body);
    CHECK_EQ_U64(test, reply->result.outcome, 0);
    CHECK_EQ_U64(test, reply->done_arg.check_verdict, 1);
    CHECK_EQ_MEM(test, reply->done_arg.remote_id, reply->done_arg.remote_id_bytes, "100000000001_333", 16);
}

static void t_check_malformed_row_or_long_id_is_unsure(ctest_t *test) {
    static const char bad_time[] =
        "{\"data\":[{\"id\":\"100000000001_222\",\"message\":\"Event\",\"created_time\":\"not-a-time\"}]}";
    static const char long_id[] =
        "{\"data\":[{\"id\":\"10000000000123456789_20000000000123456789\",\"message\":\"Event\","
        "\"created_time\":\"2026-01-31T20:00:00+0000\"}]}";
    const facebook_parse_output *reply = run_check(BENCH_TIME_S, "Event", bad_time);
    CHECK_EQ_U64(test, reply->result.outcome, 0);
    CHECK_EQ_U64(test, reply->done_arg.check_verdict, 3);
    reply = run_check(BENCH_TIME_S, "Event", long_id);
    CHECK_EQ_U64(test, reply->result.outcome, 0);
    CHECK_EQ_U64(test, reply->done_arg.check_verdict, 3);
}

static void t_check_bad_json_or_missing_data_is_bad_answer(ctest_t *test) {
    const facebook_parse_output *reply = run_check(BENCH_TIME_S, "Event", "{\"items\":[]}");
    CHECK_EQ_U64(test, reply->result.outcome, 4);
    CHECK_EQ_U64(test, reply->done_arg.check_verdict, 3);
    reply = run_check(BENCH_TIME_S, "Event", "{bad");
    CHECK_EQ_U64(test, reply->result.outcome, 4);
    CHECK_EQ_U64(test, reply->done_arg.check_verdict, 3);
}

static void t_check_duplicate_data_is_bad_answer(ctest_t *test) {
    const facebook_parse_output *reply = run_check(BENCH_TIME_S, "Event", "{\"data\":[],\"data\":[]}");
    CHECK_EQ_U64(test, reply->result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, reply->done_arg.flags, CHANNELS_DONE_FLAG_EXCHANGED);
    CHECK_EQ_U64(test, reply->result.exchanged, 1);
    CHECK_EQ_U64(test, reply->done_arg.check_verdict, CHANNELS_CHECK_UNSURE);
    CHECK_EQ_U64(test, reply->done_arg.remote_id_bytes, 0);
}

static void t_check_duplicate_row_id_is_bad_answer(ctest_t *test) {
    static const char body[] =
        "{\"data\":[{\"id\":\"100000000001_222\",\"id\":\"100000000001_333\","
        "\"message\":\"Event\",\"created_time\":\"2026-01-31T20:00:00+0000\"}]}";
    const facebook_parse_output *reply = run_check(BENCH_TIME_S, "Event", body);
    CHECK_EQ_U64(test, reply->result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, reply->done_arg.flags, CHANNELS_DONE_FLAG_EXCHANGED);
    CHECK_EQ_U64(test, reply->result.exchanged, 1);
    CHECK_EQ_U64(test, reply->done_arg.check_verdict, CHANNELS_CHECK_UNSURE);
    CHECK_EQ_U64(test, reply->done_arg.remote_id_bytes, 0);
}

static void t_check_duplicate_row_message_is_bad_answer(ctest_t *test) {
    static const char body[] =
        "{\"data\":[{\"id\":\"100000000001_222\",\"message\":\"Event\",\"message\":\"Other\","
        "\"created_time\":\"2026-01-31T20:00:00+0000\"}]}";
    const facebook_parse_output *reply = run_check(BENCH_TIME_S, "Event", body);
    CHECK_EQ_U64(test, reply->result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, reply->done_arg.flags, CHANNELS_DONE_FLAG_EXCHANGED);
    CHECK_EQ_U64(test, reply->result.exchanged, 1);
    CHECK_EQ_U64(test, reply->done_arg.check_verdict, CHANNELS_CHECK_UNSURE);
    CHECK_EQ_U64(test, reply->done_arg.remote_id_bytes, 0);
}

static void t_check_duplicate_row_created_time_is_bad_answer(ctest_t *test) {
    static const char body[] =
        "{\"data\":[{\"id\":\"100000000001_222\",\"message\":\"Event\","
        "\"created_time\":\"2026-01-31T20:00:00+0000\","
        "\"created_time\":\"2026-01-31T20:00:01+0000\"}]}";
    const facebook_parse_output *reply = run_check(BENCH_TIME_S, "Event", body);
    CHECK_EQ_U64(test, reply->result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, reply->done_arg.flags, CHANNELS_DONE_FLAG_EXCHANGED);
    CHECK_EQ_U64(test, reply->result.exchanged, 1);
    CHECK_EQ_U64(test, reply->done_arg.check_verdict, CHANNELS_CHECK_UNSURE);
    CHECK_EQ_U64(test, reply->done_arg.remote_id_bytes, 0);
}

static void t_check_repeated_unread_row_keys_are_ignored(ctest_t *test) {
    static const char body[] =
        "{\"data\":[{\"id\":\"100000000001_222\",\"message\":\"Event\","
        "\"created_time\":\"2026-01-31T20:00:00+0000\",\"extra\":1,\"extra\":2}],"
        "\"meta\":1,\"meta\":2}";
    const facebook_parse_output *reply = run_check(BENCH_TIME_S, "Event", body);
    CHECK_EQ_U64(test, reply->result.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, reply->done_arg.check_verdict, CHANNELS_CHECK_PRESENT);
    CHECK_EQ_MEM(test, reply->done_arg.remote_id, reply->done_arg.remote_id_bytes, "100000000001_222", 16);
}

CTEST_SUITE("facebook_check",
            {"check_finds_post_at_or_after_start_by_first_64_bytes",
             t_check_finds_post_at_or_after_start_by_first_64_bytes},
            {"check_clean_miss_is_absent", t_check_clean_miss_is_absent},
            {"check_matches_cyrillic_prefix_and_overlong_message",
             t_check_matches_cyrillic_prefix_and_overlong_message},
            {"check_malformed_row_or_long_id_is_unsure", t_check_malformed_row_or_long_id_is_unsure},
            {"check_bad_json_or_missing_data_is_bad_answer", t_check_bad_json_or_missing_data_is_bad_answer},
            {"check_duplicate_data_is_bad_answer", t_check_duplicate_data_is_bad_answer},
            {"check_duplicate_row_id_is_bad_answer", t_check_duplicate_row_id_is_bad_answer},
            {"check_duplicate_row_message_is_bad_answer", t_check_duplicate_row_message_is_bad_answer},
            {"check_duplicate_row_created_time_is_bad_answer",
             t_check_duplicate_row_created_time_is_bad_answer},
            {"check_repeated_unread_row_keys_are_ignored",
             t_check_repeated_unread_row_keys_are_ignored})
