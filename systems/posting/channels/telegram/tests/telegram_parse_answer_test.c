#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/telegram/tests/telegram_bench.h"

static unsigned char parse_scratch[TELEGRAM_PARSE_JSON_SCRATCH];

typedef struct answer_ask {
    const char *ref;
    uint16_t operation;
    uint16_t status;
} answer_ask;

static bool parse_asked(const answer_ask *ask, const char *json, telegram_parsed *parsed) {
    outcall_answered event = tg_bench_make_answered(5u, ask->status, 0u, 1u);
    telegram_ref ref = tg_bench_ref(ask->ref);
    telegram_parse_input input = {
        .event = &event,
        .call_ref = &ref,
        .scratch = parse_scratch,
        .scratch_cap = sizeof parse_scratch,
        .body = json != NULL ? core_str_from_cstr(json) : (core_str_t){NULL, 0},
        .operation = ask->operation,
    };
    return telegram_parse_answer(&input, parsed);
}

static bool parse_body(uint16_t operation, uint16_t status, const char *json, telegram_parsed *parsed) {
    answer_ask ask = {.ref = "-1009998887776:42", .operation = operation, .status = status};
    return parse_asked(&ask, json, parsed);
}

static void check_remote_is(ctest_t *test, const telegram_parsed *parsed, const char *expected) {
    channels_done_arg done;
    core_str_t slice;
    memcpy(&done, parsed->result.done_arg, sizeof done);
    slice = (core_str_t){done.remote_id, done.remote_id_bytes};
    CHECK(test, tg_bench_str_is(slice, expected));
    CHECK_EQ_U64(test, done.flags, CHANNELS_DONE_FLAG_EXCHANGED);
}

static void t_send_message_ok_extracts_chat_and_message_id(ctest_t *test) {
    telegram_parsed parsed;
    CHECK(test, parse_body(CHANNELS_OP_SEND, 200u, tg_fx_send_msg_ok, &parsed));
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, parsed.result.http_status, 200);
    CHECK_EQ_U64(test, parsed.result.exchanged, 1);
    CHECK_EQ_U64(test, parsed.message_id, 42);
    check_remote_is(test, &parsed, "-1009998887776:42");
}

static void t_send_photo_ok_extracts_chat_and_message_id(ctest_t *test) {
    telegram_parsed parsed;
    CHECK(test, parse_body(CHANNELS_OP_SEND, 200u, tg_fx_send_photo_ok, &parsed));
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, parsed.message_id, 43);
    check_remote_is(test, &parsed, "-1009998887776:43");
}

static void t_edit_text_and_caption_ok_extract_remote_id(ctest_t *test) {
    answer_ask caption = {.ref = "-1009998887776:43", .operation = CHANNELS_OP_EDIT, .status = 200u};
    telegram_parsed parsed;
    CHECK(test, parse_body(CHANNELS_OP_EDIT, 200u, tg_fx_edit_msg_ok, &parsed));
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_OK);
    check_remote_is(test, &parsed, "-1009998887776:42");
    CHECK(test, parse_asked(&caption, tg_fx_edit_cap_ok, &parsed));
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_OK);
    check_remote_is(test, &parsed, "-1009998887776:43");
}

static void t_delete_ok_returns_success_and_preserves_ref(ctest_t *test) {
    telegram_parsed parsed;
    CHECK(test, parse_body(CHANNELS_OP_DELETE, 200u, tg_fx_delete_ok, &parsed));
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, parsed.has_ok_true, 1);
    CHECK_EQ_U64(test, parsed.has_delete_true, 1);
    check_remote_is(test, &parsed, "-1009998887776:42");
}

static void t_ok_without_chat_id_keeps_message_id_only(ctest_t *test) {
    telegram_parsed parsed;
    CHECK(test, parse_body(CHANNELS_OP_SEND, 200u, tg_fx_ok_no_chat, &parsed));
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_OK);
    check_remote_is(test, &parsed, "44");
}

static void t_not_modified_on_edit_counts_as_success(ctest_t *test) {
    telegram_parsed parsed;
    CHECK(test, parse_body(CHANNELS_OP_EDIT, 400u, tg_fx_err_400_not_mod, &parsed));
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, parsed.result.http_status, 400);
    CHECK_EQ_U64(test, parsed.not_modified, 1);
    check_remote_is(test, &parsed, "-1009998887776:42");
}

static void t_not_modified_on_send_is_still_refused(ctest_t *test) {
    telegram_parsed parsed;
    CHECK(test, parse_body(CHANNELS_OP_SEND, 400u, tg_fx_err_400_not_mod, &parsed));
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, parsed.not_modified, 0);
}

static void t_remote_id_length_limit_36_falls_back_to_message_id(ctest_t *test) {
    static const char long_chat[] =
        "{\"ok\":true,\"result\":{\"message_id\":9223372036854775807,"
        "\"chat\":{\"id\":-9223372036854775808}}}";
    telegram_parsed parsed;
    CHECK(test, parse_body(CHANNELS_OP_SEND, 200u, long_chat, &parsed));
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_OK);
    check_remote_is(test, &parsed, "9223372036854775807");
}

static void t_overlong_extra_result_field_still_succeeds(ctest_t *test) {
    static char big_body[1200];
    size_t head_len;
    const char head[] = "{\"ok\":true,\"result\":{\"message_id\":55,\"text\":\"";
    const char tail[] = "\"}}";
    telegram_parsed parsed;
    head_len = sizeof head - 1u;
    memcpy(big_body, head, head_len);
    memset(big_body + head_len, 'x', 900);
    memcpy(big_body + head_len + 900, tail, sizeof tail);
    CHECK(test, parse_body(CHANNELS_OP_SEND, 200u, big_body, &parsed));
    CHECK_EQ_U64(test, parsed.result.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, parsed.message_id, 55);
}

CTEST_SUITE("telegram_parse_answer",
            {"send_message_ok_extracts_chat_and_message_id", t_send_message_ok_extracts_chat_and_message_id},
            {"send_photo_ok_extracts_chat_and_message_id", t_send_photo_ok_extracts_chat_and_message_id},
            {"edit_text_and_caption_ok_extract_remote_id", t_edit_text_and_caption_ok_extract_remote_id},
            {"delete_ok_returns_success_and_preserves_ref", t_delete_ok_returns_success_and_preserves_ref},
            {"ok_without_chat_id_keeps_message_id_only", t_ok_without_chat_id_keeps_message_id_only},
            {"not_modified_on_edit_counts_as_success", t_not_modified_on_edit_counts_as_success},
            {"not_modified_on_send_is_still_refused", t_not_modified_on_send_is_still_refused},
            {"remote_id_length_limit_36_falls_back_to_message_id", t_remote_id_length_limit_36_falls_back_to_message_id},
            {"overlong_extra_result_field_still_succeeds", t_overlong_extra_result_field_still_succeeds})
