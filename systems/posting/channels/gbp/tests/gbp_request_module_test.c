#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/gbp/tests/gbp_request_bench.h"

static void t_module_emits_refresh_and_check_requests(ctest_t *test) {
    gbp_post_input post = gbp_bench_post();
    gbp_request_call call;
    ev_head head;
    const unsigned char *payload = NULL;
    static gbp_bench_sent sent;
    CHECK(test, gbp_bench_open());
    gbp_bench_seed(&post, true, true);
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
    gbp_bench_fill_pub(&call.outgoing);
    CHECK_EQ_I64(test, gbp_bench_step_go(&call.outgoing), EVTEST_OK);
    CHECK(test, gbp_bench_output(0, &head, &payload));
    memcpy(&sent.fixed, payload, sizeof sent.fixed);
    CHECK(test, gbp_bench_parts_of(&sent.fixed, payload + sizeof sent.fixed, head.len - (uint32_t)sizeof sent.fixed,
                                   &sent.parts));
    CHECK(test, gbp_bench_fill_parts(gbp_bench_default_secrets(), &sent));
    CHECK(test, gbp_bench_str_is(sent.path, "/v4/accounts/100001/locations/200002/localPosts?pageSize=20"));
}

static void t_module_builds_send_from_content_and_route_ids(ctest_t *test) {
    gbp_post_input post = gbp_bench_post();
    gbp_request_call call = gbp_bench_call_of(CHANNELS_OP_SEND, 0);
    ev_head head;
    const unsigned char *payload = NULL;
    static gbp_bench_sent sent;
    CHECK(test, gbp_bench_open());
    gbp_bench_seed(&post, true, true);
    gbp_bench_fill_pub(&call.outgoing);
    CHECK_EQ_I64(test, gbp_bench_step_go(&call.outgoing), EVTEST_OK);
    CHECK_EQ_U64(test, gbp_bench_outputs(), 1);
    CHECK(test, gbp_bench_output(0, &head, &payload));
    CHECK_EQ_U64(test, head.kind, CHANNELS_OUTCALL_REQUEST);
    memcpy(&sent.fixed, payload, sizeof sent.fixed);
    CHECK(test, gbp_bench_parts_of(&sent.fixed, payload + sizeof sent.fixed, head.len - (uint32_t)sizeof sent.fixed,
                                   &sent.parts));
    CHECK(test, gbp_bench_fill_parts(gbp_bench_default_secrets(), &sent));
    CHECK(test, gbp_bench_str_is(sent.path, "/v4/accounts/100001/locations/200002/localPosts"));
    CHECK(test, gbp_bench_holds(sent.body.ptr, sent.body.len, "Winter Show"));
    CHECK(test, gbp_bench_holds(sent.body.ptr, sent.body.len, "Saturday night live band"));
    CHECK(test, !gbp_bench_holds(sent.body.ptr, sent.body.len, gbp_fx_access_token));
}

static void t_module_builds_delete_with_safe_ref_and_refuses_bad_ref(ctest_t *test) {
    gbp_post_input post = gbp_bench_post();
    gbp_request_call call = gbp_bench_call_of(CHANNELS_OP_DELETE, 0);
    channels_call_arg arg;
    ev_head head;
    const unsigned char *payload = NULL;
    static gbp_bench_sent sent;
    CHECK(test, gbp_bench_open());
    gbp_bench_seed(&post, true, true);
    memset(&arg, 0, sizeof arg);
    arg.ref_bytes = 10;
    memcpy(arg.ref, "post-abc_1", 10);
    memcpy(call.outgoing.arg, &arg, sizeof arg);
    gbp_bench_fill_pub(&call.outgoing);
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
    gbp_bench_fill_pub(&call.outgoing);
    CHECK_EQ_I64(test, gbp_bench_step_go(&call.outgoing), EVTEST_OK);
    CHECK(test, gbp_bench_is_refused_code(gbp_bench_last_seq(), 4));
}

static void t_module_refuses_send_edit_without_time_or_approval(ctest_t *test) {
    gbp_post_input post = gbp_bench_post();
    gbp_request_call call;
    CHECK(test, gbp_bench_open());
    post.has_local_time = 0;
    gbp_bench_seed(&post, true, true);
    call = gbp_bench_call_of(CHANNELS_OP_SEND, 0);
    gbp_bench_fill_pub(&call.outgoing);
    CHECK_EQ_I64(test, gbp_bench_step_go(&call.outgoing), EVTEST_OK);
    CHECK(test, gbp_bench_is_refused_code(gbp_bench_last_seq(), 2));
    call = gbp_bench_call_of(CHANNELS_OP_EDIT, 0);
    gbp_bench_fill_pub(&call.outgoing);
    CHECK_EQ_I64(test, gbp_bench_step_go(&call.outgoing), EVTEST_OK);
    CHECK(test, gbp_bench_is_refused_code(gbp_bench_last_seq(), 2));
    post.has_local_time = 1;
    gbp_bench_seed(&post, true, false);
    call = gbp_bench_call_of(CHANNELS_OP_SEND, 0);
    gbp_bench_fill_pub(&call.outgoing);
    CHECK_EQ_I64(test, gbp_bench_step_go(&call.outgoing), EVTEST_OK);
    CHECK(test, gbp_bench_is_refused_code(gbp_bench_last_seq(), 2));
}

static void t_module_refuses_unsupported_op_and_ignores_other_service(ctest_t *test) {
    gbp_request_call call;
    CHECK(test, gbp_bench_open());
    call = gbp_bench_call_of(CHANNELS_OP_PUBLISH_STEP, 0);
    CHECK_EQ_I64(test, gbp_bench_step_go(&call.outgoing), EVTEST_OK);
    CHECK(test, gbp_bench_is_refused_code(gbp_bench_last_seq(), 1));
    call = gbp_bench_call_of(99, 0);
    CHECK_EQ_I64(test, gbp_bench_step_go(&call.outgoing), EVTEST_OK);
    CHECK(test, gbp_bench_is_refused_code(gbp_bench_last_seq(), 1));
    call = gbp_bench_call_of(CHANNELS_OP_CHECK, 0);
    call.outgoing.service = 4;
    CHECK_EQ_I64(test, gbp_bench_step_go(&call.outgoing), EVTEST_OK);
    CHECK_EQ_U64(test, gbp_bench_outputs(), 0);
}

CTEST_SUITE("gbp_request_module",
            {"module_emits_refresh_and_check_requests", t_module_emits_refresh_and_check_requests},
            {"module_builds_send_from_content_and_route_ids", t_module_builds_send_from_content_and_route_ids},
            {"module_builds_delete_with_safe_ref_and_refuses_bad_ref",
             t_module_builds_delete_with_safe_ref_and_refuses_bad_ref},
            {"module_refuses_send_edit_without_time_or_approval",
             t_module_refuses_send_edit_without_time_or_approval},
            {"module_refuses_unsupported_op_and_ignores_other_service",
             t_module_refuses_unsupported_op_and_ignores_other_service})
