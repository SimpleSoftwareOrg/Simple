#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/gbp/tests/gbp_request_bench.h"

static void t_module_emits_refresh_and_check_requests(ctest_t *test) {
    gbp_request_call call;
    ev_head head;
    const unsigned char *payload = NULL;
    static gbp_bench_sent sent;
    CHECK(test, gbp_bench_open());
    call = gbp_bench_call_of(CHANNELS_OP_TOKEN_REFRESH, 0);
    CHECK_EQ_I64(test, gbp_bench_step_go(&call.outgoing), EVTEST_OK);
    CHECK(test, gbp_bench_output(0, &head, &payload));
    CHECK_EQ_U64(test, head.kind, CHANNELS_OUTCALL_REQUEST);
    memcpy(&sent.fixed, payload, sizeof sent.fixed);
    CHECK(test, gbp_bench_parts_of(&sent.fixed, payload + sizeof sent.fixed, head.len - (uint32_t)sizeof sent.fixed,
                                   &sent.parts));
    CHECK(test, gbp_bench_fill_parts(gbp_bench_default_secrets(), &sent));
    CHECK(test, gbp_bench_str_is(sent.parts.host, "oauth2.googleapis.com"));
    call = gbp_bench_call_of(CHANNELS_OP_CHECK, 0);
    CHECK_EQ_I64(test, gbp_bench_step_go(&call.outgoing), EVTEST_OK);
    CHECK(test, gbp_bench_output(0, &head, &payload));
    memcpy(&sent.fixed, payload, sizeof sent.fixed);
    CHECK(test, gbp_bench_parts_of(&sent.fixed, payload + sizeof sent.fixed, head.len - (uint32_t)sizeof sent.fixed,
                                   &sent.parts));
    CHECK(test, gbp_bench_fill_parts(gbp_bench_default_secrets(), &sent));
    CHECK(test, gbp_bench_str_is(sent.path, "/v4/accounts/100001/locations/200002/localPosts?pageSize=20"));
}

static void t_module_builds_delete_with_safe_ref_and_refuses_bad_ref(ctest_t *test) {
    gbp_request_call call = gbp_bench_call_of(CHANNELS_OP_DELETE, 0);
    channels_call_arg arg;
    ev_head head;
    const unsigned char *payload = NULL;
    static gbp_bench_sent sent;
    CHECK(test, gbp_bench_open());
    memset(&arg, 0, sizeof arg);
    arg.ref_bytes = 10;
    memcpy(arg.ref, "post-abc_1", 10);
    memcpy(call.outgoing.arg, &arg, sizeof arg);
    CHECK_EQ_I64(test, gbp_bench_step_go(&call.outgoing), EVTEST_OK);
    CHECK(test, gbp_bench_output(0, &head, &payload));
    CHECK_EQ_U64(test, head.kind, CHANNELS_OUTCALL_REQUEST);
    memcpy(&sent.fixed, payload, sizeof sent.fixed);
    CHECK(test, gbp_bench_parts_of(&sent.fixed, payload + sizeof sent.fixed, head.len - (uint32_t)sizeof sent.fixed,
                                   &sent.parts));
    CHECK(test, gbp_bench_fill_parts(gbp_bench_default_secrets(), &sent));
    CHECK(test, gbp_bench_str_is(sent.path, "/v4/accounts/100001/locations/200002/localPosts/post-abc_1"));
    memset(&arg, 0, sizeof arg);
    memcpy(call.outgoing.arg, &arg, sizeof arg);
    CHECK_EQ_I64(test, gbp_bench_step_go(&call.outgoing), EVTEST_OK);
    CHECK(test, gbp_bench_is_refused(gbp_bench_last_seq()));
}

static void t_module_refuses_send_edit_without_local_time(ctest_t *test) {
    gbp_request_call call;
    CHECK(test, gbp_bench_open());
    call = gbp_bench_call_of(CHANNELS_OP_SEND, 0);
    CHECK_EQ_I64(test, gbp_bench_step_go(&call.outgoing), EVTEST_OK);
    CHECK(test, gbp_bench_is_refused(gbp_bench_last_seq()));
    call = gbp_bench_call_of(CHANNELS_OP_EDIT, 0);
    CHECK_EQ_I64(test, gbp_bench_step_go(&call.outgoing), EVTEST_OK);
    CHECK(test, gbp_bench_is_refused(gbp_bench_last_seq()));
}

static void t_module_refuses_unsupported_op_and_wrong_service(ctest_t *test) {
    gbp_request_call call;
    CHECK(test, gbp_bench_open());
    call = gbp_bench_call_of(CHANNELS_OP_PUBLISH_STEP, 0);
    CHECK_EQ_I64(test, gbp_bench_step_go(&call.outgoing), EVTEST_OK);
    CHECK(test, gbp_bench_is_refused(gbp_bench_last_seq()));
    call = gbp_bench_call_of(99, 0);
    CHECK_EQ_I64(test, gbp_bench_step_go(&call.outgoing), EVTEST_OK);
    CHECK(test, gbp_bench_is_refused(gbp_bench_last_seq()));
    call = gbp_bench_call_of(CHANNELS_OP_CHECK, 0);
    call.outgoing.service = 4;
    CHECK_EQ_I64(test, gbp_bench_step_go(&call.outgoing), EVTEST_OK);
    CHECK(test, gbp_bench_is_refused(gbp_bench_last_seq()));
}

CTEST_SUITE("gbp_request_module",
            {"module_emits_refresh_and_check_requests", t_module_emits_refresh_and_check_requests},
            {"module_builds_delete_with_safe_ref_and_refuses_bad_ref",
             t_module_builds_delete_with_safe_ref_and_refuses_bad_ref},
            {"module_refuses_send_edit_without_local_time", t_module_refuses_send_edit_without_local_time},
            {"module_refuses_unsupported_op_and_wrong_service", t_module_refuses_unsupported_op_and_wrong_service})
