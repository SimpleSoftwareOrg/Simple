#include "ctest/ctest.h"
#include "systems/posting/channels/gbp/tests/gbp_parse_bench.h"

static gbp_parse_scratch scratch;
static gbp_parsed parsed;

static void t_400_invalid_argument_and_failed_precondition_keep_message(ctest_t *test) {
    static const char invalid_arg[] =
        "{\"error\":{\"code\":400,\"message\":\"Summary too long\",\"status\":\"INVALID_ARGUMENT\"}}";
    static const char failed_pre[] =
        "{\"error\":{\"code\":400,\"message\":\"Policy violation\",\"status\":\"FAILED_PRECONDITION\"}}";
    gbp_parse_input input = gbp_pbench_input(CHANNELS_OP_SEND, 400, invalid_arg);
    channels_done_arg done;
    gbp_parse_answer(&input, &scratch, &parsed);
    done = gbp_pbench_done_of(&parsed.result);
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, parsed.error_kind, GBP_ERR_INVALID_ARGUMENT);
    CHECK_EQ_U64(test, done.error_code, 400);
    CHECK(test, core_str_eq((core_str_t){parsed.message, parsed.message_bytes}, core_str_from_cstr("Summary too long")));
    input = gbp_pbench_input(CHANNELS_OP_SEND, 400, failed_pre);
    gbp_parse_answer(&input, &scratch, &parsed);
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, parsed.error_kind, GBP_ERR_FAILED_PRECONDITION);
    input = gbp_pbench_input(CHANNELS_OP_SEND, 400, "not-json");
    gbp_parse_answer(&input, &scratch, &parsed);
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
}

static void t_401_requests_refresh_and_403_is_permission_denied(ctest_t *test) {
    static const char unauth[] =
        "{\"error\":{\"code\":401,\"message\":\"Invalid credentials\",\"status\":\"UNAUTHENTICATED\"}}";
    static const char denied[] =
        "{\"error\":{\"code\":403,\"message\":\"Forbidden\",\"status\":\"PERMISSION_DENIED\"}}";
    gbp_parse_input input = gbp_pbench_input(CHANNELS_OP_SEND, 401, unauth);
    gbp_parse_answer(&input, &scratch, &parsed);
    channels_done_arg done;
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_UNAUTHORIZED);
    CHECK_EQ_U64(test, parsed.error_kind, GBP_ERR_UNAUTHENTICATED);
    CHECK_EQ_U64(test, parsed.refresh_then_retry, 1);
    done = gbp_pbench_done_of(&parsed.result);
    CHECK_EQ_U64(test, done.flags, CHANNELS_DONE_FLAG_EXCHANGED | CHANNELS_DONE_FLAG_REFRESH);
    input = gbp_pbench_input(CHANNELS_OP_SEND, 403, denied);
    gbp_parse_answer(&input, &scratch, &parsed);
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_UNAUTHORIZED);
    CHECK_EQ_U64(test, parsed.error_kind, GBP_ERR_PERMISSION_DENIED);
    CHECK_EQ_U64(test, parsed.refresh_then_retry, 0);
    done = gbp_pbench_done_of(&parsed.result);
    CHECK_EQ_U64(test, done.flags, CHANNELS_DONE_FLAG_EXCHANGED);
}

static void t_404_on_edit_or_delete_marks_absent(ctest_t *test) {
    static const char missing[] =
        "{\"error\":{\"code\":404,\"message\":\"Post not found\",\"status\":\"NOT_FOUND\"}}";
    gbp_parse_input input = gbp_pbench_input(CHANNELS_OP_DELETE, 404, missing);
    channels_done_arg done;
    gbp_parse_answer(&input, &scratch, &parsed);
    done = gbp_pbench_done_of(&parsed.result);
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, parsed.gone_absent, 1);
    CHECK_EQ_U64(test, done.check_verdict, CHANNELS_CHECK_ABSENT);
    input = gbp_pbench_input(CHANNELS_OP_EDIT, 404, missing);
    gbp_parse_answer(&input, &scratch, &parsed);
    CHECK_EQ_U64(test, parsed.gone_absent, 1);
    input = gbp_pbench_input(CHANNELS_OP_SEND, 404, missing);
    gbp_parse_answer(&input, &scratch, &parsed);
    CHECK_EQ_U64(test, parsed.gone_absent, 0);
}

static void t_429_is_rate_limited_with_retry_after_clamped_at_3600(ctest_t *test) {
    static const char limited[] =
        "{\"error\":{\"code\":429,\"message\":\"Quota exceeded\",\"status\":\"RESOURCE_EXHAUSTED\"}}";
    gbp_parse_input input = gbp_pbench_input(CHANNELS_OP_SEND, 429, limited);
    input.answered.retry_after_s = 120;
    gbp_parse_answer(&input, &scratch, &parsed);
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_LIMITED);
    CHECK_EQ_U64(test, parsed.result.retry_after_s, 120);
    input.answered.retry_after_s = 9000;
    gbp_parse_answer(&input, &scratch, &parsed);
    CHECK_EQ_U64(test, parsed.result.retry_after_s, 3600);
}

static void t_500_503_and_post_send_cut_are_unknown(ctest_t *test) {
    gbp_parse_input input = gbp_pbench_input(CHANNELS_OP_SEND, 500, "boom");
    gbp_parse_answer(&input, &scratch, &parsed);
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_UNKNOWN);
    CHECK_EQ_U64(test, parsed.result.exchanged, 1);
    input = gbp_pbench_input(CHANNELS_OP_SEND, 503, "");
    gbp_parse_answer(&input, &scratch, &parsed);
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_UNKNOWN);
    input = gbp_pbench_input(CHANNELS_OP_SEND, 0, "");
    input.answered.outcome = GBP_DRIVER_TIMEOUT;
    input.answered.exchanged = 1;
    gbp_parse_answer(&input, &scratch, &parsed);
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_TIMEOUT);
    CHECK_EQ_U64(test, parsed.result.exchanged, 1);
    input.answered.outcome = GBP_DRIVER_UNREACHABLE;
    input.answered.exchanged = 0;
    gbp_parse_answer(&input, &scratch, &parsed);
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_UNREACHABLE);
    CHECK_EQ_U64(test, parsed.result.exchanged, 0);
}

static void t_token_refresh_verdicts(ctest_t *test) {
    gbp_parse_input input = gbp_pbench_input(CHANNELS_OP_TOKEN_REFRESH, 200, "");
    channels_done_arg done;
    input.answered.captured = 1;
    input.answered.plain_count = 1;
    input.answered.plain_state[GBP_PLAIN_EXPIRES_IN] = 1;
    input.answered.plain_number[GBP_PLAIN_EXPIRES_IN] = 3599;
    gbp_parse_answer(&input, &scratch, &parsed);
    done = gbp_pbench_done_of(&parsed.result);
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, done.flags, CHANNELS_DONE_FLAG_EXCHANGED | CHANNELS_DONE_FLAG_CAPTURED);
    CHECK_EQ_U64(test, done.expires_in_s, 3599);
    input.answered.captured = 0;
    gbp_parse_answer(&input, &scratch, &parsed);
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    input.answered.status = 400;
    gbp_parse_answer(&input, &scratch, &parsed);
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_UNAUTHORIZED);
    input.answered.status = 503;
    gbp_parse_answer(&input, &scratch, &parsed);
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_UNKNOWN);
}

static uint8_t outcome_of_operation(uint16_t operation, uint16_t status, const char *body) {
    gbp_parse_input input = gbp_pbench_input(operation, status, body);
    gbp_parse_answer(&input, &scratch, &parsed);
    return parsed.result.http_status == status ? parsed.result.outcome : UINT8_MAX;
}

static void t_a_missing_right_to_change_a_post_refuses_only_that_post(ctest_t *test) {
    static const char denied[] = "{\"error\":{\"code\":403,\"message\":\"Forbidden\",\"status\":\"PERMISSION_DENIED\"}}";
    static const char unauth[] = "{\"error\":{\"code\":401,\"message\":\"Bad token\",\"status\":\"UNAUTHENTICATED\"}}";
    static const uint16_t changes[] = {CHANNELS_OP_EDIT, CHANNELS_OP_DELETE};
    for (size_t index = 0; index < 2u; index++) {
        CHECK_EQ_U64(test, outcome_of_operation(changes[index], 403, denied), OUTCALL_OUTCOME_REFUSED);
        CHECK_EQ_U64(test, parsed.error_kind, GBP_ERR_PERMISSION_DENIED);
        CHECK_EQ_U64(test, parsed.gone_absent, 0);
        CHECK_EQ_U64(test, gbp_pbench_done_of(&parsed.result).flags, CHANNELS_DONE_FLAG_EXCHANGED);
        CHECK_EQ_U64(test, outcome_of_operation(changes[index], 401, unauth), OUTCALL_OUTCOME_UNAUTHORIZED);
        CHECK_EQ_U64(test, parsed.refresh_then_retry, 1);
    }
    CHECK_EQ_U64(test, outcome_of_operation(CHANNELS_OP_SEND, 403, denied), OUTCALL_OUTCOME_UNAUTHORIZED);
    CHECK_EQ_U64(test, outcome_of_operation(CHANNELS_OP_CHECK, 403, denied), OUTCALL_OUTCOME_UNAUTHORIZED);
}

CTEST_SUITE("gbp_parse_error",
            {"400_invalid_argument_and_failed_precondition_keep_message",
             t_400_invalid_argument_and_failed_precondition_keep_message},
            {"401_requests_refresh_and_403_is_permission_denied",
             t_401_requests_refresh_and_403_is_permission_denied},
            {"404_on_edit_or_delete_marks_absent", t_404_on_edit_or_delete_marks_absent},
            {"429_is_rate_limited_with_retry_after_clamped_at_3600",
             t_429_is_rate_limited_with_retry_after_clamped_at_3600},
            {"500_503_and_post_send_cut_are_unknown", t_500_503_and_post_send_cut_are_unknown},
            {"token_refresh_verdicts", t_token_refresh_verdicts},
            {"a_missing_right_to_change_a_post_refuses_only_that_post", t_a_missing_right_to_change_a_post_refuses_only_that_post})
