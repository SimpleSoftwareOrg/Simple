#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/facebook/tests/facebook_bench.h"

static outcall_go make_go(uint16_t service, uint16_t operation, const char *ref_text) {
    outcall_go event;
    channels_call_arg arg;
    memset(&event, 0, sizeof event);
    memset(&arg, 0, sizeof arg);
    event.starts = 1;
    event.call = 12;
    event.service = service;
    event.operation = operation;
    event.budget_ms = 10000;
    event.attempt = 1;
    if (ref_text != NULL) {
        size_t len = strlen(ref_text);
        arg.ref_bytes = (uint8_t)len;
        memcpy(arg.ref, ref_text, len);
    }
    memcpy(event.arg, &arg, sizeof arg);
    return event;
}

static void t_module_builds_check_without_leaking_credentials(ctest_t *test) {
    ev_head head;
    const unsigned char *payload = NULL;
    outcall_request fixed;
    bench_filled_request filled;
    outcall_go check_go = make_go(4, 4, NULL);
    CHECK(test, bench_open());
    CHECK(test, bench_step_go(&check_go, NULL));
    CHECK_EQ_U64(test, bench_out_count(), 1);
    CHECK(test, bench_out_at(0, &head, &payload));
    CHECK_EQ_U64(test, head.kind, CHANNELS_OUTCALL_REQUEST);
    CHECK(test, !bench_contains(payload, head.len, FX_TOKEN));
    CHECK(test, !bench_contains(payload, head.len, FX_PAGE_ID));
    memcpy(&fixed, payload, sizeof fixed);
    CHECK(test, bench_fill_event(&fixed, payload + sizeof fixed, head.len - (uint32_t)sizeof fixed, &filled));
    CHECK(test, bench_str_is(filled.method, "GET"));
    CHECK(test, bench_str_is(filled.path, "/v21.0/100000000001/feed?fields=id,message,created_time&limit=10"));
    CHECK(test, bench_str_is(filled.auth, FX_EXPECTED_AUTH));
}

static void t_module_builds_delete_without_leaking_credentials(ctest_t *test) {
    ev_head head;
    const unsigned char *payload = NULL;
    outcall_go delete_go = make_go(4, 3, FX_POST_ID);
    CHECK(test, bench_open());
    CHECK(test, bench_step_go(&delete_go, NULL));
    CHECK_EQ_U64(test, bench_out_count(), 1);
    CHECK(test, bench_out_at(0, &head, &payload));
    CHECK_EQ_U64(test, head.kind, CHANNELS_OUTCALL_REQUEST);
    CHECK(test, !bench_contains(payload, head.len, FX_TOKEN));
}

static void t_module_refuses_unsupported_ops_and_ignores_other_services(ctest_t *test) {
    ev_head head;
    const unsigned char *payload = NULL;
    outcall_result result;
    outcall_go refresh_go = make_go(4, 5, NULL);
    outcall_go other_go = make_go(1, 4, NULL);
    outcall_go send_go = make_go(4, 1, NULL);
    CHECK(test, bench_open());
    CHECK(test, bench_step_go(&other_go, NULL));
    CHECK_EQ_U64(test, bench_out_count(), 0);
    CHECK(test, bench_step_go(&refresh_go, NULL));
    CHECK_EQ_U64(test, bench_out_count(), 1);
    CHECK(test, bench_out_at(0, &head, &payload));
    CHECK_EQ_U64(test, head.kind, CHANNELS_OUTCALL_RESULT);
    memcpy(&result, payload, sizeof result);
    CHECK_EQ_U64(test, result.outcome, 1);
    CHECK(test, bench_step_go(&send_go, NULL));
    CHECK_EQ_U64(test, bench_out_count(), 1);
    CHECK(test, bench_out_at(0, &head, &payload));
    memcpy(&result, payload, sizeof result);
    CHECK_EQ_U64(test, result.outcome, 1);
}

static void t_module_parses_delete_answer_and_ignores_after_restart(ctest_t *test) {
    uint64_t go_seq = 0;
    ev_head head;
    const unsigned char *payload = NULL;
    outcall_result result;
    outcall_go delete_go = make_go(4, 3, FX_POST_ID);
    outcall_answered answered;
    CHECK(test, bench_open());
    CHECK(test, bench_step_go(&delete_go, &go_seq));
    memset(&answered, 0, sizeof answered);
    answered.go_seq = go_seq;
    answered.status = 200;
    answered.outcome = 0;
    answered.exchanged = 1;
    answered.body_bytes = 16;
    CHECK(test, bench_step_answered(&answered, core_str_from_cstr("{\"success\":true}")));
    CHECK_EQ_U64(test, bench_out_count(), 1);
    CHECK(test, bench_out_at(0, &head, &payload));
    CHECK_EQ_U64(test, head.kind, CHANNELS_OUTCALL_RESULT);
    memcpy(&result, payload, sizeof result);
    CHECK_EQ_U64(test, result.outcome, 0);
    CHECK(test, bench_start(2));
    CHECK(test, bench_step_answered(&answered, core_str_from_cstr("{\"success\":true}")));
    CHECK_EQ_U64(test, bench_out_count(), 0);
}

CTEST_SUITE("facebook_module",
            {"module_builds_check_without_leaking_credentials",
             t_module_builds_check_without_leaking_credentials},
            {"module_builds_delete_without_leaking_credentials",
             t_module_builds_delete_without_leaking_credentials},
            {"module_refuses_unsupported_ops_and_ignores_other_services",
             t_module_refuses_unsupported_ops_and_ignores_other_services},
            {"module_parses_delete_answer_and_ignores_after_restart",
             t_module_parses_delete_answer_and_ignores_after_restart})
