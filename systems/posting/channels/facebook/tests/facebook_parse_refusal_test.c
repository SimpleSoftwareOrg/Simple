#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/facebook/tests/facebook_bench.h"

static facebook_parse_work parse_refusal_work;
static facebook_parse_output parse_refusal_out;
static const char *const facebook_parse_audit_bad_error_bodies[] = {
    "",
    "{\"error\":{}}",
    "{\"items\":[]}",
    "{\"error\":[]}",
    "{\"error\":{\"code\":\"100\"}}",
    "{\"error\":{\"code\":-1}}",
    "{\"error\":{\"code\":4294967296}}",
    "{\"error\":{\"code\":100,\"code\":100}}",
    "{\"error\":{\"code\":100,\"message\":123}}",
    "{\"error\":{\"code\":100}} trailing",
    "{\"error\":{\"code\":100},\"error\":{\"code\":100}}",
    "{\"error\":{\"code\":100",
};

static facebook_parse_input facebook_parse_audit_input(uint16_t operation, uint16_t status, const char *body) {
    facebook_parse_input input;
    memset(&input, 0, sizeof input);
    input.go_seq = 77;
    input.call_start_us = (int64_t)BENCH_TIME_S * 1000000;
    input.operation = operation;
    input.http_status = status;
    input.driver_outcome = FACEBOOK_DRIVER_ANSWERED;
    input.exchanged = 1;
    input.prefix_bytes = 5;
    memcpy(input.prefix, "Event", 5);
    input.body = core_str_from_cstr(body);
    return input;
}

static const facebook_parse_output *facebook_parse_audit_answer(facebook_parse_input *input) {
    facebook_parse_answer(input, &parse_refusal_work, &parse_refusal_out);
    return &parse_refusal_out;
}

static void facebook_parse_audit_expect(ctest_t *test, const facebook_parse_output *reply, uint8_t outcome,
                                        uint8_t flags) {
    CHECK_EQ_U64(test, reply->result.outcome, outcome);
    CHECK_EQ_U64(test, reply->done_arg.flags, flags);
    CHECK_EQ_U64(test, reply->result.exchanged, flags == CHANNELS_DONE_FLAG_EXCHANGED ? 1u : 0u);
}

static void facebook_parse_refusal_t_busy_driver_is_limited(ctest_t *test) {
    facebook_parse_input input = facebook_parse_audit_input(1, 0, "");
    const facebook_parse_output *reply;
    input.driver_outcome = FACEBOOK_DRIVER_BUSY;
    input.exchanged = 1;
    reply = facebook_parse_audit_answer(&input);
    facebook_parse_audit_expect(test, reply, OUTCALL_OUTCOME_LIMITED, CHANNELS_DONE_FLAG_EXCHANGED);
    CHECK_EQ_U64(test, reply->result.http_status, 0);
    CHECK_EQ_U64(test, reply->done_arg.error_code, 0);
    input.exchanged = 0;
    reply = facebook_parse_audit_answer(&input);
    facebook_parse_audit_expect(test, reply, OUTCALL_OUTCOME_LIMITED, CHANNELS_DONE_FLAG_NOT_SENT);
}

static void facebook_parse_refusal_t_timeout_driver_is_timeout(ctest_t *test) {
    facebook_parse_input input = facebook_parse_audit_input(4, 0, "");
    const facebook_parse_output *reply;
    input.driver_outcome = FACEBOOK_DRIVER_TIMEOUT;
    input.exchanged = 1;
    reply = facebook_parse_audit_answer(&input);
    facebook_parse_audit_expect(test, reply, OUTCALL_OUTCOME_TIMEOUT, CHANNELS_DONE_FLAG_EXCHANGED);
    CHECK_EQ_U64(test, reply->done_arg.check_verdict, CHANNELS_CHECK_UNSURE);
    input.exchanged = 0;
    reply = facebook_parse_audit_answer(&input);
    facebook_parse_audit_expect(test, reply, OUTCALL_OUTCOME_TIMEOUT, CHANNELS_DONE_FLAG_NOT_SENT);
    CHECK_EQ_U64(test, reply->done_arg.check_verdict, CHANNELS_CHECK_UNSURE);
}

static void facebook_parse_refusal_t_tls_and_unreachable_ambiguity(ctest_t *test) {
    uint8_t drivers[] = {FACEBOOK_DRIVER_UNREACHABLE, FACEBOOK_DRIVER_TLS};
    facebook_parse_input input = facebook_parse_audit_input(1, 0, "");
    const facebook_parse_output *reply;
    size_t index;
    for (index = 0; index < sizeof drivers / sizeof drivers[0]; index++) {
        input.driver_outcome = drivers[index];
        input.exchanged = 0;
        reply = facebook_parse_audit_answer(&input);
        facebook_parse_audit_expect(test, reply, OUTCALL_OUTCOME_UNREACHABLE, CHANNELS_DONE_FLAG_NOT_SENT);
        input.exchanged = 1;
        reply = facebook_parse_audit_answer(&input);
        facebook_parse_audit_expect(test, reply, OUTCALL_OUTCOME_UNKNOWN, CHANNELS_DONE_FLAG_EXCHANGED);
    }
}

static void facebook_parse_refusal_t_too_large_and_no_room(ctest_t *test) {
    uint8_t drivers[] = {FACEBOOK_DRIVER_TOO_LARGE, FACEBOOK_DRIVER_NO_ROOM};
    facebook_parse_input input = facebook_parse_audit_input(1, 0, "");
    const facebook_parse_output *reply;
    size_t index;
    for (index = 0; index < sizeof drivers / sizeof drivers[0]; index++) {
        input.driver_outcome = drivers[index];
        input.exchanged = 0;
        reply = facebook_parse_audit_answer(&input);
        facebook_parse_audit_expect(test, reply, OUTCALL_OUTCOME_TOO_LARGE, CHANNELS_DONE_FLAG_NOT_SENT);
        input.exchanged = 1;
        reply = facebook_parse_audit_answer(&input);
        facebook_parse_audit_expect(test, reply, OUTCALL_OUTCOME_UNKNOWN, CHANNELS_DONE_FLAG_EXCHANGED);
    }
}

static void facebook_parse_refusal_t_bad_answer_and_unknown_driver(ctest_t *test) {
    facebook_parse_input input = facebook_parse_audit_input(1, 0, "");
    const facebook_parse_output *reply;
    input.driver_outcome = FACEBOOK_DRIVER_BAD_ANSWER;
    input.exchanged = 0;
    reply = facebook_parse_audit_answer(&input);
    facebook_parse_audit_expect(test, reply, OUTCALL_OUTCOME_BAD_ANSWER, 0);
    input.exchanged = 1;
    reply = facebook_parse_audit_answer(&input);
    facebook_parse_audit_expect(test, reply, OUTCALL_OUTCOME_BAD_ANSWER, CHANNELS_DONE_FLAG_EXCHANGED);
    input.driver_outcome = FACEBOOK_DRIVER_AGAIN;
    input.exchanged = 0;
    reply = facebook_parse_audit_answer(&input);
    facebook_parse_audit_expect(test, reply, OUTCALL_OUTCOME_UNKNOWN, CHANNELS_DONE_FLAG_EXCHANGED);
    input.driver_outcome = 42;
    input.exchanged = 0;
    reply = facebook_parse_audit_answer(&input);
    facebook_parse_audit_expect(test, reply, OUTCALL_OUTCOME_UNKNOWN, CHANNELS_DONE_FLAG_EXCHANGED);
}

static void facebook_parse_refusal_t_unexpected_status_is_bad_answer(ctest_t *test) {
    facebook_parse_input input = facebook_parse_audit_input(1, 302, "");
    const facebook_parse_output *reply = facebook_parse_audit_answer(&input);
    facebook_parse_audit_expect(test, reply, OUTCALL_OUTCOME_BAD_ANSWER, CHANNELS_DONE_FLAG_EXCHANGED);
    CHECK_EQ_U64(test, reply->result.http_status, 302);
    CHECK_EQ_U64(test, reply->done_arg.remote_id_bytes, 0);
    input = facebook_parse_audit_input(4, 302, "");
    reply = facebook_parse_audit_answer(&input);
    facebook_parse_audit_expect(test, reply, OUTCALL_OUTCOME_BAD_ANSWER, CHANNELS_DONE_FLAG_EXCHANGED);
    CHECK_EQ_U64(test, reply->done_arg.check_verdict, CHANNELS_CHECK_UNSURE);
    input = facebook_parse_audit_input(1, 600, "");
    reply = facebook_parse_audit_answer(&input);
    facebook_parse_audit_expect(test, reply, OUTCALL_OUTCOME_BAD_ANSWER, CHANNELS_DONE_FLAG_EXCHANGED);
    CHECK_EQ_U64(test, reply->result.http_status, 0);
}

static void facebook_parse_refusal_t_malformed_error_bodies(ctest_t *test) {
    facebook_parse_input input;
    const facebook_parse_output *reply;
    size_t index;
    for (index = 0; index < sizeof facebook_parse_audit_bad_error_bodies /
                            sizeof facebook_parse_audit_bad_error_bodies[0]; index++) {
        input = facebook_parse_audit_input(1, 400, facebook_parse_audit_bad_error_bodies[index]);
        reply = facebook_parse_audit_answer(&input);
        facebook_parse_audit_expect(test, reply, OUTCALL_OUTCOME_BAD_ANSWER, CHANNELS_DONE_FLAG_EXCHANGED);
        CHECK_EQ_U64(test, reply->done_arg.error_code, 0);
        CHECK_EQ_U64(test, reply->error_message_bytes, 0);
        CHECK_EQ_U64(test, reply->done_arg.remote_id_bytes, 0);
    }
    input = facebook_parse_audit_input(4, 400, "{bad");
    reply = facebook_parse_audit_answer(&input);
    facebook_parse_audit_expect(test, reply, OUTCALL_OUTCOME_BAD_ANSWER, CHANNELS_DONE_FLAG_EXCHANGED);
    CHECK_EQ_U64(test, reply->done_arg.check_verdict, CHANNELS_CHECK_UNSURE);
}

static void facebook_parse_refusal_t_unknown_4xx_code_is_unknown(ctest_t *test) {
    facebook_parse_input input = facebook_parse_audit_input(4, 400,
        "{\"error\":{\"message\":\"Temp\\nbody\",\"code\":1}}");
    const facebook_parse_output *reply = facebook_parse_audit_answer(&input);
    facebook_parse_audit_expect(test, reply, OUTCALL_OUTCOME_UNKNOWN, CHANNELS_DONE_FLAG_EXCHANGED);
    CHECK_EQ_U64(test, reply->result.http_status, 400);
    CHECK_EQ_U64(test, reply->result.retry_after_s, 0);
    CHECK_EQ_U64(test, reply->done_arg.error_code, 1);
    CHECK_EQ_U64(test, reply->done_arg.check_verdict, CHANNELS_CHECK_UNSURE);
    CHECK_EQ_MEM(test, reply->error_message, reply->error_message_bytes, "Temp body", 9);
}

static void facebook_parse_refusal_t_rate_wait_clamps_between_360_and_3600(ctest_t *test) {
    facebook_parse_input input = facebook_parse_audit_input(1, 400, "{\"error\":{\"code\":4}}");
    const facebook_parse_output *reply;
    input.retry_after_s = 100;
    reply = facebook_parse_audit_answer(&input);
    facebook_parse_audit_expect(test, reply, OUTCALL_OUTCOME_LIMITED, CHANNELS_DONE_FLAG_EXCHANGED);
    CHECK_EQ_U64(test, reply->result.retry_after_s, 360);
    input.retry_after_s = 3600;
    reply = facebook_parse_audit_answer(&input);
    CHECK_EQ_U64(test, reply->result.retry_after_s, 3600);
    input.retry_after_s = 3601;
    reply = facebook_parse_audit_answer(&input);
    CHECK_EQ_U64(test, reply->result.retry_after_s, 3600);
    input = facebook_parse_audit_input(4, 429, "");
    reply = facebook_parse_audit_answer(&input);
    facebook_parse_audit_expect(test, reply, OUTCALL_OUTCOME_LIMITED, CHANNELS_DONE_FLAG_EXCHANGED);
    CHECK_EQ_U64(test, reply->result.retry_after_s, 360);
    CHECK_EQ_U64(test, reply->done_arg.check_verdict, CHANNELS_CHECK_UNSURE);
    input.retry_after_s = 5000;
    reply = facebook_parse_audit_answer(&input);
    CHECK_EQ_U64(test, reply->result.retry_after_s, 3600);
}

static void facebook_parse_refusal_t_5xx_unknown_and_wait_clamp(ctest_t *test) {
    facebook_parse_input input = facebook_parse_audit_input(1, 500,
        "{\"error\":{\"message\":\"Server\\nDown\",\"code\":100}}");
    const facebook_parse_output *reply;
    input.retry_after_s = 5000;
    reply = facebook_parse_audit_answer(&input);
    facebook_parse_audit_expect(test, reply, OUTCALL_OUTCOME_UNKNOWN, CHANNELS_DONE_FLAG_EXCHANGED);
    CHECK_EQ_U64(test, reply->result.http_status, 500);
    CHECK_EQ_U64(test, reply->result.retry_after_s, 3600);
    CHECK_EQ_U64(test, reply->done_arg.error_code, 100);
    CHECK_EQ_MEM(test, reply->error_message, reply->error_message_bytes, "Server Down", 11);
    input.retry_after_s = 100;
    reply = facebook_parse_audit_answer(&input);
    CHECK_EQ_U64(test, reply->result.retry_after_s, 100);
    input = facebook_parse_audit_input(4, 503, "<html>down</html>");
    reply = facebook_parse_audit_answer(&input);
    facebook_parse_audit_expect(test, reply, OUTCALL_OUTCOME_UNKNOWN, CHANNELS_DONE_FLAG_EXCHANGED);
    CHECK_EQ_U64(test, reply->done_arg.error_code, 0);
    CHECK_EQ_U64(test, reply->error_message_bytes, 0);
    CHECK_EQ_U64(test, reply->done_arg.check_verdict, CHANNELS_CHECK_UNSURE);
}

static void facebook_parse_refusal_t_check_unsure_without_valid_prefix(ctest_t *test) {
    facebook_parse_input input = facebook_parse_audit_input(4, 200, "{\"data\":[]}");
    const facebook_parse_output *reply;
    input.prefix_bytes = 0;
    reply = facebook_parse_audit_answer(&input);
    facebook_parse_audit_expect(test, reply, OUTCALL_OUTCOME_OK, CHANNELS_DONE_FLAG_EXCHANGED);
    CHECK_EQ_U64(test, reply->done_arg.check_verdict, CHANNELS_CHECK_UNSURE);
    CHECK_EQ_U64(test, reply->done_arg.remote_id_bytes, 0);
    input = facebook_parse_audit_input(4, 200, "{\"data\":[]}");
    input.prefix_bytes = 65;
    reply = facebook_parse_audit_answer(&input);
    CHECK_EQ_U64(test, reply->result.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, reply->done_arg.check_verdict, CHANNELS_CHECK_UNSURE);
    input = facebook_parse_audit_input(4, 200, "{\"data\":[]}");
    input.call_start_us = -1000000;
    reply = facebook_parse_audit_answer(&input);
    CHECK_EQ_U64(test, reply->result.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, reply->done_arg.check_verdict, CHANNELS_CHECK_UNSURE);
}

static void facebook_parse_refusal_t_check_unusable_rows_are_unsure(ctest_t *test) {
    static const char *const bad_rows[] = {
        "{\"data\":[123]}",
        "{\"data\":[{\"id\":\"100_200\",\"created_time\":\"2026-01-31T20:05:00+0000\"}]}",
        "{\"data\":[{\"message\":\"Event\",\"created_time\":\"2026-01-31T20:05:00+0000\"}]}",
        "{\"data\":[{\"id\":\"100_200\",\"message\":\"Event\"}]}",
        "{\"data\":[{\"id\":\"123\",\"message\":\"Event\",\"created_time\":\"2026-01-31T20:05:00+0000\"}]}",
        "{\"data\":[{\"id\":\"100_200\",\"message\":123,\"created_time\":\"2026-01-31T20:05:00+0000\"}]}",
        "{\"data\":[{\"id\":123,\"message\":\"Event\",\"created_time\":\"2026-01-31T20:05:00+0000\"}]}",
        "{\"data\":[{\"id\":\"100_200\",\"message\":\"Event\",\"created_time\":123}]}",
    };
    facebook_parse_input input;
    const facebook_parse_output *reply;
    size_t index;
    for (index = 0; index < sizeof bad_rows / sizeof bad_rows[0]; index++) {
        input = facebook_parse_audit_input(4, 200, bad_rows[index]);
        reply = facebook_parse_audit_answer(&input);
        facebook_parse_audit_expect(test, reply, OUTCALL_OUTCOME_OK, CHANNELS_DONE_FLAG_EXCHANGED);
        CHECK_EQ_U64(test, reply->done_arg.check_verdict, CHANNELS_CHECK_UNSURE);
        CHECK_EQ_U64(test, reply->done_arg.remote_id_bytes, 0);
    }
}

static void facebook_parse_refusal_t_check_duplicate_or_nonarray_data(ctest_t *test) {
    static const char *const bad_bodies[] = {
        "{\"data\":{}}",
        "{\"data\":[],\"data\":[]}",
        "{\"data\":[]} trailing",
        "[]",
        "{\"data\":[{\"id\":}]}",
    };
    facebook_parse_input input;
    const facebook_parse_output *reply;
    size_t index;
    for (index = 0; index < sizeof bad_bodies / sizeof bad_bodies[0]; index++) {
        input = facebook_parse_audit_input(4, 200, bad_bodies[index]);
        reply = facebook_parse_audit_answer(&input);
        facebook_parse_audit_expect(test, reply, OUTCALL_OUTCOME_BAD_ANSWER, CHANNELS_DONE_FLAG_EXCHANGED);
        CHECK_EQ_U64(test, reply->done_arg.check_verdict, CHANNELS_CHECK_UNSURE);
        CHECK_EQ_U64(test, reply->done_arg.remote_id_bytes, 0);
    }
}

static void facebook_parse_refusal_t_check_ignores_early_and_short_rows(ctest_t *test) {
    static const char body[] =
        "{\"data\":["
        "{\"id\":\"100000000001_111\",\"message\":\"Event extra\",\"created_time\":\"2026-01-31T19:59:59+0000\"},"
        "{\"id\":\"100000000001_222\",\"message\":\"Ev\",\"created_time\":\"2026-01-31T20:00:00+0000\"},"
        "{\"id\":\"100000000001_333\",\"message\":\"Other text\",\"created_time\":\"2026-01-31T20:00:01+0000\"}"
        "]}";
    facebook_parse_input input = facebook_parse_audit_input(4, 200, body);
    const facebook_parse_output *reply = facebook_parse_audit_answer(&input);
    facebook_parse_audit_expect(test, reply, OUTCALL_OUTCOME_OK, CHANNELS_DONE_FLAG_EXCHANGED);
    CHECK_EQ_U64(test, reply->done_arg.check_verdict, CHANNELS_CHECK_ABSENT);
    CHECK_EQ_U64(test, reply->done_arg.remote_id_bytes, 0);
}

static void facebook_parse_refusal_t_send_text_refuses_bad_ids(ctest_t *test) {
    static const char *const bad_bodies[] = {
        "{}",
        "{\"id\":\"\"}",
        "{\"id\":\"123\"}",
        "{\"id\":\"10000000000123456789_20000000000123456789\"}",
        "{\"id\":123}",
        "{\"id\":\"100_200\",\"id\":\"100_201\"}",
        "{\"id\":\"100_200\"} trailing",
        "[]",
    };
    facebook_parse_input input;
    const facebook_parse_output *reply;
    size_t index;
    for (index = 0; index < sizeof bad_bodies / sizeof bad_bodies[0]; index++) {
        input = facebook_parse_audit_input(1, 200, bad_bodies[index]);
        reply = facebook_parse_audit_answer(&input);
        facebook_parse_audit_expect(test, reply, OUTCALL_OUTCOME_BAD_ANSWER, CHANNELS_DONE_FLAG_EXCHANGED);
        CHECK_EQ_U64(test, reply->done_arg.remote_id_bytes, 0);
        CHECK_EQ_U64(test, reply->done_arg.error_code, 0);
    }
}

static void facebook_parse_refusal_t_send_photo_refuses_bad_ids(ctest_t *test) {
    static const char *const bad_bodies[] = {
        "{\"id\":\"999888777\"}",
        "{\"id\":\"abc\",\"post_id\":\"100_200\"}",
        "{\"id\":\"123\",\"post_id\":\"123\"}",
        "{\"id\":\"123\",\"post_id\":\"100_200\",\"post_id\":\"100_201\"}",
        "{\"post_id\":\"100_200\"}",
        "{\"id\":\"123\",\"post_id\":\"10000000000123456789_20000000000123456789\"}",
        "{\"id\":\"123\",\"post_id\":123}",
    };
    facebook_parse_input input;
    const facebook_parse_output *reply;
    size_t index;
    for (index = 0; index < sizeof bad_bodies / sizeof bad_bodies[0]; index++) {
        input = facebook_parse_audit_input(1, 200, bad_bodies[index]);
        input.is_photo = true;
        reply = facebook_parse_audit_answer(&input);
        facebook_parse_audit_expect(test, reply, OUTCALL_OUTCOME_BAD_ANSWER, CHANNELS_DONE_FLAG_EXCHANGED);
        CHECK_EQ_U64(test, reply->done_arg.remote_id_bytes, 0);
        CHECK_EQ_U64(test, reply->done_arg.error_code, 0);
    }
}

static void facebook_parse_refusal_t_bool_success_refusals(ctest_t *test) {
    static const char *const bad_bodies[] = {
        "{}",
        "{\"success\":1}",
        "{\"success\":true,\"success\":true}",
        "{\"success\":true} trailing",
        "{\"success\":true",
        "[]",
    };
    facebook_parse_input input;
    const facebook_parse_output *reply;
    size_t index;
    for (index = 0; index < sizeof bad_bodies / sizeof bad_bodies[0]; index++) {
        input = facebook_parse_audit_input(2, 200, bad_bodies[index]);
        reply = facebook_parse_audit_answer(&input);
        facebook_parse_audit_expect(test, reply, OUTCALL_OUTCOME_BAD_ANSWER, CHANNELS_DONE_FLAG_EXCHANGED);
        CHECK_EQ_U64(test, reply->done_arg.error_code, 0);
    }
    input = facebook_parse_audit_input(3, 200, "{\"other\":1,\"success\":true}");
    reply = facebook_parse_audit_answer(&input);
    facebook_parse_audit_expect(test, reply, OUTCALL_OUTCOME_OK, CHANNELS_DONE_FLAG_EXCHANGED);
}

static void facebook_parse_refusal_t_null_body_pointer_is_bad_answer(ctest_t *test) {
    facebook_parse_input input = facebook_parse_audit_input(1, 200, "");
    const facebook_parse_output *reply;
    input.body = (core_str_t){NULL, 1};
    reply = facebook_parse_audit_answer(&input);
    facebook_parse_audit_expect(test, reply, OUTCALL_OUTCOME_BAD_ANSWER, CHANNELS_DONE_FLAG_EXCHANGED);
    CHECK_EQ_U64(test, reply->done_arg.remote_id_bytes, 0);
    input = facebook_parse_audit_input(4, 200, "");
    input.body = (core_str_t){NULL, 1};
    reply = facebook_parse_audit_answer(&input);
    facebook_parse_audit_expect(test, reply, OUTCALL_OUTCOME_BAD_ANSWER, CHANNELS_DONE_FLAG_EXCHANGED);
    CHECK_EQ_U64(test, reply->done_arg.check_verdict, CHANNELS_CHECK_UNSURE);
}

static void facebook_parse_refusal_t_unknown_operation_2xx_is_bad_answer(ctest_t *test) {
    uint16_t operations[] = {0, 5, 6};
    facebook_parse_input input;
    const facebook_parse_output *reply;
    size_t index;
    for (index = 0; index < sizeof operations / sizeof operations[0]; index++) {
        input = facebook_parse_audit_input(operations[index], 200, "{\"id\":\"100_200\"}");
        reply = facebook_parse_audit_answer(&input);
        facebook_parse_audit_expect(test, reply, OUTCALL_OUTCOME_BAD_ANSWER, CHANNELS_DONE_FLAG_EXCHANGED);
        CHECK_EQ_U64(test, reply->done_arg.remote_id_bytes, 0);
    }
}

static void facebook_parse_refusal_t_duplicate_error_message_is_bad_answer(ctest_t *test) {
    facebook_parse_input input = facebook_parse_audit_input(1, 400,
        "{\"error\":{\"message\":\"One\",\"message\":\"Two\",\"code\":100}}");
    const facebook_parse_output *reply = facebook_parse_audit_answer(&input);
    facebook_parse_audit_expect(test, reply, OUTCALL_OUTCOME_BAD_ANSWER, CHANNELS_DONE_FLAG_EXCHANGED);
    CHECK_EQ_U64(test, reply->done_arg.error_code, 0);
    CHECK_EQ_U64(test, reply->error_message_bytes, 0);
}

static void facebook_parse_refusal_t_duplicate_error_code_is_bad_answer(ctest_t *test) {
    facebook_parse_input input = facebook_parse_audit_input(1, 400,
        "{\"error\":{\"message\":\"One\",\"code\":100,\"code\":100}}");
    const facebook_parse_output *reply = facebook_parse_audit_answer(&input);
    facebook_parse_audit_expect(test, reply, OUTCALL_OUTCOME_BAD_ANSWER, CHANNELS_DONE_FLAG_EXCHANGED);
    CHECK_EQ_U64(test, reply->done_arg.error_code, 0);
    CHECK_EQ_U64(test, reply->error_message_bytes, 0);
}

static void facebook_parse_refusal_t_duplicate_error_key_is_bad_answer(ctest_t *test) {
    facebook_parse_input input = facebook_parse_audit_input(1, 400,
        "{\"error\":{\"message\":\"One\",\"code\":100},\"error\":{\"message\":\"Two\",\"code\":100}}");
    const facebook_parse_output *reply = facebook_parse_audit_answer(&input);
    facebook_parse_audit_expect(test, reply, OUTCALL_OUTCOME_BAD_ANSWER, CHANNELS_DONE_FLAG_EXCHANGED);
    CHECK_EQ_U64(test, reply->done_arg.error_code, 0);
    CHECK_EQ_U64(test, reply->error_message_bytes, 0);
}

static void facebook_parse_refusal_t_null_arguments_leave_output_unchanged(ctest_t *test) {
    facebook_parse_input input = facebook_parse_audit_input(1, 200, "{\"id\":\"100_200\"}");
    memset(&parse_refusal_out, 0, sizeof parse_refusal_out);
    parse_refusal_out.result.outcome = 42;
    facebook_parse_answer(NULL, &parse_refusal_work, &parse_refusal_out);
    CHECK_EQ_U64(test, parse_refusal_out.result.outcome, 42);
    facebook_parse_answer(&input, NULL, &parse_refusal_out);
    CHECK_EQ_U64(test, parse_refusal_out.result.outcome, 42);
    facebook_parse_answer(&input, &parse_refusal_work, NULL);
}

CTEST_SUITE("facebook_parse_refusal",
            {"busy_driver_is_limited", facebook_parse_refusal_t_busy_driver_is_limited},
            {"timeout_driver_is_timeout", facebook_parse_refusal_t_timeout_driver_is_timeout},
            {"tls_and_unreachable_ambiguity", facebook_parse_refusal_t_tls_and_unreachable_ambiguity},
            {"too_large_and_no_room", facebook_parse_refusal_t_too_large_and_no_room},
            {"bad_answer_and_unknown_driver", facebook_parse_refusal_t_bad_answer_and_unknown_driver},
            {"unexpected_status_is_bad_answer", facebook_parse_refusal_t_unexpected_status_is_bad_answer},
            {"malformed_error_bodies", facebook_parse_refusal_t_malformed_error_bodies},
            {"unknown_4xx_code_is_unknown", facebook_parse_refusal_t_unknown_4xx_code_is_unknown},
            {"rate_wait_clamps_between_360_and_3600",
             facebook_parse_refusal_t_rate_wait_clamps_between_360_and_3600},
            {"5xx_unknown_and_wait_clamp", facebook_parse_refusal_t_5xx_unknown_and_wait_clamp},
            {"check_unsure_without_valid_prefix", facebook_parse_refusal_t_check_unsure_without_valid_prefix},
            {"check_unusable_rows_are_unsure", facebook_parse_refusal_t_check_unusable_rows_are_unsure},
            {"check_duplicate_or_nonarray_data", facebook_parse_refusal_t_check_duplicate_or_nonarray_data},
            {"check_ignores_early_and_short_rows", facebook_parse_refusal_t_check_ignores_early_and_short_rows},
            {"send_text_refuses_bad_ids", facebook_parse_refusal_t_send_text_refuses_bad_ids},
            {"send_photo_refuses_bad_ids", facebook_parse_refusal_t_send_photo_refuses_bad_ids},
            {"bool_success_refusals", facebook_parse_refusal_t_bool_success_refusals},
            {"null_body_pointer_is_bad_answer", facebook_parse_refusal_t_null_body_pointer_is_bad_answer},
            {"unknown_operation_2xx_is_bad_answer",
             facebook_parse_refusal_t_unknown_operation_2xx_is_bad_answer},
            {"duplicate_error_message_is_bad_answer",
             facebook_parse_refusal_t_duplicate_error_message_is_bad_answer},
            {"duplicate_error_code_is_bad_answer",
             facebook_parse_refusal_t_duplicate_error_code_is_bad_answer},
            {"duplicate_error_key_is_bad_answer",
             facebook_parse_refusal_t_duplicate_error_key_is_bad_answer},
            {"null_arguments_leave_output_unchanged",
             facebook_parse_refusal_t_null_arguments_leave_output_unchanged})
