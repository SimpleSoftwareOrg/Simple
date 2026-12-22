#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/facebook/tests/facebook_bench.h"

static facebook_request_work req_work;
static facebook_request_result req_built;
static bench_filled_request req_filled;

static facebook_request_input base_input(uint16_t operation) {
    facebook_request_input input;
    memset(&input, 0, sizeof input);
    input.starts = 1;
    input.go_seq = 10;
    input.budget_ms = 10000;
    input.service = 4;
    input.operation = operation;
    input.page_id = core_str_from_cstr(FX_PAGE_ID);
    input.post_id = core_str_from_cstr(FX_POST_ID);
    return input;
}

static void t_send_text_without_link_builds_feed_post(ctest_t *test) {
    facebook_request_input input = base_input(1);
    editorial_channel_desc desc = bench_facebook_desc();
    input.message = core_str_from_cstr("Hello world");
    CHECK(test, facebook_request_build(&input, &desc, &req_work, &req_built));
    CHECK(test, bench_fill_result(&req_built, &req_filled));
    CHECK(test, bench_str_is(req_filled.method, "POST"));
    CHECK(test, bench_str_is(req_filled.host, "graph.facebook.com"));
    CHECK(test, bench_str_is(req_filled.path, "/v26.0/100000000001/feed"));
    CHECK(test, bench_str_is(req_filled.content_type, "application/x-www-form-urlencoded"));
    CHECK(test, bench_str_is(req_filled.auth, FX_EXPECTED_AUTH));
    CHECK(test, bench_str_is(req_filled.body, "message=Hello%20world"));
    CHECK_EQ_U64(test, req_built.fixed.capture_bytes, 0);
}

static void t_send_text_with_link_includes_encoded_link(ctest_t *test) {
    facebook_request_input input = base_input(1);
    editorial_channel_desc desc = bench_facebook_desc();
    input.message = core_str_from_cstr("Show tonight");
    input.link = core_str_from_cstr(FX_LINK);
    CHECK(test, facebook_request_build(&input, &desc, &req_work, &req_built));
    CHECK(test, bench_fill_result(&req_built, &req_filled));
    CHECK(test, bench_str_is(req_filled.path, "/v26.0/100000000001/feed"));
    CHECK(test, bench_str_is(req_filled.body, "message=Show%20tonight&link=https%3A%2F%2Fvenue.example.test%2Fevent"));
}

static void t_send_photo_builds_photos_post(ctest_t *test) {
    facebook_request_input input = base_input(1);
    editorial_channel_desc desc = bench_facebook_desc();
    input.is_photo = true;
    input.image_url = core_str_from_cstr(FX_IMAGE_URL);
    input.message = core_str_from_cstr("Poster caption");
    CHECK(test, facebook_request_build(&input, &desc, &req_work, &req_built));
    CHECK(test, bench_fill_result(&req_built, &req_filled));
    CHECK(test, bench_str_is(req_filled.method, "POST"));
    CHECK(test, bench_str_is(req_filled.path, "/v26.0/100000000001/photos"));
    CHECK(test, bench_str_is(req_filled.body, "url=https%3A%2F%2Fimg.example.test%2Fposter.jpg&message=Poster%20caption"));
}

static void t_send_photo_allows_empty_caption(ctest_t *test) {
    facebook_request_input input = base_input(1);
    input.is_photo = true;
    input.image_url = core_str_from_cstr(FX_IMAGE_URL);
    CHECK(test, facebook_request_build(&input, NULL, &req_work, &req_built));
    CHECK(test, bench_fill_result(&req_built, &req_filled));
    CHECK(test, bench_str_is(req_filled.body, "url=https%3A%2F%2Fimg.example.test%2Fposter.jpg"));
}

static void t_edit_builds_post_with_message(ctest_t *test) {
    facebook_request_input input = base_input(2);
    input.message = core_str_from_cstr("Edited");
    CHECK(test, facebook_request_build(&input, NULL, &req_work, &req_built));
    CHECK(test, bench_fill_result(&req_built, &req_filled));
    CHECK(test, bench_str_is(req_filled.method, "POST"));
    CHECK(test, bench_str_is(req_filled.path, "/v26.0/100000000001_200000000002"));
    CHECK(test, bench_str_is(req_filled.body, "message=Edited"));
}

static void t_delete_and_check_build_expected_requests(ctest_t *test) {
    facebook_request_input input = base_input(3);
    CHECK(test, facebook_request_build(&input, NULL, &req_work, &req_built));
    CHECK(test, bench_fill_result(&req_built, &req_filled));
    CHECK(test, bench_str_is(req_filled.method, "DELETE"));
    CHECK(test, bench_str_is(req_filled.path, "/v26.0/100000000001_200000000002"));
    CHECK_EQ_U64(test, req_filled.body.len, 0);
    input = base_input(4);
    CHECK(test, facebook_request_build(&input, NULL, &req_work, &req_built));
    CHECK(test, bench_fill_result(&req_built, &req_filled));
    CHECK(test, bench_str_is(req_filled.method, "GET"));
    CHECK(test, bench_str_is(req_filled.path, "/v26.0/100000000001/feed?fields=id,message,created_time&limit=10"));
    CHECK_EQ_U64(test, req_filled.content_type.len, 0);
}

static void t_unsupported_operations_and_bad_service_are_refused(ctest_t *test) {
    uint16_t bad_ops[] = {0, 5, 6, 7};
    facebook_request_result built;
    for (size_t index = 0; index < sizeof bad_ops / sizeof bad_ops[0]; index++) {
        facebook_request_input input = base_input(bad_ops[index]);
        channels_done_arg done;
        CHECK(test, !facebook_request_build(&input, NULL, &req_work, &built));
        CHECK_EQ_U64(test, built.reason, FACEBOOK_BUILD_UNSUPPORTED_OP);
        CHECK_EQ_U64(test, built.refusal.outcome, OUTCALL_OUTCOME_REFUSED);
        CHECK_EQ_U64(test, built.refusal.http_status, 0);
        memcpy(&done, built.refusal.done_arg, sizeof done);
        CHECK_EQ_U64(test, done.flags, CHANNELS_DONE_FLAG_NOT_SENT);
    }
    facebook_request_input wrong_svc = base_input(4);
    wrong_svc.service = 1;
    CHECK(test, !facebook_request_build(&wrong_svc, NULL, &req_work, &built));
    CHECK_EQ_U64(test, built.reason, FACEBOOK_BUILD_BAD_SERVICE);
}

static void t_form_encoder_escapes_special_bytes_and_cyrillic(ctest_t *test) {
    static const char raw_input[] = "a\"b\\c\n\r\t&%+\x01 \xD0\x9F\xD1\x80\xD0\xB8\xD0\xB2\xD0\xB5\xD1\x82";
    static const char expected[] =
        "a%22b%5Cc%0A%0D%09%26%25%2B%01%20%D0%9F%D1%80%D0%B8%D0%B2%D0%B5%D1%82";
    char room[256];
    core_buf_t buf;
    CHECK(test, core_buf_init(&buf, room, sizeof room));
    CHECK(test, facebook_request_encode_form_value(&buf, (core_str_t){raw_input, sizeof raw_input - 1}));
    CHECK(test, bench_str_is(core_buf_str(&buf), expected));
}

static void t_credential_reference_only_and_never_in_request_bytes(ctest_t *test) {
    facebook_request_input input = base_input(1);
    facebook_request_result built;
    input.use_identity_template = true;
    input.message = core_str_from_cstr("Concert");
    CHECK(test, facebook_request_build(&input, NULL, &req_work, &built));
    CHECK(test, !bench_contains((const unsigned char *)built.auth_tpl.ptr, built.auth_tpl.len, FX_TOKEN));
    CHECK(test, bench_contains((const unsigned char *)built.auth_tpl.ptr, built.auth_tpl.len, "FACEBOOK_PAGE_TOKEN"));
    CHECK(test, !bench_contains((const unsigned char *)built.path_tpl.ptr, built.path_tpl.len, FX_PAGE_ID));
    CHECK(test, bench_contains((const unsigned char *)built.path_tpl.ptr, built.path_tpl.len, "FACEBOOK_PAGE_ID"));
}

CTEST_SUITE("facebook_request",
            {"send_text_without_link_builds_feed_post", t_send_text_without_link_builds_feed_post},
            {"send_text_with_link_includes_encoded_link", t_send_text_with_link_includes_encoded_link},
            {"send_photo_builds_photos_post", t_send_photo_builds_photos_post},
            {"send_photo_allows_empty_caption", t_send_photo_allows_empty_caption},
            {"edit_builds_post_with_message", t_edit_builds_post_with_message},
            {"delete_and_check_build_expected_requests", t_delete_and_check_build_expected_requests},
            {"unsupported_operations_and_bad_service_are_refused", t_unsupported_operations_and_bad_service_are_refused},
            {"form_encoder_escapes_special_bytes_and_cyrillic", t_form_encoder_escapes_special_bytes_and_cyrillic},
            {"credential_reference_only_and_never_in_request_bytes",
             t_credential_reference_only_and_never_in_request_bytes})
