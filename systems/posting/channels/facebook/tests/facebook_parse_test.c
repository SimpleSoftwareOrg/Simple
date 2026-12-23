#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/facebook/tests/facebook_bench.h"

static facebook_parse_work parse_work;
static facebook_parse_output parse_out;
static char parse_body[160];

static const facebook_parse_output *run_parse(uint16_t operation, uint16_t status, const char *body, bool is_photo) {
    facebook_parse_input input;
    memset(&input, 0, sizeof input);
    input.go_seq = 77;
    input.operation = operation;
    input.http_status = status;
    input.driver_outcome = FACEBOOK_DRIVER_ANSWERED;
    input.exchanged = 1;
    input.is_photo = is_photo;
    input.body = core_str_from_cstr(body);
    facebook_parse_answer(&input, &parse_work, &parse_out);
    return &parse_out;
}

static void t_send_text_ok_returns_compound_remote_id(ctest_t *test) {
    const facebook_parse_output *reply = run_parse(1, 200, "{\"id\":\"100000000001_200000000002\"}", false);
    CHECK_EQ_U64(test, reply->result.outcome, 0);
    CHECK_EQ_U64(test, reply->result.http_status, 200);
    CHECK_EQ_U64(test, reply->result.exchanged, 1);
    CHECK_EQ_U64(test, reply->done_arg.flags, 1);
    CHECK_EQ_U64(test, reply->done_arg.remote_id_bytes, 25);
    CHECK_EQ_MEM(test, reply->done_arg.remote_id, reply->done_arg.remote_id_bytes, FX_POST_ID, 25);
}

static void t_send_photo_ok_returns_post_id_not_photo_id(ctest_t *test) {
    static const char body[] = "{\"id\":\"300000000003\",\"post_id\":\"100000000001_200000000002\"}";
    const facebook_parse_output *reply = run_parse(1, 200, body, true);
    CHECK_EQ_U64(test, reply->result.outcome, 0);
    CHECK_EQ_U64(test, reply->done_arg.remote_id_bytes, 25);
    CHECK_EQ_MEM(test, reply->done_arg.remote_id, reply->done_arg.remote_id_bytes, FX_POST_ID, 25);
    reply = run_parse(1, 200, "{\"id\":\"300000000003\"}", true);
    CHECK_EQ_U64(test, reply->result.outcome, 4);
}

static void t_edit_and_delete_require_boolean_success_true(ctest_t *test) {
    const facebook_parse_output *reply = run_parse(2, 200, "{\"success\":true}", false);
    CHECK_EQ_U64(test, reply->result.outcome, 0);
    reply = run_parse(3, 200, "{\"success\":true}", false);
    CHECK_EQ_U64(test, reply->result.outcome, 0);
    reply = run_parse(2, 200, "{\"success\":false}", false);
    CHECK_EQ_U64(test, reply->result.outcome, 4);
    reply = run_parse(3, 200, "{\"success\":\"true\"}", false);
    CHECK_EQ_U64(test, reply->result.outcome, 4);
}

static void t_token_and_permission_errors_are_unauthorized(ctest_t *test) {
    uint32_t codes[] = {190, 10, 200, 250, 299};
    for (size_t index = 0; index < sizeof codes / sizeof codes[0]; index++) {
        size_t pos = 0;
        const char head[] = "{\"error\":{\"message\":\"Auth refused\",\"type\":\"OAuthException\",\"code\":";
        const char tail[] = ",\"error_subcode\":463,\"fbtrace_id\":\"trace-fake-1\"}}";
        core_buf_t buf;
        const facebook_parse_output *reply;
        CHECK(test, core_buf_init(&buf, parse_body, sizeof parse_body));
        core_buf_put_str(&buf, core_str_from_cstr(head));
        core_buf_put_u64(&buf, codes[index]);
        core_buf_put_str(&buf, core_str_from_cstr(tail));
        pos = core_buf_len(&buf);
        parse_body[pos] = '\0';
        reply = run_parse(1, 400, parse_body, false);
        CHECK_EQ_U64(test, reply->result.outcome, 6);
        CHECK_EQ_U64(test, reply->done_arg.error_code, codes[index]);
        CHECK_EQ_U64(test, reply->done_arg.flags, 1);
    }
}

static void t_rate_limit_codes_and_http_429_default_to_360_seconds(ctest_t *test) {
    uint32_t codes[] = {4, 17, 32, 613};
    const facebook_parse_output *limited;
    for (size_t index = 0; index < sizeof codes / sizeof codes[0]; index++) {
        core_buf_t buf;
        const facebook_parse_output *reply;
        CHECK(test, core_buf_init(&buf, parse_body, sizeof parse_body));
        core_buf_put_str(&buf, core_str_from_cstr("{\"error\":{\"message\":\"Rate limit\",\"code\":"));
        core_buf_put_u64(&buf, codes[index]);
        core_buf_put_str(&buf, core_str_from_cstr("}}"));
        parse_body[core_buf_len(&buf)] = '\0';
        reply = run_parse(1, 400, parse_body, false);
        CHECK_EQ_U64(test, reply->result.outcome, 7);
        CHECK_EQ_U64(test, reply->result.retry_after_s, 360);
        CHECK_EQ_U64(test, reply->done_arg.error_code, codes[index]);
    }
    limited = run_parse(1, 429, "", false);
    CHECK_EQ_U64(test, limited->result.outcome, 7);
    CHECK_EQ_U64(test, limited->result.retry_after_s, 360);
}

static void t_param_and_policy_errors_refuse_and_keep_sanitized_message(ctest_t *test) {
    static const char body_100[] =
        "{\"error\":{\"message\":\"Bad param\\nline\",\"type\":\"GraphMethodException\",\"code\":100,\"fbtrace_id\":\"t1\"}}";
    static const char body_368[] =
        "{\"error\":{\"message\":\"Blocked by policy\",\"type\":\"OAuthException\",\"code\":368}}";
    const facebook_parse_output *reply = run_parse(1, 400, body_100, false);
    CHECK_EQ_U64(test, reply->result.outcome, 1);
    CHECK_EQ_U64(test, reply->done_arg.error_code, 100);
    CHECK_EQ_MEM(test, reply->error_message, reply->error_message_bytes, "Bad param line", 14);
    reply = run_parse(1, 400, body_368, false);
    CHECK_EQ_U64(test, reply->result.outcome, 1);
    CHECK_EQ_U64(test, reply->done_arg.error_code, 368);
}

static void t_ambiguous_errors_5xx_and_bad_bodies_never_fail_cleanly(ctest_t *test) {
    const facebook_parse_output *reply = run_parse(1, 400, "{\"error\":{\"message\":\"Temp\",\"code\":1}}", false);
    CHECK_EQ_U64(test, reply->result.outcome, 9);
    reply = run_parse(1, 400, "{\"error\":{\"message\":\"Temp\",\"code\":2}}", false);
    CHECK_EQ_U64(test, reply->result.outcome, 9);
    reply = run_parse(1, 400, "{\"error\":{\"message\":\"Other\",\"code\":999}}", false);
    CHECK_EQ_U64(test, reply->result.outcome, 9);
    reply = run_parse(1, 500, "{\"error\":{\"message\":\"Server\",\"code\":1}}", false);
    CHECK_EQ_U64(test, reply->result.outcome, 9);
    reply = run_parse(1, 503, "<html>down</html>", false);
    CHECK_EQ_U64(test, reply->result.outcome, 9);
    reply = run_parse(1, 400, "<html>bad</html>", false);
    CHECK_EQ_U64(test, reply->result.outcome, 4);
    reply = run_parse(1, 200, "{\"id\":\"100000000001_200000000002\"} trailing", false);
    CHECK_EQ_U64(test, reply->result.outcome, 4);
}

static void t_driver_failures_preserve_exchanged_ambiguity(ctest_t *test) {
    facebook_parse_input input;
    memset(&input, 0, sizeof input);
    input.operation = 1;
    input.driver_outcome = FACEBOOK_DRIVER_UNREACHABLE;
    input.exchanged = 0;
    facebook_parse_answer(&input, &parse_work, &parse_out);
    CHECK_EQ_U64(test, parse_out.result.outcome, 2);
    CHECK_EQ_U64(test, parse_out.done_arg.flags, 2);
    input.exchanged = 1;
    facebook_parse_answer(&input, &parse_work, &parse_out);
    CHECK_EQ_U64(test, parse_out.result.outcome, 9);
    input.driver_outcome = FACEBOOK_DRIVER_TOO_LARGE;
    facebook_parse_answer(&input, &parse_work, &parse_out);
    CHECK_EQ_U64(test, parse_out.result.outcome, 9);
    input.driver_outcome = FACEBOOK_DRIVER_NO_SECRET;
    input.exchanged = 1;
    facebook_parse_answer(&input, &parse_work, &parse_out);
    CHECK_EQ_U64(test, parse_out.result.outcome, 8);
    CHECK_EQ_U64(test, parse_out.result.exchanged, 0);
}

static void t_duplicate_send_id_is_bad_answer(ctest_t *test) {
    const facebook_parse_output *reply =
        run_parse(1, 200, "{\"id\":\"100_200\",\"id\":\"100_201\"}", false);
    CHECK_EQ_U64(test, reply->result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, reply->done_arg.flags, CHANNELS_DONE_FLAG_EXCHANGED);
    CHECK_EQ_U64(test, reply->result.exchanged, 1);
    CHECK_EQ_U64(test, reply->done_arg.remote_id_bytes, 0);
    CHECK_EQ_U64(test, reply->done_arg.error_code, 0);
    CHECK_EQ_U64(test, reply->error_message_bytes, 0);
}

static void t_duplicate_send_post_id_is_bad_answer(ctest_t *test) {
    const facebook_parse_output *reply = run_parse(1, 200,
        "{\"id\":\"123\",\"post_id\":\"100_200\",\"post_id\":\"100_201\"}", true);
    CHECK_EQ_U64(test, reply->result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, reply->done_arg.flags, CHANNELS_DONE_FLAG_EXCHANGED);
    CHECK_EQ_U64(test, reply->result.exchanged, 1);
    CHECK_EQ_U64(test, reply->done_arg.remote_id_bytes, 0);
    CHECK_EQ_U64(test, reply->done_arg.error_code, 0);
    CHECK_EQ_U64(test, reply->error_message_bytes, 0);
}

static void t_duplicate_success_is_bad_answer(ctest_t *test) {
    const facebook_parse_output *reply =
        run_parse(2, 200, "{\"success\":true,\"success\":true}", false);
    CHECK_EQ_U64(test, reply->result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, reply->done_arg.flags, CHANNELS_DONE_FLAG_EXCHANGED);
    CHECK_EQ_U64(test, reply->result.exchanged, 1);
    CHECK_EQ_U64(test, reply->done_arg.error_code, 0);
    CHECK_EQ_U64(test, reply->error_message_bytes, 0);
    reply = run_parse(3, 200, "{\"success\":true,\"success\":false}", false);
    CHECK_EQ_U64(test, reply->result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, reply->done_arg.flags, CHANNELS_DONE_FLAG_EXCHANGED);
}

static void t_repeated_unread_success_keys_are_ignored(ctest_t *test) {
    const facebook_parse_output *reply =
        run_parse(1, 200, "{\"id\":\"100_200\",\"extra\":1,\"extra\":2}", false);
    CHECK_EQ_U64(test, reply->result.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, reply->done_arg.remote_id_bytes, 7);
    CHECK_EQ_MEM(test, reply->done_arg.remote_id, reply->done_arg.remote_id_bytes, "100_200", 7);
    reply = run_parse(2, 200, "{\"extra\":1,\"extra\":2,\"success\":true}", false);
    CHECK_EQ_U64(test, reply->result.outcome, OUTCALL_OUTCOME_OK);
}

static void t_repeated_unread_error_keys_are_ignored(ctest_t *test) {
    const facebook_parse_output *reply = run_parse(1, 400,
        "{\"error\":{\"message\":\"Blocked\",\"code\":100,\"type\":\"a\",\"type\":\"b\"},\"trace\":1,\"trace\":2}",
        false);
    CHECK_EQ_U64(test, reply->result.outcome, OUTCALL_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, reply->done_arg.flags, CHANNELS_DONE_FLAG_EXCHANGED);
    CHECK_EQ_U64(test, reply->done_arg.error_code, 100);
    CHECK_EQ_MEM(test, reply->error_message, reply->error_message_bytes, "Blocked", 7);
}

static uint8_t outcome_of_error(uint16_t operation, uint32_t code) {
    core_buf_t buf;
    if (!core_buf_init(&buf, parse_body, sizeof parse_body)) return UINT8_MAX;
    core_buf_put_str(&buf, core_str_from_cstr("{\"error\":{\"message\":\"No\",\"type\":\"OAuthException\",\"code\":"));
    core_buf_put_u64(&buf, code);
    core_buf_put_str(&buf, core_str_from_cstr("}}"));
    parse_body[core_buf_len(&buf)] = '\0';
    return run_parse(operation, 403, parse_body, false)->result.outcome;
}

static void t_a_missing_right_to_change_a_post_refuses_only_that_post(ctest_t *test) {
    static const uint32_t rights[] = {10, 200, 250, 299};
    for (size_t index = 0; index < sizeof rights / sizeof rights[0]; index++) {
        CHECK_EQ_U64(test, outcome_of_error(CHANNELS_OP_EDIT, rights[index]), OUTCALL_OUTCOME_REFUSED);
        CHECK_EQ_U64(test, outcome_of_error(CHANNELS_OP_DELETE, rights[index]), OUTCALL_OUTCOME_REFUSED);
        CHECK_EQ_U64(test, parse_out.result.http_status, 403);
        CHECK_EQ_U64(test, parse_out.done_arg.error_code, rights[index]);
        CHECK_EQ_U64(test, outcome_of_error(CHANNELS_OP_SEND, rights[index]), OUTCALL_OUTCOME_UNAUTHORIZED);
        CHECK_EQ_U64(test, outcome_of_error(CHANNELS_OP_CHECK, rights[index]), OUTCALL_OUTCOME_UNAUTHORIZED);
    }
    CHECK_EQ_U64(test, outcome_of_error(CHANNELS_OP_EDIT, 190), OUTCALL_OUTCOME_UNAUTHORIZED);
    CHECK_EQ_U64(test, outcome_of_error(CHANNELS_OP_DELETE, 190), OUTCALL_OUTCOME_UNAUTHORIZED);
}

CTEST_SUITE("facebook_parse",
            {"send_text_ok_returns_compound_remote_id", t_send_text_ok_returns_compound_remote_id},
            {"send_photo_ok_returns_post_id_not_photo_id", t_send_photo_ok_returns_post_id_not_photo_id},
            {"edit_and_delete_require_boolean_success_true", t_edit_and_delete_require_boolean_success_true},
            {"token_and_permission_errors_are_unauthorized", t_token_and_permission_errors_are_unauthorized},
            {"rate_limit_codes_and_http_429_default_to_360_seconds",
             t_rate_limit_codes_and_http_429_default_to_360_seconds},
            {"param_and_policy_errors_refuse_and_keep_sanitized_message",
             t_param_and_policy_errors_refuse_and_keep_sanitized_message},
            {"ambiguous_errors_5xx_and_bad_bodies_never_fail_cleanly",
             t_ambiguous_errors_5xx_and_bad_bodies_never_fail_cleanly},
            {"driver_failures_preserve_exchanged_ambiguity", t_driver_failures_preserve_exchanged_ambiguity},
            {"duplicate_send_id_is_bad_answer", t_duplicate_send_id_is_bad_answer},
            {"duplicate_send_post_id_is_bad_answer", t_duplicate_send_post_id_is_bad_answer},
            {"duplicate_success_is_bad_answer", t_duplicate_success_is_bad_answer},
            {"repeated_unread_success_keys_are_ignored", t_repeated_unread_success_keys_are_ignored},
            {"repeated_unread_error_keys_are_ignored", t_repeated_unread_error_keys_are_ignored},
            {"a_missing_right_to_change_a_post_refuses_only_that_post", t_a_missing_right_to_change_a_post_refuses_only_that_post})
