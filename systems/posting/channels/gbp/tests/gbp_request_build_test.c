#include "ctest/ctest.h"
#include "systems/posting/channels/gbp/tests/gbp_request_bench.h"

static gbp_request_scratch scratch;
static gbp_request_built built;
static gbp_bench_sent sent;

static bool fill_built(void) {
    if (!gbp_bench_parts_of(&built.fixed, built.tail, built.tail_len, &sent.parts)) return false;
    sent.fixed = built.fixed;
    return gbp_bench_fill_parts(gbp_bench_default_secrets(), &sent);
}

static void t_send_without_media_or_cta_omits_optional_fields(ctest_t *test) {
    gbp_request_call call = gbp_bench_call_of(CHANNELS_OP_SEND, 11);
    gbp_post_input input = gbp_bench_post();
    static const char want[] =
        "{\"languageCode\":\"en\",\"summary\":\"Saturday night live band\",\"topicType\":\"EVENT\","
        "\"event\":{\"title\":\"Winter Show\",\"schedule\":{"
        "\"startDate\":{\"year\":2026,\"month\":1,\"day\":31},"
        "\"startTime\":{\"hours\":22,\"minutes\":0,\"seconds\":0,\"nanos\":0},"
        "\"endDate\":{\"year\":2026,\"month\":2,\"day\":1},"
        "\"endTime\":{\"hours\":4,\"minutes\":0,\"seconds\":0,\"nanos\":0}}}}";
    CHECK_EQ_I64(test, gbp_request_build_send(&call, &input, &scratch, &built), GBP_REQ_OK);
    CHECK(test, fill_built());
    CHECK(test, gbp_bench_str_is(sent.parts.method, "POST"));
    CHECK(test, gbp_bench_str_is(sent.parts.host, "mybusiness.googleapis.com"));
    CHECK(test, gbp_bench_str_is(sent.path, "/v4/accounts/100001/locations/200002/localPosts"));
    CHECK(test, gbp_bench_str_is(sent.parts.type, "application/json"));
    CHECK(test, gbp_bench_str_is(sent.auth, "Bearer fake-access-token-0001"));
    CHECK(test, gbp_bench_str_is(sent.body, want));
    CHECK_EQ_U64(test, sent.fixed.go_seq, 11);
    CHECK_EQ_U64(test, sent.fixed.capture_bytes, 0);
}

static void t_send_with_media_and_cta_includes_both(ctest_t *test) {
    gbp_request_call call = gbp_bench_call_of(CHANNELS_OP_SEND, 12);
    gbp_post_input input = gbp_bench_post();
    input.media_count = 1;
    input.media_url = core_str_from_cstr("https://media.example/poster.jpg");
    input.cta_url = core_str_from_cstr("https://tickets.example/show");
    CHECK_EQ_I64(test, gbp_request_build_send(&call, &input, &scratch, &built), GBP_REQ_OK);
    CHECK(test, fill_built());
    CHECK(test, gbp_bench_holds(sent.body.ptr, sent.body.len,
                                "\"media\":[{\"mediaFormat\":\"PHOTO\",\"sourceUrl\":\"https://media.example/poster.jpg\"}]"));
    CHECK(test, gbp_bench_holds(sent.body.ptr, sent.body.len,
                                "\"callToAction\":{\"actionType\":\"LEARN_MORE\",\"url\":\"https://tickets.example/show\"}"));
}

static void t_send_escapes_json_and_keeps_cyrillic_utf8(ctest_t *test) {
    gbp_request_call call = gbp_bench_call_of(CHANNELS_OP_SEND, 13);
    gbp_post_input input = gbp_bench_post();
    input.summary = core_str_from_cstr("Line \"1\"\\2\n\t\xd0\x9a\xd0\xbe\xd0\xbd\xd1\x86\xd0\xb5\xd1\x80\xd1\x82");
    input.title = core_str_from_cstr("\xd0\x97\xd0\xb8\xd0\xbc\xd0\xb0");
    CHECK_EQ_I64(test, gbp_request_build_send(&call, &input, &scratch, &built), GBP_REQ_OK);
    CHECK(test, fill_built());
    CHECK(test, gbp_bench_holds(sent.body.ptr, sent.body.len,
                                "Line \\\"1\\\"\\\\2\\u000a\\u0009\xd0\x9a\xd0\xbe\xd0\xbd\xd1\x86\xd0\xb5\xd1\x80\xd1\x82"));
    CHECK(test, gbp_bench_holds(sent.body.ptr, sent.body.len, "\"title\":\"\xd0\x97\xd0\xb8\xd0\xbc\xd0\xb0\""));
}

static void t_edit_uses_patch_and_update_mask(ctest_t *test) {
    gbp_request_call call = gbp_bench_call_of(CHANNELS_OP_EDIT, 14);
    gbp_post_input input = gbp_bench_post();
    input.remote_name = core_str_from_cstr(gbp_fx_remote_name);
    CHECK_EQ_I64(test, gbp_request_build_edit(&call, &input, &scratch, &built), GBP_REQ_OK);
    CHECK(test, fill_built());
    CHECK(test, gbp_bench_str_is(sent.parts.method, "PATCH"));
    CHECK(test, gbp_bench_str_is(sent.path,
                                 "/v4/accounts/100001/locations/200002/localPosts/post-abc_1?updateMask=summary,event.title,event.schedule"));
    CHECK(test, gbp_bench_str_is(sent.parts.type, "application/json"));
}

static void t_delete_uses_delete_method_and_empty_body(ctest_t *test) {
    gbp_request_call call = gbp_bench_call_of(CHANNELS_OP_DELETE, 15);
    CHECK_EQ_I64(test, gbp_request_build_delete(&call, core_str_from_cstr(gbp_fx_remote_name), &scratch, &built),
                 GBP_REQ_OK);
    CHECK(test, fill_built());
    CHECK(test, gbp_bench_str_is(sent.parts.method, "DELETE"));
    CHECK(test, gbp_bench_str_is(sent.path, "/v4/accounts/100001/locations/200002/localPosts/post-abc_1"));
    CHECK_EQ_U64(test, sent.body.len, 0);
}

static void t_check_uses_get_with_page_size_100(ctest_t *test) {
    gbp_request_call call = gbp_bench_call_of(CHANNELS_OP_CHECK, 16);
    CHECK_EQ_I64(test, gbp_request_build_check(&call, &scratch, &built), GBP_REQ_OK);
    CHECK(test, fill_built());
    CHECK(test, gbp_bench_str_is(sent.parts.method, "GET"));
    CHECK(test, gbp_bench_str_is(sent.parts.host, "mybusiness.googleapis.com"));
    CHECK(test, gbp_bench_str_is(sent.path, "/v4/accounts/100001/locations/200002/localPosts?pageSize=100"));
    CHECK_EQ_U64(test, sent.body.len, 0);
}

static void t_refresh_builds_percent_encoded_form_body(ctest_t *test) {
    gbp_request_call call = gbp_bench_call_of(CHANNELS_OP_TOKEN_REFRESH, 17);
    static const char want[] =
        "grant_type=refresh_token&client_id=fake-client%26id%3D1&client_secret=fake-secret%25val%2B2"
        "&refresh_token=fake-refresh%20tok%2F3";
    CHECK_EQ_I64(test, gbp_request_build_refresh(&call, &scratch, &built), GBP_REQ_OK);
    CHECK(test, fill_built());
    CHECK(test, gbp_bench_str_is(sent.parts.method, "POST"));
    CHECK(test, gbp_bench_str_is(sent.parts.host, "oauth2.googleapis.com"));
    CHECK(test, gbp_bench_str_is(sent.path, "/token"));
    CHECK(test, gbp_bench_str_is(sent.parts.type, "application/x-www-form-urlencoded"));
    CHECK_EQ_U64(test, sent.auth.len, 0);
    CHECK(test, gbp_bench_str_is(sent.body, want));
}

CTEST_SUITE("gbp_request_build",
            {"send_without_media_or_cta_omits_optional_fields", t_send_without_media_or_cta_omits_optional_fields},
            {"send_with_media_and_cta_includes_both", t_send_with_media_and_cta_includes_both},
            {"send_escapes_json_and_keeps_cyrillic_utf8", t_send_escapes_json_and_keeps_cyrillic_utf8},
            {"edit_uses_patch_and_update_mask", t_edit_uses_patch_and_update_mask},
            {"delete_uses_delete_method_and_empty_body", t_delete_uses_delete_method_and_empty_body},
            {"check_uses_get_with_page_size_100", t_check_uses_get_with_page_size_100},
            {"refresh_builds_percent_encoded_form_body", t_refresh_builds_percent_encoded_form_body})
