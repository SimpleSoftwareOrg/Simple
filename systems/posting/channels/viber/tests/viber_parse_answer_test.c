#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/viber/tests/viber_bench.h"

static viber_capture_out cap_slot;
static viber_parse_scratch scratch_slot;

static void run_http_200(const char *body, outcall_result *out_res, channels_done_arg *out_done) {
    outcall_answered_headers ans;
    memset(&ans, 0, sizeof ans);
    ans.go_seq = 101;
    ans.status = 200;
    ans.outcome = 0;
    ans.exchanged = 1;
    ans.body_bytes = (uint32_t)strlen(body);
    viber_bench_run_parse_raw(&ans, core_str_from_cstr(body), &cap_slot);
    memcpy(out_res, cap_slot.bytes, sizeof *out_res);
    memcpy(out_done, out_res->done_arg, sizeof *out_done);
}

static void t_status_zero_extracts_19_digit_message_token(ctest_t *test) {
    outcall_result res;
    channels_done_arg done;
    const char *body = "{\"status\":0,\"status_message\":\"ok\",\"message_token\":5741311803571721087,"
                       "\"chat_hostname\":\"SN-CHAT-01_\"}";
    run_http_200(body, &res, &done);
    CHECK_EQ_U64(test, res.go_seq, 101);
    CHECK_EQ_U64(test, res.http_status, 200);
    CHECK_EQ_U64(test, res.outcome, 0);
    CHECK_EQ_U64(test, res.exchanged, 1);
    CHECK_EQ_U64(test, done.flags, 1);
    CHECK_EQ_U64(test, done.error_code, 0);
    CHECK_EQ_U64(test, done.remote_id_bytes, 19);
    CHECK_EQ_MEM(test, done.remote_id, done.remote_id_bytes, "5741311803571721087", 19);
}

static void t_status_zero_keeps_token_above_int64_max_exact(ctest_t *test) {
    outcall_result res;
    channels_done_arg done;
    const char *body = "{\"status\":0,\"status_message\":\"ok\",\"message_token\":9999999999999999999,"
                       "\"chat_hostname\":\"SN-CHAT-02_\"}";
    run_http_200(body, &res, &done);
    CHECK_EQ_U64(test, res.outcome, 0);
    CHECK_EQ_U64(test, done.remote_id_bytes, 19);
    CHECK_EQ_MEM(test, done.remote_id, done.remote_id_bytes, "9999999999999999999", 19);
}

typedef struct viber_status_expect {
    uint8_t outcome;
    uint32_t code;
    uint32_t wait_s;
} viber_status_expect;

static void check_status_class(ctest_t *test, const char *body, const viber_status_expect *expect) {
    outcall_result res;
    channels_done_arg done;
    run_http_200(body, &res, &done);
    CHECK_EQ_U64(test, res.http_status, 200);
    CHECK_EQ_U64(test, res.outcome, expect->outcome);
    CHECK_EQ_U64(test, res.exchanged, 1);
    CHECK_EQ_U64(test, res.retry_after_s, expect->wait_s);
    CHECK_EQ_U64(test, done.flags, 1);
    CHECK_EQ_U64(test, done.error_code, expect->code);
    CHECK_EQ_U64(test, done.remote_id_bytes, 0);
}

static void t_documented_nonzero_statuses_classify_cleanly(ctest_t *test) {
    static const struct {
        const char *body;
        viber_status_expect expect;
    } cases[] = {
        {"{\"status\":1,\"status_message\":\"invalidUrl\"}", {1, 1, 0}},
        {"{\"status\":2,\"status_message\":\"invalidAuthToken\"}", {6, 2, 0}},
        {"{\"status\":3,\"status_message\":\"badData: caption invalid\"}", {1, 3, 0}},
        {"{\"status\":4,\"status_message\":\"missingData\"}", {1, 4, 0}},
        {"{\"status\":7,\"status_message\":\"blocked\"}", {1, 7, 0}},
        {"{\"status\":5,\"status_message\":\"receiverNotRegistered\"}", {1, 5, 0}},
        {"{\"status\":6,\"status_message\":\"receiverNotSubscribed\"}", {1, 6, 0}},
        {"{\"status\":8,\"status_message\":\"publicAccountNotFound\"}", {6, 8, 0}},
        {"{\"status\":9,\"status_message\":\"publicAccountSuspended\"}", {1, 9, 0}},
        {"{\"status\":10,\"status_message\":\"webhookNotSet\"}", {1, 10, 0}},
        {"{\"status\":12,\"status_message\":\"tooManyRequests\"}", {7, 12, 360}},
    };
    for (size_t idx = 0; idx < sizeof cases / sizeof cases[0]; idx++) {
        check_status_class(test, cases[idx].body, &cases[idx].expect);
    }
}

typedef struct viber_told_expect {
    uint32_t code;
    const char *told;
} viber_told_expect;

static void check_told(ctest_t *test, const viber_told_expect *expect) {
    char body[64];
    outcall_answered_headers ans = {.go_seq = 103, .status = 200, .exchanged = 1};
    channels_refusal_text ref;
    (void)snprintf(body, sizeof body, "{\"status\":%u,\"status_message\":\"x\"}", (unsigned)expect->code);
    ans.body_bytes = (uint32_t)strlen(body);
    viber_bench_run_parse_raw(&ans, core_str_from_cstr(body), &cap_slot);
    if (expect->told == NULL) {
        CHECK_EQ_U64(test, cap_slot.count, 1);
        return;
    }
    CHECK_EQ_U64(test, cap_slot.count, 2);
    memcpy(&ref, cap_slot.refusal_bytes, sizeof ref);
    CHECK_EQ_MEM(test, cap_slot.refusal_bytes + sizeof ref, ref.text_bytes, expect->told, strlen(expect->told));
}

static void t_every_refused_status_tells_the_person_what_to_put_right(ctest_t *test) {
    static const viber_told_expect cases[] = {
        {1, "Viber says an address is not valid. Nothing went out. First check that the picture address opens."},
        {2, NULL},
        {4, "Viber says data is missing. Nothing went out. Check the text, the picture and the sender's member id."},
        {5, "Viber does not know the sender. Nothing went out. Set a super admin's member id for the channel."},
        {6, "The sender does not follow the Viber channel. Nothing went out. Set a super admin's member id."},
        {7, "Viber has blocked the channel. Nothing went out. First ask Viber support to unblock it."},
        {8, NULL},
        {9, "Viber has suspended the channel. Nothing went out. First ask Viber support to lift it."},
        {10, "Viber has no webhook for this channel. Nothing went out. First register one with set_webhook."},
        {11, NULL},
        {12, NULL},
        {13, NULL},
    };
    for (size_t idx = 0; idx < sizeof cases / sizeof cases[0]; idx++) check_told(test, &cases[idx]);
}

static void t_bad_data_keeps_sanitized_status_message_for_person(ctest_t *test) {
    viber_parsed parsed;
    channels_refusal_text ref;
    const char *body = "{\"status\":3,\"status_message\":\"bad\\tdata\\nfield\"}";
    viber_parse_body(core_str_from_cstr(body), &scratch_slot, &parsed);
    CHECK_EQ_U64(test, parsed.outcome, 1);
    CHECK_EQ_U64(test, parsed.status_code, 3);
    CHECK_EQ_STR(test, parsed.status_message, "bad data field");
    {
        outcall_answered_headers ans;
        memset(&ans, 0, sizeof ans);
        ans.go_seq = 103;
        ans.status = 200;
        ans.exchanged = 1;
        ans.body_bytes = (uint32_t)strlen(body);
        viber_bench_run_parse_raw(&ans, core_str_from_cstr(body), &cap_slot);
        CHECK_EQ_U64(test, cap_slot.count, 2);
        CHECK_EQ_U64(test, cap_slot.first_kind, CHANNELS_REFUSAL_TEXT);
        CHECK_EQ_U64(test, cap_slot.kind, CHANNELS_OUTCALL_RESULT);
        memcpy(&ref, cap_slot.refusal_bytes, sizeof ref);
        CHECK_EQ_U64(test, ref.http_status, 200);
        CHECK_EQ_U64(test, ref.channel, 2);
        CHECK_EQ_MEM(test, cap_slot.refusal_bytes + sizeof ref, ref.text_bytes,
                     "Viber could not read the post. Nothing went out. Make the text simpler; if it happens again, report it.", 103);
    }
}

static void t_unknown_go_seq_is_ignored(ctest_t *test) {
    viber_go_table empty;
    outcall_answered_headers ans;
    const char *body = "{\"status\":0,\"status_message\":\"ok\",\"message_token\":123}";
    memset(&empty, 0, sizeof empty);
    memset(&ans, 0, sizeof ans);
    ans.go_seq = 777;
    ans.status = 200;
    ans.exchanged = 1;
    ans.body_bytes = (uint32_t)strlen(body);
    viber_bench_run_parse_table(&empty, &ans, core_str_from_cstr(body), &cap_slot);
    CHECK_EQ_U64(test, cap_slot.count, 0);
}

static void t_undocumented_and_out_of_range_statuses_are_bad_answer(ctest_t *test) {
    static const struct {
        const char *body;
        viber_status_expect expect;
    } cases[] = {
        {"{\"status\":11,\"status_message\":\"unknown\"}", {4, 11, 0}},
        {"{\"status\":13,\"status_message\":\"future\"}", {4, 13, 0}},
        {"{\"status\":99,\"status_message\":\"future\"}", {4, 99, 0}},
    };
    for (size_t idx = 0; idx < sizeof cases / sizeof cases[0]; idx++) {
        check_status_class(test, cases[idx].body, &cases[idx].expect);
    }
}

static void t_blob_body_is_parsed_when_present(ctest_t *test) {
    outcall_answered_headers ans;
    outcall_result res;
    channels_done_arg done;
    const char *body = "{\"status\":0,\"status_message\":\"ok\",\"message_token\":12345678901}";
    viber_parse_input input = {NULL, 0, (const unsigned char *)body, (uint32_t)strlen(body)};
    memset(&ans, 0, sizeof ans);
    ans.go_seq = 102;
    ans.status = 200;
    ans.in_blob = 1;
    ans.exchanged = 1;
    viber_bench_run_parse(&ans, &input, &cap_slot);
    memcpy(&res, cap_slot.bytes, sizeof res);
    memcpy(&done, res.done_arg, sizeof done);
    CHECK_EQ_U64(test, res.outcome, 0);
    CHECK_EQ_MEM(test, done.remote_id, done.remote_id_bytes, "12345678901", 11);
}

static void t_viber_parse_answer_without_url_emits_no_address(ctest_t *test) {
    outcall_result res;
    channels_done_arg done;
    const char *body = "{\"status\":0,\"status_message\":\"ok\",\"message_token\":5741311803571721087,"
                       "\"chat_hostname\":\"SN-CHAT-01_\"}";
    run_http_200(body, &res, &done);
    CHECK_EQ_U64(test, res.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, cap_slot.count, 1);
    CHECK_EQ_U64(test, cap_slot.first_kind, CHANNELS_OUTCALL_RESULT);
    CHECK_EQ_U64(test, cap_slot.kind, CHANNELS_OUTCALL_RESULT);
}

CTEST_SUITE("viber_parse_answer",
            {"status_zero_extracts_19_digit_message_token", t_status_zero_extracts_19_digit_message_token},
            {"status_zero_keeps_token_above_int64_max_exact", t_status_zero_keeps_token_above_int64_max_exact},
            {"documented_nonzero_statuses_classify_cleanly", t_documented_nonzero_statuses_classify_cleanly},
            {"bad_data_keeps_sanitized_status_message_for_person", t_bad_data_keeps_sanitized_status_message_for_person},
            {"every_refused_status_tells_the_person_what_to_put_right",
             t_every_refused_status_tells_the_person_what_to_put_right},
            {"unknown_go_seq_is_ignored", t_unknown_go_seq_is_ignored},
            {"undocumented_and_out_of_range_statuses_are_bad_answer",
             t_undocumented_and_out_of_range_statuses_are_bad_answer},
            {"blob_body_is_parsed_when_present", t_blob_body_is_parsed_when_present},
            {"recorded_answer_without_url_emits_no_address",
             t_viber_parse_answer_without_url_emits_no_address})
