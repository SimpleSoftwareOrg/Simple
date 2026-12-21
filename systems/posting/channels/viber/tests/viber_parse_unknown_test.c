#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/viber/tests/viber_bench.h"

static viber_capture_out cap_slot;

typedef struct viber_ans_spec {
    uint8_t drv_out;
    uint16_t status;
    uint8_t exchanged;
    const char *body;
} viber_ans_spec;

static void run_ans(const viber_ans_spec *spec, outcall_result *out_res, channels_done_arg *out_done) {
    outcall_answered_headers ans;
    size_t body_len = spec->body != NULL ? strlen(spec->body) : 0;
    memset(&ans, 0, sizeof ans);
    ans.go_seq = 201;
    ans.outcome = spec->drv_out;
    ans.status = spec->status;
    ans.exchanged = spec->exchanged;
    ans.body_bytes = (uint32_t)body_len;
    viber_bench_run_parse_raw(&ans, (core_str_t){spec->body, body_len}, &cap_slot);
    memcpy(out_res, cap_slot.bytes, sizeof *out_res);
    memcpy(out_done, out_res->done_arg, sizeof *out_done);
}

static void t_http_5xx_is_always_unknown_exchanged(ctest_t *test) {
    static const uint16_t codes[] = {500, 502, 503, 504};
    for (size_t idx = 0; idx < sizeof codes / sizeof codes[0]; idx++) {
        outcall_result res;
        channels_done_arg done;
        viber_ans_spec spec = {0, codes[idx], 0, ""};
        run_ans(&spec, &res, &done);
        CHECK_EQ_U64(test, res.http_status, codes[idx]);
        CHECK_EQ_U64(test, res.outcome, 9);
        CHECK_EQ_U64(test, res.exchanged, 1);
        CHECK_EQ_U64(test, done.flags, 1);
    }
}

static void t_http_429_401_403_and_unexpected_statuses(ctest_t *test) {
    outcall_result res;
    channels_done_arg done;
    viber_ans_spec spec_429 = {0, 429, 1, ""};
    viber_ans_spec spec_401 = {0, 401, 1, ""};
    viber_ans_spec spec_403 = {0, 403, 1, ""};
    viber_ans_spec spec_201 = {0, 201, 1, "{\"status\":0,\"status_message\":\"ok\",\"message_token\":123}"};
    viber_ans_spec spec_404 = {0, 404, 1, ""};
    run_ans(&spec_429, &res, &done);
    CHECK_EQ_U64(test, res.outcome, 7);
    CHECK_EQ_U64(test, res.retry_after_s, 360);
    run_ans(&spec_401, &res, &done);
    CHECK_EQ_U64(test, res.outcome, 6);
    run_ans(&spec_403, &res, &done);
    CHECK_EQ_U64(test, res.outcome, 6);
    run_ans(&spec_201, &res, &done);
    CHECK_EQ_U64(test, res.outcome, 4);
    CHECK_EQ_U64(test, res.exchanged, 1);
    run_ans(&spec_404, &res, &done);
    CHECK_EQ_U64(test, res.outcome, 4);
}

static void t_driver_failures_preserve_exchanged_safely(ctest_t *test) {
    static const struct {
        viber_ans_spec spec;
        uint8_t outcome;
        uint8_t exchanged;
        uint8_t flags;
    } cases[] = {
        {{1, 0, 0, ""}, 2, 0, 2},
        {{2, 0, 0, ""}, 2, 0, 2},
        {{3, 0, 1, ""}, 3, 1, 1},
        {{4, 200, 0, ""}, 4, 1, 1},
        {{5, 200, 0, ""}, 4, 1, 1},
        {{6, 0, 1, ""}, 8, 0, 2},
        {{7, 0, 1, ""}, 7, 0, 2},
        {{8, 0, 0, ""}, 9, 1, 1},
        {{9, 0, 0, ""}, 9, 1, 1},
        {{10, 0, 0, ""}, 9, 1, 1},
        {{11, 0, 0, ""}, 9, 1, 1},
    };
    for (size_t idx = 0; idx < sizeof cases / sizeof cases[0]; idx++) {
        outcall_result res;
        channels_done_arg done;
        run_ans(&cases[idx].spec, &res, &done);
        CHECK_EQ_U64(test, res.outcome, cases[idx].outcome);
        CHECK_EQ_U64(test, res.exchanged, cases[idx].exchanged);
        CHECK_EQ_U64(test, done.flags, cases[idx].flags);
    }
}

static void t_bad_message_tokens_yield_bad_answer(ctest_t *test) {
    static const char *const bodies[] = {
        "{\"status\":0,\"status_message\":\"ok\"}",
        "{\"status\":0,\"status_message\":\"ok\",\"message_token\":0}",
        "{\"status\":0,\"status_message\":\"ok\",\"message_token\":-5}",
        "{\"status\":0,\"status_message\":\"ok\",\"message_token\":123.5}",
        "{\"status\":0,\"status_message\":\"ok\",\"message_token\":1e12}",
        "{\"status\":0,\"status_message\":\"ok\",\"message_token\":\"5741311803571721087\"}",
        "{\"status\":0,\"status_message\":\"ok\",\"message_token\":12345678901234567890}",
        "{\"status\":0,\"status_message\":\"ok\",\"message_token\":1,\"message_token\":2}",
        "{\"status\":0,\"message_token\":12345}",
        "{\"status\":0,\"status_message\":\"fail\",\"message_token\":12345}",
    };
    for (size_t idx = 0; idx < sizeof bodies / sizeof bodies[0]; idx++) {
        outcall_result res;
        channels_done_arg done;
        viber_ans_spec spec = {0, 200, 1, bodies[idx]};
        run_ans(&spec, &res, &done);
        CHECK_EQ_U64(test, res.outcome, 4);
        CHECK_EQ_U64(test, res.exchanged, 1);
        CHECK_EQ_U64(test, done.remote_id_bytes, 0);
    }
}

static void t_malformed_json_and_truncated_bodies_yield_bad_answer(ctest_t *test) {
    static const char *const bodies[] = {
        "",
        "not json",
        "[]",
        "{\"status\":0,\"status_message\":\"ok\",\"message_token\":1} trailing",
        "{\"status\":0,\"status\":0,\"status_message\":\"ok\",\"message_token\":1}",
        "{\"status\":-1,\"status_message\":\"err\"}",
        "{\"status\":0.0,\"status_message\":\"ok\",\"message_token\":1}",
        "{\"status\":0,\"status_message\":\"ok\",\"message_token\":1,\"chat_hostname\":9}",
        "{\"status_message\":\"ok\",\"message_token\":1}",
    };
    for (size_t idx = 0; idx < sizeof bodies / sizeof bodies[0]; idx++) {
        outcall_result res;
        channels_done_arg done;
        viber_ans_spec spec = {0, 200, 1, bodies[idx]};
        run_ans(&spec, &res, &done);
        CHECK_EQ_U64(test, res.outcome, 4);
        CHECK_EQ_U64(test, res.exchanged, 1);
    }
}

static void t_missing_blob_and_short_tail_yield_bad_answer(ctest_t *test) {
    outcall_answered_headers ans;
    outcall_result res;
    viber_parse_input empty_input = {NULL, 0, NULL, 0};
    viber_parse_input short_input = {(const unsigned char *)"{}", 2, NULL, 0};
    memset(&ans, 0, sizeof ans);
    ans.go_seq = 202;
    ans.status = 200;
    ans.in_blob = 1;
    ans.exchanged = 1;
    viber_bench_run_parse(&ans, &empty_input, &cap_slot);
    memcpy(&res, cap_slot.bytes, sizeof res);
    CHECK_EQ_U64(test, res.outcome, 4);
    CHECK_EQ_U64(test, res.exchanged, 1);
    ans.in_blob = 0;
    ans.body_bytes = 50;
    viber_bench_run_parse(&ans, &short_input, &cap_slot);
    memcpy(&res, cap_slot.bytes, sizeof res);
    CHECK_EQ_U64(test, res.outcome, 4);
    CHECK_EQ_U64(test, res.exchanged, 1);
}

CTEST_SUITE("viber_parse_unknown",
            {"http_5xx_is_always_unknown_exchanged", t_http_5xx_is_always_unknown_exchanged},
            {"http_429_401_403_and_unexpected_statuses", t_http_429_401_403_and_unexpected_statuses},
            {"driver_failures_preserve_exchanged_safely", t_driver_failures_preserve_exchanged_safely},
            {"bad_message_tokens_yield_bad_answer", t_bad_message_tokens_yield_bad_answer},
            {"malformed_json_and_truncated_bodies_yield_bad_answer",
             t_malformed_json_and_truncated_bodies_yield_bad_answer},
            {"missing_blob_and_short_tail_yield_bad_answer", t_missing_blob_and_short_tail_yield_bad_answer})
