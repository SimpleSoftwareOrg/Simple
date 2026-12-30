#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/telegram/tests/telegram_bench.h"

static unsigned char parse_scratch[TELEGRAM_PARSE_JSON_SCRATCH];

static void parse_case(uint16_t status, uint32_t retry_hdr, const char *json, telegram_parsed *parsed) {
    outcall_answered event = tg_bench_make_answered(9u, status, 0u, 1u);
    telegram_parse_input input = {
        .event = &event,
        .call_ref = NULL,
        .scratch = parse_scratch,
        .scratch_cap = sizeof parse_scratch,
        .body = json != NULL ? core_str_from_cstr(json) : (core_str_t){NULL, 0},
        .operation = CHANNELS_OP_SEND,
    };
    event.retry_after_s = retry_hdr;
    (void)telegram_parse_answer(&input, parsed);
}

static void parse_drv(const outcall_answered *event, telegram_parsed *parsed) {
    telegram_parse_input input = {
        .event = event,
        .call_ref = NULL,
        .scratch = parse_scratch,
        .scratch_cap = sizeof parse_scratch,
        .body = (core_str_t){NULL, 0},
        .operation = CHANNELS_OP_SEND,
    };
    (void)telegram_parse_answer(&input, parsed);
}

static uint8_t flags_of(const telegram_parsed *parsed) {
    channels_done_arg done;
    memcpy(&done, parsed->result.done_arg, sizeof done);
    return done.flags;
}

static uint32_t err_code_of(const telegram_parsed *parsed) {
    channels_done_arg done;
    memcpy(&done, parsed->result.done_arg, sizeof done);
    return done.error_code;
}

static void t_rate_limited_429_uses_retry_after_and_clamps_to_3600(ctest_t *test) {
    telegram_parsed parsed;
    parse_case(429u, 0u, tg_fx_err_429_120, &parsed);
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_LIMITED);
    CHECK_EQ_U64(test, parsed.result.retry_after_s, 120);
    CHECK_EQ_U64(test, flags_of(&parsed), CHANNELS_DONE_FLAG_EXCHANGED);
    parse_case(429u, 0u, tg_fx_err_429_9999, &parsed);
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_LIMITED);
    CHECK_EQ_U64(test, parsed.result.retry_after_s, 3600);
    parse_case(429u, 90u, tg_fx_err_429_no_params, &parsed);
    CHECK_EQ_U64(test, parsed.result.retry_after_s, 90);
}

static void t_bad_request_400_reports_refused_and_description(ctest_t *test) {
    telegram_parsed parsed;
    core_str_t desc;
    parse_case(400u, 0u, tg_fx_err_400_entities, &parsed);
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, parsed.result.http_status, 400);
    CHECK_EQ_U64(test, err_code_of(&parsed), 400);
    CHECK_EQ_U64(test, flags_of(&parsed), CHANNELS_DONE_FLAG_EXCHANGED);
    desc = (core_str_t){parsed.description, parsed.desc_bytes};
    CHECK(test, tg_bench_str_is(desc, "Bad Request: message text is invalid"));
}

static void t_description_truncates_safely_at_128_utf8_bytes(ctest_t *test) {
    static char long_json[320];
    const char head[] = "{\"ok\":false,\"error_code\":400,\"description\":\"";
    const char tail[] = "\"}";
    size_t pos = sizeof head - 1u;
    telegram_parsed parsed;
    memcpy(long_json, head, pos);
    for (size_t idx = 0; idx < 70; idx++) {
        long_json[pos] = (char)0xD0u;
        long_json[pos + 1u] = (char)0x91u;
        pos += 2u;
    }
    memcpy(long_json + pos, tail, sizeof tail);
    parse_case(400u, 0u, long_json, &parsed);
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, parsed.desc_bytes, 128);
}

static void t_unauthorized_401_and_forbidden_403_report_unauthorized(ctest_t *test) {
    telegram_parsed parsed;
    parse_case(401u, 0u, tg_fx_err_401, &parsed);
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_UNAUTHORIZED);
    CHECK_EQ_U64(test, err_code_of(&parsed), 401);
    parse_case(403u, 0u, tg_fx_err_403, &parsed);
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_UNAUTHORIZED);
    CHECK_EQ_U64(test, err_code_of(&parsed), 403);
}

static void t_server_5xx_reports_unknown_exchanged_never_clean_failure(ctest_t *test) {
    telegram_parsed parsed;
    parse_case(500u, 0u, tg_fx_err_500, &parsed);
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_UNKNOWN);
    CHECK_EQ_U64(test, parsed.result.exchanged, 1);
    CHECK_EQ_U64(test, flags_of(&parsed), CHANNELS_DONE_FLAG_EXCHANGED);
    parse_case(502u, 0u, tg_fx_err_502_html, &parsed);
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_UNKNOWN);
    CHECK_EQ_U64(test, parsed.result.exchanged, 1);
    parse_case(503u, 0u, tg_fx_err_503, &parsed);
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_UNKNOWN);
    CHECK_EQ_U64(test, parsed.result.retry_after_s, 45);
}

static void check_drv(ctest_t *test, const outcall_answered *event, uint8_t want_outcome, uint8_t want_flags) {
    telegram_parsed parsed;
    parse_drv(event, &parsed);
    CHECK_EQ_U64(test, parsed.result.outcome, want_outcome);
    CHECK_EQ_U64(test, flags_of(&parsed), want_flags);
}

static void t_driver_failures_map_exchanged_and_not_sent_correctly(ctest_t *test) {
    static outcall_answered unsent_timeout;
    static outcall_answered sent_timeout;
    static outcall_answered no_secret;
    static outcall_answered again;
    static outcall_answered bad;
    unsent_timeout = tg_bench_make_answered(1u, 0u, 3u, 0u);
    sent_timeout = tg_bench_make_answered(2u, 0u, 3u, 1u);
    no_secret = tg_bench_make_answered(3u, 0u, 6u, 0u);
    again = tg_bench_make_answered(4u, 0u, 9u, 0u);
    bad = tg_bench_make_answered(5u, 200u, 5u, 1u);
    check_drv(test, &unsent_timeout, OUTCALL_OUTCOME_TIMEOUT, CHANNELS_DONE_FLAG_NOT_SENT);
    check_drv(test, &sent_timeout, OUTCALL_OUTCOME_TIMEOUT, CHANNELS_DONE_FLAG_EXCHANGED);
    check_drv(test, &no_secret, OUTCALL_OUTCOME_NOT_CONFIGURED, CHANNELS_DONE_FLAG_NOT_SENT);
    check_drv(test, &again, OUTCALL_OUTCOME_UNKNOWN, CHANNELS_DONE_FLAG_EXCHANGED);
    check_drv(test, &bad, OUTCALL_OUTCOME_BAD_ANSWER, CHANNELS_DONE_FLAG_EXCHANGED);
}

static void t_bad_json_shapes_report_bad_answer_unknown(ctest_t *test) {
    static const char *const bad_list[] = {
        tg_fx_bad_no_ok, tg_fx_bad_ok_string, tg_fx_bad_no_result, tg_fx_bad_no_msg_id,
        tg_fx_bad_zero_msg_id, tg_fx_bad_neg_msg_id, tg_fx_bad_frac_msg_id, tg_fx_bad_dup_ok,
        tg_fx_bad_dup_msg_id, tg_fx_bad_trailing, tg_fx_bad_truncated, "", "not json"
    };
    static outcall_answered del_ev;
    static telegram_parsed parsed;
    telegram_parse_input del_in;
    for (size_t idx = 0; idx < sizeof bad_list / sizeof bad_list[0]; idx++) {
        parse_case(200u, 0u, bad_list[idx], &parsed);
        CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
        CHECK_EQ_U64(test, parsed.result.exchanged, 1);
        CHECK_EQ_U64(test, flags_of(&parsed), CHANNELS_DONE_FLAG_EXCHANGED);
    }
    del_ev = tg_bench_make_answered(10u, 200u, 0u, 1u);
    del_in = (telegram_parse_input){.event = &del_ev, .scratch = parse_scratch, .scratch_cap = sizeof parse_scratch,
                                    .body = core_str_from_cstr(tg_fx_bad_delete_false),
                                    .operation = CHANNELS_OP_DELETE};
    CHECK(test, telegram_parse_answer(&del_in, &parsed));
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
}

static void t_proxy_wrapped_200_ok_false_classifies_by_error_code(ctest_t *test) {
    telegram_parsed parsed;
    parse_case(200u, 0u, tg_fx_ok_false_200_429, &parsed);
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_LIMITED);
    CHECK_EQ_U64(test, parsed.result.retry_after_s, 75);
    parse_case(200u, 0u, tg_fx_ok_false_200_400, &parsed);
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_REFUSED);
}

static uint8_t outcome_of_operation(uint16_t operation, uint16_t status, const char *json) {
    outcall_answered event = tg_bench_make_answered(9u, status, 0u, 1u);
    telegram_parse_input input = {.event = &event, .scratch = parse_scratch, .scratch_cap = sizeof parse_scratch,
                                  .body = core_str_from_cstr(json), .operation = operation};
    telegram_parsed parsed;
    (void)telegram_parse_answer(&input, &parsed);
    return parsed.result.http_status == status ? parsed.result.outcome : UINT8_MAX;
}

static void t_a_missing_right_to_change_a_post_refuses_only_that_post(ctest_t *test) {
    static const uint16_t changes[] = {CHANNELS_OP_EDIT, CHANNELS_OP_DELETE};
    for (size_t index = 0; index < 2u; index++) {
        CHECK_EQ_U64(test, outcome_of_operation(changes[index], 403u, tg_fx_err_403), OUTCALL_OUTCOME_REFUSED);
        CHECK_EQ_U64(test, outcome_of_operation(changes[index], 403u, "not json"), OUTCALL_OUTCOME_REFUSED);
        CHECK_EQ_U64(test, outcome_of_operation(changes[index], 401u, tg_fx_err_401), OUTCALL_OUTCOME_UNAUTHORIZED);
        CHECK_EQ_U64(test, outcome_of_operation(changes[index], 401u, "not json"), OUTCALL_OUTCOME_UNAUTHORIZED);
        CHECK_EQ_U64(test, outcome_of_operation(changes[index], 404u, "{\"ok\":false,\"error_code\":404,\"description\":\"Not Found\"}"),
                     OUTCALL_OUTCOME_UNAUTHORIZED);
    }
    CHECK_EQ_U64(test, outcome_of_operation(CHANNELS_OP_SEND, 403u, tg_fx_err_403), OUTCALL_OUTCOME_UNAUTHORIZED);
    CHECK_EQ_U64(test, outcome_of_operation(CHANNELS_OP_SEND, 403u, "not json"), OUTCALL_OUTCOME_UNAUTHORIZED);
}

static void t_a_5xx_decides_nothing_whatever_code_it_names(ctest_t *test) {
    static const uint16_t operations[] = {CHANNELS_OP_SEND, CHANNELS_OP_EDIT, CHANNELS_OP_DELETE};
    static const char *const bodies[] = {
        "{\"ok\":false,\"error_code\":401}", "{\"ok\":false,\"error_code\":403}", "{\"ok\":false,\"error_code\":404}",
        "{\"ok\":false,\"error_code\":413}", "{\"ok\":false,\"error_code\":429,\"parameters\":{\"retry_after\":5}}",
        "{\"ok\":false,\"error_code\":400,\"description\":\"Bad Request: chat not found\"}",
        "{\"ok\":false,\"error_code\":400,\"description\":\"Bad Request: message is not modified\"}",
        "{\"ok\":false,\"error_code\":400,\"description\":\"Bad Request: message to delete not found\"}"};
    for (size_t row = 0; row < 3u * 8u; row++) {
        CHECK_EQ_U64(test, outcome_of_operation(operations[row % 3u], 500u, bodies[row / 3u]), OUTCALL_OUTCOME_UNKNOWN);
        CHECK_EQ_U64(test, outcome_of_operation(operations[row % 3u], 599u, bodies[row / 3u]), OUTCALL_OUTCOME_UNKNOWN);
    }
}

CTEST_SUITE("telegram_parse_error",
            {"rate_limited_429_uses_retry_after_and_clamps_to_3600",
             t_rate_limited_429_uses_retry_after_and_clamps_to_3600},
            {"bad_request_400_reports_refused_and_description", t_bad_request_400_reports_refused_and_description},
            {"description_truncates_safely_at_128_utf8_bytes", t_description_truncates_safely_at_128_utf8_bytes},
            {"unauthorized_401_and_forbidden_403_report_unauthorized",
             t_unauthorized_401_and_forbidden_403_report_unauthorized},
            {"server_5xx_reports_unknown_exchanged_never_clean_failure",
             t_server_5xx_reports_unknown_exchanged_never_clean_failure},
            {"a_5xx_decides_nothing_whatever_code_it_names", t_a_5xx_decides_nothing_whatever_code_it_names},
            {"driver_failures_map_exchanged_and_not_sent_correctly",
             t_driver_failures_map_exchanged_and_not_sent_correctly},
            {"bad_json_shapes_report_bad_answer_unknown", t_bad_json_shapes_report_bad_answer_unknown},
            {"proxy_wrapped_200_ok_false_classifies_by_error_code",
             t_proxy_wrapped_200_ok_false_classifies_by_error_code},
            {"a_missing_right_to_change_a_post_refuses_only_that_post", t_a_missing_right_to_change_a_post_refuses_only_that_post})
