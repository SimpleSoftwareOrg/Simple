#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/telegram/tests/telegram_bench.h"

static unsigned char telegram_refusal_parse_scratch[TELEGRAM_PARSE_JSON_SCRATCH];

static void telegram_refusal_parse_json(uint16_t status, uint32_t retry_header,
                                        const char *json, telegram_parsed *parsed) {
    outcall_answered event = tg_bench_make_answered(5u, status, 0u, 1u);
    telegram_parse_input input = {
        .event = &event,
        .call_ref = NULL,
        .scratch = telegram_refusal_parse_scratch,
        .scratch_cap = sizeof telegram_refusal_parse_scratch,
        .body = json != NULL ? core_str_from_cstr(json) : (core_str_t){NULL, 0},
        .operation = CHANNELS_OP_SEND,
    };
    event.retry_after_s = retry_header;
    (void)telegram_parse_answer(&input, parsed);
}

static void telegram_refusal_parse_driver(uint8_t outcome, uint8_t exchanged,
                                          uint16_t status, telegram_parsed *parsed) {
    outcall_answered event = tg_bench_make_answered(5u, status, outcome, exchanged);
    telegram_parse_input input = {
        .event = &event,
        .call_ref = NULL,
        .scratch = telegram_refusal_parse_scratch,
        .scratch_cap = sizeof telegram_refusal_parse_scratch,
        .body = (core_str_t){NULL, 0},
        .operation = CHANNELS_OP_SEND,
    };
    (void)telegram_parse_answer(&input, parsed);
}

static uint8_t telegram_refusal_flags_of(const telegram_parsed *parsed) {
    channels_done_arg done;
    memcpy(&done, parsed->result.done_arg, sizeof done);
    return done.flags;
}

static uint32_t telegram_refusal_error_code_of(const telegram_parsed *parsed) {
    channels_done_arg done;
    memcpy(&done, parsed->result.done_arg, sizeof done);
    return done.error_code;
}

static bool telegram_refusal_remote_is(const telegram_parsed *parsed, const char *expected) {
    channels_done_arg done;
    memcpy(&done, parsed->result.done_arg, sizeof done);
    return tg_bench_str_is((core_str_t){done.remote_id, done.remote_id_bytes}, expected);
}

static void t_telegram_refusal_parse_null_arguments(ctest_t *test) {
    telegram_parsed parsed;
    outcall_answered event = tg_bench_make_answered(5u, 200u, 0u, 1u);
    telegram_parse_input input = {
        .event = &event,
        .scratch = telegram_refusal_parse_scratch,
        .scratch_cap = sizeof telegram_refusal_parse_scratch,
        .body = core_str_from_cstr("{}"),
        .operation = CHANNELS_OP_SEND,
    };
    CHECK(test, !telegram_parse_answer(&input, NULL));
    CHECK(test, !telegram_parse_answer(NULL, &parsed));
    input.event = NULL;
    CHECK(test, !telegram_parse_answer(&input, &parsed));
}

static void t_telegram_refusal_parse_driver_unreachable_and_tls(ctest_t *test) {
    telegram_parsed parsed;
    telegram_refusal_parse_driver(1u, 0u, 0u, &parsed);
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_UNREACHABLE);
    CHECK_EQ_U64(test, parsed.result.exchanged, 0);
    CHECK_EQ_U64(test, telegram_refusal_flags_of(&parsed), CHANNELS_DONE_FLAG_NOT_SENT);
    telegram_refusal_parse_driver(1u, 1u, 0u, &parsed);
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_UNREACHABLE);
    CHECK_EQ_U64(test, parsed.result.exchanged, 1);
    CHECK_EQ_U64(test, telegram_refusal_flags_of(&parsed), CHANNELS_DONE_FLAG_EXCHANGED);
    telegram_refusal_parse_driver(2u, 0u, 0u, &parsed);
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_UNREACHABLE);
    CHECK_EQ_U64(test, parsed.result.exchanged, 0);
    CHECK_EQ_U64(test, telegram_refusal_flags_of(&parsed), CHANNELS_DONE_FLAG_NOT_SENT);
    telegram_refusal_parse_driver(2u, 1u, 0u, &parsed);
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_UNREACHABLE);
    CHECK_EQ_U64(test, parsed.result.exchanged, 1);
    CHECK_EQ_U64(test, telegram_refusal_flags_of(&parsed), CHANNELS_DONE_FLAG_EXCHANGED);
}

static void t_telegram_refusal_parse_driver_too_large_and_no_room(ctest_t *test) {
    telegram_parsed parsed;
    telegram_refusal_parse_driver(4u, 0u, 200u, &parsed);
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, parsed.result.exchanged, 1);
    CHECK_EQ_U64(test, telegram_refusal_flags_of(&parsed), CHANNELS_DONE_FLAG_EXCHANGED);
    telegram_refusal_parse_driver(8u, 1u, 200u, &parsed);
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, parsed.result.exchanged, 1);
    CHECK_EQ_U64(test, telegram_refusal_flags_of(&parsed), CHANNELS_DONE_FLAG_EXCHANGED);
}

static void t_telegram_refusal_parse_unread_answer_goes_by_its_status(ctest_t *test) {
    static const uint8_t causes[] = {4u, 8u};
    static const struct { uint16_t status; uint8_t outcome; } cases[] = {
        {0u, OUTCALL_OUTCOME_BAD_ANSWER},   {200u, OUTCALL_OUTCOME_BAD_ANSWER},   {400u, OUTCALL_OUTCOME_BAD_ANSWER},
        {404u, OUTCALL_OUTCOME_BAD_ANSWER}, {401u, OUTCALL_OUTCOME_UNAUTHORIZED}, {413u, OUTCALL_OUTCOME_TOO_LARGE},
        {429u, OUTCALL_OUTCOME_LIMITED},    {500u, OUTCALL_OUTCOME_UNKNOWN},      {599u, OUTCALL_OUTCOME_UNKNOWN}};
    for (size_t index = 0; index < sizeof cases / sizeof cases[0] * sizeof causes; index++) {
        size_t row = index / sizeof causes;
        telegram_parsed parsed;
        telegram_refusal_parse_driver(causes[index % sizeof causes], 1u, cases[row].status, &parsed);
        CHECK_EQ_U64(test, parsed.result.outcome, cases[row].outcome);
        CHECK_EQ_U64(test, parsed.result.exchanged, 1);
        CHECK_EQ_U64(test, telegram_refusal_flags_of(&parsed), CHANNELS_DONE_FLAG_EXCHANGED);
    }
}

static void t_telegram_refusal_parse_driver_busy_and_above_nine(ctest_t *test) {
    telegram_parsed parsed;
    telegram_refusal_parse_driver(7u, 0u, 200u, &parsed);
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_LIMITED);
    CHECK_EQ_U64(test, parsed.result.exchanged, 1);
    CHECK_EQ_U64(test, telegram_refusal_flags_of(&parsed), CHANNELS_DONE_FLAG_EXCHANGED);
    telegram_refusal_parse_driver(10u, 0u, 200u, &parsed);
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_UNKNOWN);
    CHECK_EQ_U64(test, parsed.result.exchanged, 1);
    CHECK_EQ_U64(test, telegram_refusal_flags_of(&parsed), CHANNELS_DONE_FLAG_EXCHANGED);
}

static void t_telegram_refusal_parse_http_413_too_large(ctest_t *test) {
    static const char body[] =
        "{\"ok\":false,\"error_code\":413,\"description\":\"Request Entity Too Large\"}";
    telegram_parsed parsed;
    telegram_refusal_parse_json(413u, 0u, body, &parsed);
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_TOO_LARGE);
    CHECK_EQ_U64(test, parsed.result.http_status, 413);
    CHECK_EQ_U64(test, telegram_refusal_error_code_of(&parsed), 413);
    CHECK_EQ_U64(test, telegram_refusal_flags_of(&parsed), CHANNELS_DONE_FLAG_EXCHANGED);
    CHECK_EQ_U64(test, parsed.desc_bytes, 24);
}

static void t_telegram_refusal_parse_content_refusal_statuses(ctest_t *test) {
    static const uint16_t statuses[] = {406u, 415u, 422u};
    static const char *const bodies[] = {
        "{\"ok\":false,\"error_code\":406,\"description\":\"Not Acceptable\"}",
        "{\"ok\":false,\"error_code\":415,\"description\":\"Unsupported Media\"}",
        "{\"ok\":false,\"error_code\":422,\"description\":\"Unprocessable\"}",
    };
    telegram_parsed parsed;
    for (size_t index = 0; index < 3u; index++) {
        telegram_refusal_parse_json(statuses[index], 0u, bodies[index], &parsed);
        CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_REFUSED);
        CHECK_EQ_U64(test, parsed.result.http_status, statuses[index]);
        CHECK_EQ_U64(test, telegram_refusal_error_code_of(&parsed), statuses[index]);
        CHECK_EQ_U64(test, telegram_refusal_flags_of(&parsed), CHANNELS_DONE_FLAG_EXCHANGED);
    }
}

static void telegram_refusal_check_delete(ctest_t *test, uint16_t status, const char *body, uint8_t outcome) {
    outcall_answered event = tg_bench_make_answered(5u, status, 0u, 1u);
    telegram_parse_input input = {.event = &event, .scratch = telegram_refusal_parse_scratch,
                                  .scratch_cap = sizeof telegram_refusal_parse_scratch,
                                  .body = core_str_from_cstr(body), .operation = CHANNELS_OP_DELETE};
    telegram_parsed parsed;
    CHECK(test, telegram_parse_answer(&input, &parsed));
    CHECK_EQ_U64(test, parsed.result.outcome, outcome);
}

static void t_telegram_refusal_parse_delete_is_done_only_when_the_message_is_gone(ctest_t *test) {
    telegram_refusal_check_delete(
        test, 400u, "{\"ok\":false,\"error_code\":400,\"description\":\"Bad Request: message to delete not found\"}",
        OUTCALL_OUTCOME_OK);
    telegram_refusal_check_delete(
        test, 400u, "{\"ok\":false,\"error_code\":400,\"description\":\"Bad Request: message can't be deleted\"}",
        OUTCALL_OUTCOME_REFUSED);
    telegram_refusal_check_delete(
        test, 400u, "{\"ok\":false,\"error_code\":400,\"description\":\"Bad Request: chat not found\"}",
        OUTCALL_OUTCOME_REFUSED);
    telegram_refusal_check_delete(test, 404u, "{\"ok\":false,\"error_code\":404,\"description\":\"Not Found\"}",
                                  OUTCALL_OUTCOME_UNAUTHORIZED);
    telegram_refusal_check_delete(test, 404u, "not json", OUTCALL_OUTCOME_BAD_ANSWER);
}

static void t_telegram_refusal_parse_no_such_bot(ctest_t *test) {
    telegram_parsed parsed;
    telegram_refusal_parse_json(404u, 0u, "{\"ok\":false,\"error_code\":404,\"description\":\"Not Found\"}", &parsed);
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_UNAUTHORIZED);
    CHECK_EQ_U64(test, parsed.result.http_status, 404);
}

static void telegram_refusal_check_words(ctest_t *test, const char *words, uint8_t outcome) {
    static char body[256];
    telegram_parsed parsed;
    (void)snprintf(body, sizeof body, "{\"ok\":false,\"error_code\":400,\"description\":\"%s\"}", words);
    telegram_refusal_parse_json(400u, 0u, body, &parsed);
    CHECK_EQ_U64(test, parsed.result.outcome, outcome);
    CHECK_EQ_U64(test, parsed.result.http_status, 400);
}

static void t_telegram_refusal_parse_no_right_on_the_channel(ctest_t *test) {
    telegram_refusal_check_words(test, "Bad Request: chat not found", OUTCALL_OUTCOME_UNAUTHORIZED);
    telegram_refusal_check_words(test, "Bad Request: need administrator rights in the channel chat",
                                 OUTCALL_OUTCOME_UNAUTHORIZED);
    telegram_refusal_check_words(test, "Bad Request: not enough rights to send text messages to the chat",
                                 OUTCALL_OUTCOME_UNAUTHORIZED);
    telegram_refusal_check_words(test, "Bad Request: have no rights to send a message", OUTCALL_OUTCOME_UNAUTHORIZED);
    telegram_refusal_check_words(test, "Bad Request: CHAT_WRITE_FORBIDDEN", OUTCALL_OUTCOME_UNAUTHORIZED);
    telegram_refusal_check_words(test, "Bad Request: chat not foun", OUTCALL_OUTCOME_REFUSED);
    telegram_refusal_check_words(test, "Bad Request: message text is empty", OUTCALL_OUTCOME_REFUSED);
}

static void t_telegram_refusal_parse_malformed_body_status_fallback(ctest_t *test) {
    static const uint16_t statuses[] = {401u, 403u, 413u, 429u, 500u};
    static const uint8_t outcomes[] = {
        OUTCALL_OUTCOME_UNAUTHORIZED,
        OUTCALL_OUTCOME_UNAUTHORIZED,
        OUTCALL_OUTCOME_TOO_LARGE,
        OUTCALL_OUTCOME_LIMITED,
        OUTCALL_OUTCOME_UNKNOWN,
    };
    telegram_parsed parsed;
    for (size_t index = 0; index < 5u; index++) {
        telegram_refusal_parse_json(statuses[index], 0u, "not json", &parsed);
        CHECK_EQ_U64(test, parsed.result.outcome, outcomes[index]);
        CHECK_EQ_U64(test, parsed.result.http_status, statuses[index]);
        CHECK_EQ_U64(test, parsed.result.exchanged, 1);
        CHECK_EQ_U64(test, telegram_refusal_flags_of(&parsed), CHANNELS_DONE_FLAG_EXCHANGED);
    }
}

static void t_telegram_refusal_parse_malformed_body_retry_clamp(ctest_t *test) {
    telegram_parsed parsed;
    telegram_refusal_parse_json(429u, 9999u, "not json", &parsed);
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_LIMITED);
    CHECK_EQ_U64(test, parsed.result.retry_after_s, 3600);
    telegram_refusal_parse_json(500u, 5000u, "not json", &parsed);
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_UNKNOWN);
    CHECK_EQ_U64(test, parsed.result.retry_after_s, 3600);
    telegram_refusal_parse_json(429u, 90u, "not json", &parsed);
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_LIMITED);
    CHECK_EQ_U64(test, parsed.result.retry_after_s, 90);
}

static void t_telegram_refusal_parse_ok_false_without_error_code(ctest_t *test) {
    telegram_parsed parsed;
    telegram_refusal_parse_json(200u, 0u, "{\"ok\":false}", &parsed);
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, parsed.result.http_status, 200);
    CHECK_EQ_U64(test, telegram_refusal_error_code_of(&parsed), 200);
    CHECK_EQ_U64(test, telegram_refusal_flags_of(&parsed), CHANNELS_DONE_FLAG_EXCHANGED);
    telegram_refusal_parse_json(404u, 0u, "{\"ok\":false}", &parsed);
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_UNAUTHORIZED);
    CHECK_EQ_U64(test, parsed.result.http_status, 404);
    CHECK_EQ_U64(test, telegram_refusal_error_code_of(&parsed), 404);
}

static void t_telegram_refusal_parse_null_body_or_scratch(ctest_t *test) {
    telegram_parsed parsed;
    outcall_answered event = tg_bench_make_answered(5u, 200u, 0u, 1u);
    telegram_parse_input input = {
        .event = &event,
        .scratch = NULL,
        .scratch_cap = sizeof telegram_refusal_parse_scratch,
        .body = core_str_from_cstr(tg_fx_send_msg_ok),
        .operation = CHANNELS_OP_SEND,
    };
    CHECK(test, telegram_parse_answer(&input, &parsed));
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, parsed.result.exchanged, 1);
    CHECK_EQ_U64(test, telegram_refusal_flags_of(&parsed), CHANNELS_DONE_FLAG_EXCHANGED);
    input.scratch = telegram_refusal_parse_scratch;
    input.body = (core_str_t){NULL, 10};
    CHECK(test, telegram_parse_answer(&input, &parsed));
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, parsed.result.exchanged, 1);
}

static void t_telegram_refusal_parse_duplicate_keys(ctest_t *test) {
    static const char *const bodies[] = {
        "{\"ok\":true,\"result\":true,\"result\":true}",
        "{\"ok\":false,\"error_code\":400,\"error_code\":400}",
        "{\"ok\":false,\"error_code\":400,\"description\":\"a\",\"description\":\"b\"}",
        "{\"ok\":false,\"error_code\":429,\"parameters\":{\"retry_after\":1},"
        "\"parameters\":{\"retry_after\":2}}",
        "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1001},"
        "\"chat\":{\"id\":-1002}}}",
        "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1001,\"id\":-1002}}}",
        "{\"ok\":false,\"error_code\":429,\"parameters\":{\"retry_after\":10,\"retry_after\":20}}",
    };
    telegram_parsed parsed;
    for (size_t index = 0; index < 7u; index++) {
        telegram_refusal_parse_json(200u, 0u, bodies[index], &parsed);
        CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
        CHECK_EQ_U64(test, parsed.result.exchanged, 1);
        CHECK_EQ_U64(test, telegram_refusal_flags_of(&parsed), CHANNELS_DONE_FLAG_EXCHANGED);
    }
}

static void t_telegram_refusal_parse_malformed_field_types(ctest_t *test) {
    static const char *const bodies[] = {
        "{\"ok\":false,\"error_code\":\"400\"}",
        "{\"ok\":false,\"error_code\":4294967296}",
        "{\"ok\":false,\"error_code\":400,\"description\":5}",
        "{\"ok\":false,\"error_code\":400,\"parameters\":5}",
        "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":5}}",
        "{\"ok\":true,\"result\":{\"message_id\":9223372036854775808}}",
        "[{\"ok\":true}]",
        "{\"ok\":{}}",
        "{\"ok\":true,\"result\":[1]}",
        "true",
    };
    telegram_parsed parsed;
    for (size_t index = 0; index < 10u; index++) {
        telegram_refusal_parse_json(200u, 0u, bodies[index], &parsed);
        CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
        CHECK_EQ_U64(test, parsed.result.exchanged, 1);
        CHECK_EQ_U64(test, telegram_refusal_flags_of(&parsed), CHANNELS_DONE_FLAG_EXCHANGED);
    }
}

static void t_telegram_refusal_parse_unknown_error_code(ctest_t *test) {
    telegram_parsed parsed;
    telegram_refusal_parse_json(200u, 0u, "{\"ok\":false,\"error_code\":600}", &parsed);
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, parsed.result.http_status, 200);
    CHECK_EQ_U64(test, telegram_refusal_error_code_of(&parsed), 600);
    CHECK_EQ_U64(test, telegram_refusal_flags_of(&parsed), CHANNELS_DONE_FLAG_EXCHANGED);
}

static void t_telegram_refusal_parse_duplicate_chat_id_after_invalid(ctest_t *test) {
    static const char body[] =
        "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":\"bad\",\"id\":-1001001}}}";
    telegram_parsed parsed;
    telegram_refusal_parse_json(200u, 0u, body, &parsed);
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, parsed.message_id, 42);
    CHECK(test, telegram_refusal_remote_is(&parsed, "-1001001:42"));
}

static void t_telegram_refusal_parse_duplicate_retry_after_after_invalid(ctest_t *test) {
    static const char body[] =
        "{\"ok\":false,\"error_code\":429,\"parameters\":{\"retry_after\":\"bad\",\"retry_after\":120}}";
    telegram_parsed parsed;
    telegram_refusal_parse_json(429u, 0u, body, &parsed);
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_LIMITED);
    CHECK_EQ_U64(test, parsed.result.retry_after_s, 120);
    CHECK_EQ_U64(test, parsed.result.http_status, 429);
    CHECK_EQ_U64(test, telegram_refusal_error_code_of(&parsed), 429);
    CHECK_EQ_U64(test, telegram_refusal_flags_of(&parsed), CHANNELS_DONE_FLAG_EXCHANGED);
}

CTEST_SUITE("telegram_parse_refusal",
            {"parse_null_arguments", t_telegram_refusal_parse_null_arguments},
            {"parse_driver_unreachable_and_tls", t_telegram_refusal_parse_driver_unreachable_and_tls},
            {"parse_driver_too_large_and_no_room", t_telegram_refusal_parse_driver_too_large_and_no_room},
            {"parse_unread_answer_goes_by_its_status", t_telegram_refusal_parse_unread_answer_goes_by_its_status},
            {"parse_driver_busy_and_above_nine", t_telegram_refusal_parse_driver_busy_and_above_nine},
            {"parse_http_413_too_large", t_telegram_refusal_parse_http_413_too_large},
            {"parse_content_refusal_statuses", t_telegram_refusal_parse_content_refusal_statuses},
            {"parse_delete_is_done_only_when_the_message_is_gone",
             t_telegram_refusal_parse_delete_is_done_only_when_the_message_is_gone},
            {"parse_no_such_bot", t_telegram_refusal_parse_no_such_bot},
            {"parse_no_right_on_the_channel", t_telegram_refusal_parse_no_right_on_the_channel},
            {"parse_malformed_body_status_fallback", t_telegram_refusal_parse_malformed_body_status_fallback},
            {"parse_malformed_body_retry_clamp", t_telegram_refusal_parse_malformed_body_retry_clamp},
            {"parse_ok_false_without_error_code", t_telegram_refusal_parse_ok_false_without_error_code},
            {"parse_null_body_or_scratch", t_telegram_refusal_parse_null_body_or_scratch},
            {"parse_duplicate_keys", t_telegram_refusal_parse_duplicate_keys},
            {"parse_malformed_field_types", t_telegram_refusal_parse_malformed_field_types},
            {"parse_unknown_error_code", t_telegram_refusal_parse_unknown_error_code},
            {"parse_duplicate_chat_id_after_invalid",
             t_telegram_refusal_parse_duplicate_chat_id_after_invalid},
            {"parse_duplicate_retry_after_after_invalid",
             t_telegram_refusal_parse_duplicate_retry_after_after_invalid})
