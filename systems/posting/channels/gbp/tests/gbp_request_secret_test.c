#include "ctest/ctest.h"
#include "systems/posting/channels/gbp/tests/gbp_request_bench.h"

static gbp_request_scratch scratch;
static gbp_request_built built;
static gbp_bench_sent sent;

static bool no_secret_bytes(const void *bytes, size_t len) {
    const char *const values[] = {gbp_fx_account,       gbp_fx_location,      gbp_fx_client_id,
                                  gbp_fx_client_secret, gbp_fx_refresh_token, gbp_fx_access_token};
    for (size_t idx = 0; idx < sizeof values / sizeof values[0]; idx++) {
        if (gbp_bench_holds(bytes, len, values[idx])) return false;
    }
    return true;
}

static void t_no_credential_or_account_id_in_any_built_request(ctest_t *test) {
    gbp_post_input input = gbp_bench_post();
    gbp_request_call call = gbp_bench_call_of(CHANNELS_OP_SEND, 1);
    CHECK_EQ_I64(test, gbp_request_build_send(&call, &input, &scratch, &built), GBP_REQ_OK);
    CHECK(test, no_secret_bytes(built.tail, built.tail_len));
    call = gbp_bench_call_of(CHANNELS_OP_CHECK, 2);
    CHECK_EQ_I64(test, gbp_request_build_check(&call, &scratch, &built), GBP_REQ_OK);
    CHECK(test, no_secret_bytes(built.tail, built.tail_len));
    call = gbp_bench_call_of(CHANNELS_OP_TOKEN_REFRESH, 3);
    CHECK_EQ_I64(test, gbp_request_build_refresh(&call, &scratch, &built), GBP_REQ_OK);
    CHECK(test, no_secret_bytes(built.tail, built.tail_len));
}

static void t_refresh_capture_extracts_access_token_and_expires_in(ctest_t *test) {
    static const char body[] = "{\"access_token\":\"fake-new-token-9999\",\"expires_in\":3599,\"token_type\":\"Bearer\"}";
    static cred_captured captured;
    gbp_request_call call = gbp_bench_call_of(CHANNELS_OP_TOKEN_REFRESH, 4);
    CHECK_EQ_I64(test, gbp_request_build_refresh(&call, &scratch, &built), GBP_REQ_OK);
    CHECK(test, gbp_bench_parts_of(&built.fixed, built.tail, built.tail_len, &sent.parts));
    CHECK_EQ_I64(test, cred_capture(sent.parts.capture, core_str_from_cstr(body), &captured), CRED_OK);
    CHECK_EQ_U64(test, captured.count, 1);
    CHECK(test, gbp_bench_str_is(captured.names[0], "access_token"));
    CHECK(test, gbp_bench_str_is(captured.values[0], "fake-new-token-9999"));
    CHECK_EQ_U64(test, captured.plain_count, 1);
    CHECK_EQ_U64(test, captured.plain_state[GBP_PLAIN_EXPIRES_IN], CRED_PLAIN_GIVEN);
    CHECK_EQ_U64(test, captured.plain_number[GBP_PLAIN_EXPIRES_IN], 3599);
}

static void t_module_emits_no_credential_bytes_on_refresh_and_check(ctest_t *test) {
    ev_head head;
    const unsigned char *payload = NULL;
    gbp_request_call call;
    CHECK(test, gbp_bench_open());
    call = gbp_bench_call_of(CHANNELS_OP_TOKEN_REFRESH, 0);
    CHECK_EQ_I64(test, gbp_bench_step_go(&call.outgoing), EVTEST_OK);
    CHECK_EQ_U64(test, gbp_bench_outputs(), 1);
    CHECK(test, gbp_bench_output(0, &head, &payload));
    CHECK_EQ_U64(test, head.kind, CHANNELS_OUTCALL_REQUEST);
    CHECK(test, no_secret_bytes(payload, head.len));
    call = gbp_bench_call_of(CHANNELS_OP_CHECK, 0);
    CHECK_EQ_I64(test, gbp_bench_step_go(&call.outgoing), EVTEST_OK);
    CHECK_EQ_U64(test, gbp_bench_outputs(), 1);
    CHECK(test, gbp_bench_output(0, &head, &payload));
    CHECK_EQ_U64(test, head.kind, CHANNELS_OUTCALL_REQUEST);
    CHECK(test, no_secret_bytes(payload, head.len));
}

CTEST_SUITE("gbp_request_secret",
            {"no_credential_or_account_id_in_any_built_request", t_no_credential_or_account_id_in_any_built_request},
            {"refresh_capture_extracts_access_token_and_expires_in",
             t_refresh_capture_extracts_access_token_and_expires_in},
            {"module_emits_no_credential_bytes_on_refresh_and_check",
             t_module_emits_no_credential_bytes_on_refresh_and_check})
