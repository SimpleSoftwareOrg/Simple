#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/facebook/tests/facebook_bench.h"

static facebook_request_work request_refusal_work;
static char quoted_body_text[8192];

static facebook_request_input facebook_request_audit_input(uint16_t operation) {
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

static void facebook_request_audit_expect_refusal(ctest_t *test, const facebook_request_result *built,
                                                  facebook_build_reason reason, uint32_t code) {
    channels_done_arg done;
    memcpy(&done, built->refusal.done_arg, sizeof done);
    CHECK(test, !built->built);
    CHECK_EQ_U64(test, built->reason, reason);
    CHECK_EQ_U64(test, built->refusal.outcome, OUTCALL_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, built->refusal.http_status, 0);
    CHECK_EQ_U64(test, built->refusal.retry_after_s, 0);
    CHECK_EQ_U64(test, done.flags, CHANNELS_DONE_FLAG_NOT_SENT);
    CHECK_EQ_U64(test, done.error_code, code);
    CHECK(test, built->method.ptr == NULL && built->host.ptr == NULL && built->path_tpl.ptr == NULL);
    CHECK(test, built->content_type.ptr == NULL && built->auth_tpl.ptr == NULL && built->body_tpl.ptr == NULL);
    CHECK_EQ_U64(test, built->fixed.method_bytes, 0);
    CHECK_EQ_U64(test, built->fixed.path_bytes, 0);
    CHECK_EQ_U64(test, built->fixed.body_bytes, 0);
}

static void facebook_request_refusal_t_refuses_null_build_arguments(ctest_t *test) {
    facebook_request_input input = facebook_request_audit_input(1);
    editorial_channel_desc desc = bench_facebook_desc();
    facebook_request_result built;
    memset(&built, 0, sizeof built);
    built.built = true;
    built.reason = FACEBOOK_BUILD_BAD_SERVICE;
    built.refusal.outcome = OUTCALL_OUTCOME_LIMITED;
    CHECK(test, !facebook_request_build(NULL, &desc, &request_refusal_work, &built));
    CHECK_EQ_U64(test, built.built, 1);
    CHECK_EQ_U64(test, built.reason, FACEBOOK_BUILD_BAD_SERVICE);
    CHECK_EQ_U64(test, built.refusal.outcome, OUTCALL_OUTCOME_LIMITED);
    CHECK(test, !facebook_request_build(&input, &desc, NULL, &built));
    CHECK_EQ_U64(test, built.built, 1);
    CHECK_EQ_U64(test, built.reason, FACEBOOK_BUILD_BAD_SERVICE);
    CHECK_EQ_U64(test, built.refusal.outcome, OUTCALL_OUTCOME_LIMITED);
    CHECK(test, !facebook_request_build(&input, &desc, &request_refusal_work, NULL));
}

static void facebook_request_refusal_t_refuses_form_encoder_null_and_overflow(ctest_t *test) {
    char room[4];
    core_buf_t sink;
    CHECK(test, core_buf_init(&sink, room, sizeof room));
    CHECK(test, !facebook_request_encode_form_value(NULL, core_str_from_cstr("a")));
    CHECK(test, !facebook_request_encode_form_value(&sink, (core_str_t){NULL, 1}));
    CHECK(test, !facebook_request_encode_form_value(&sink, core_str_from_cstr("abcd")));
    CHECK(test, core_buf_overflow(&sink));
    CHECK_EQ_U64(test, core_buf_len(&sink), 3);
    CHECK_EQ_MEM(test, room, 4, "abc", 4);
}

static void facebook_request_refusal_t_refuses_null_message_pointer(ctest_t *test) {
    facebook_request_input input = facebook_request_audit_input(1);
    facebook_request_result built;
    editorial_channel_desc desc = bench_facebook_desc();
    CHECK_EQ_U64(test, facebook_request_check_text((core_str_t){NULL, 1}, &desc, false),
                 FACEBOOK_BUILD_BAD_UTF8);
    CHECK_EQ_U64(test, facebook_request_check_text((core_str_t){"", 0}, &desc, false),
                 FACEBOOK_BUILD_EMPTY_TEXT);
    CHECK_EQ_U64(test, facebook_request_check_text((core_str_t){"", 0}, &desc, true), FACEBOOK_BUILD_OK);
    input.message = (core_str_t){NULL, 1};
    CHECK(test, !facebook_request_build(&input, &desc, &request_refusal_work, &built));
    facebook_request_audit_expect_refusal(test, &built, FACEBOOK_BUILD_BAD_UTF8, 2);
}

static void facebook_request_refusal_t_refuses_edit_bad_post_and_text(ctest_t *test) {
    editorial_channel_desc desc = bench_facebook_desc();
    facebook_request_input input = facebook_request_audit_input(2);
    facebook_request_result built;
    input.post_id = (core_str_t){"", 0};
    CHECK(test, !facebook_request_build(&input, &desc, &request_refusal_work, &built));
    facebook_request_audit_expect_refusal(test, &built, FACEBOOK_BUILD_BAD_POST_ID, 4);
    input = facebook_request_audit_input(2);
    input.message = (core_str_t){"", 0};
    CHECK(test, !facebook_request_build(&input, &desc, &request_refusal_work, &built));
    facebook_request_audit_expect_refusal(test, &built, FACEBOOK_BUILD_EMPTY_TEXT, 2);
    input = facebook_request_audit_input(2);
    input.message = (core_str_t){"\xFF", 1};
    CHECK(test, !facebook_request_build(&input, &desc, &request_refusal_work, &built));
    facebook_request_audit_expect_refusal(test, &built, FACEBOOK_BUILD_BAD_UTF8, 2);
}

static void facebook_request_refusal_t_refuses_photo_bad_url(ctest_t *test) {
    editorial_channel_desc desc = bench_facebook_desc();
    facebook_request_input input = facebook_request_audit_input(1);
    facebook_request_result built;
    input.is_photo = true;
    input.image_url = core_str_from_cstr("http://img.example.test/poster.jpg");
    CHECK(test, !facebook_request_build(&input, &desc, &request_refusal_work, &built));
    facebook_request_audit_expect_refusal(test, &built, FACEBOOK_BUILD_BAD_URL, 2);
    input = facebook_request_audit_input(1);
    input.is_photo = true;
    CHECK(test, !facebook_request_build(&input, &desc, &request_refusal_work, &built));
    facebook_request_audit_expect_refusal(test, &built, FACEBOOK_BUILD_BAD_URL, 2);
    input = facebook_request_audit_input(1);
    input.is_photo = true;
    input.message = core_str_from_cstr("Photo");
    input.image_url = core_str_from_cstr(FX_IMAGE_URL);
    CHECK(test, facebook_request_build(&input, &desc, &request_refusal_work, &built));
    CHECK(test, built.built);
}

static void facebook_request_refusal_t_refuses_link_bad_url_shapes(ctest_t *test) {
    static const char *const bad_links[] = {
        "http://venue.example.test/event",
        "https://venue.example.test/a b",
        "https://venue.example.test",
        "https://venue.example.test:70000/event",
        "https://venue-.example.test/event",
    };
    facebook_request_input input;
    facebook_request_result built;
    size_t index;
    for (index = 0; index < sizeof bad_links / sizeof bad_links[0]; index++) {
        input = facebook_request_audit_input(1);
        input.message = core_str_from_cstr("Event");
        input.link = core_str_from_cstr(bad_links[index]);
        CHECK(test, !facebook_request_build(&input, NULL, &request_refusal_work, &built));
        facebook_request_audit_expect_refusal(test, &built, FACEBOOK_BUILD_BAD_URL, 2);
    }
}

static void facebook_request_refusal_t_refuses_link_encoding_overflow(ctest_t *test) {
    static const char link_prefix[] = "https://venue.example.test/";
    static char message_quotes[5000];
    static char link_quotes[1027];
    facebook_request_input input = facebook_request_audit_input(1);
    facebook_request_result built;
    memset(message_quotes, '"', sizeof message_quotes);
    memcpy(link_quotes, link_prefix, sizeof link_prefix - 1u);
    memset(link_quotes + sizeof link_prefix - 1u, '"', sizeof link_quotes - (sizeof link_prefix - 1u));
    input.message = (core_str_t){message_quotes, sizeof message_quotes};
    input.link = (core_str_t){link_quotes, sizeof link_quotes};
    CHECK(test, !facebook_request_build(&input, NULL, &request_refusal_work, &built));
    facebook_request_audit_expect_refusal(test, &built, FACEBOOK_BUILD_BODY_TOO_LONG, 3);
}

static void facebook_request_refusal_t_refuses_bad_schedule_from_descriptor(ctest_t *test) {
    editorial_channel_desc desc = bench_facebook_desc();
    facebook_request_input input = facebook_request_audit_input(1);
    facebook_request_result built;
    desc.sched_min_s = 1000;
    desc.sched_max_s = 2000;
    input.message = core_str_from_cstr("Event");
    input.schedule_ahead_s = 999;
    CHECK(test, !facebook_request_build(&input, &desc, &request_refusal_work, &built));
    facebook_request_audit_expect_refusal(test, &built, FACEBOOK_BUILD_BAD_SCHEDULE, 4);
    input.schedule_ahead_s = 2001;
    CHECK(test, !facebook_request_build(&input, &desc, &request_refusal_work, &built));
    facebook_request_audit_expect_refusal(test, &built, FACEBOOK_BUILD_BAD_SCHEDULE, 4);
    input.schedule_ahead_s = 1000;
    CHECK(test, facebook_request_build(&input, &desc, &request_refusal_work, &built));
    input.schedule_ahead_s = 2000;
    CHECK(test, facebook_request_build(&input, &desc, &request_refusal_work, &built));
    input.schedule_ahead_s = 0;
    CHECK(test, facebook_request_build(&input, &desc, &request_refusal_work, &built));
}

static void facebook_request_refusal_t_refuses_bad_page_id_shapes(ctest_t *test) {
    char overlong[34];
    facebook_request_input input = facebook_request_audit_input(4);
    facebook_request_result built;
    memset(overlong, '1', 33);
    overlong[33] = '\0';
    input.page_id = (core_str_t){"", 0};
    CHECK(test, !facebook_request_build(&input, NULL, &request_refusal_work, &built));
    facebook_request_audit_expect_refusal(test, &built, FACEBOOK_BUILD_BAD_PAGE_ID, 4);
    input = facebook_request_audit_input(4);
    input.page_id = (core_str_t){overlong, 33};
    CHECK(test, !facebook_request_build(&input, NULL, &request_refusal_work, &built));
    facebook_request_audit_expect_refusal(test, &built, FACEBOOK_BUILD_BAD_PAGE_ID, 4);
    input = facebook_request_audit_input(4);
    input.page_id = (core_str_t){NULL, 0};
    CHECK(test, !facebook_request_build(&input, NULL, &request_refusal_work, &built));
    facebook_request_audit_expect_refusal(test, &built, FACEBOOK_BUILD_BAD_PAGE_ID, 4);
    input = facebook_request_audit_input(4);
    input.page_id = (core_str_t){"", 0};
    input.use_identity_template = true;
    CHECK(test, facebook_request_build(&input, NULL, &request_refusal_work, &built));
    CHECK(test, built.built && built.path_tpl.len > 0);
}

static void facebook_request_refusal_t_refuses_service_and_operation_codes(ctest_t *test) {
    editorial_channel_desc desc = bench_facebook_desc();
    facebook_request_input input = facebook_request_audit_input(1);
    facebook_request_result built;
    input.service = 1;
    CHECK(test, !facebook_request_build(&input, &desc, &request_refusal_work, &built));
    facebook_request_audit_expect_refusal(test, &built, FACEBOOK_BUILD_BAD_SERVICE, 4);
    input = facebook_request_audit_input(5);
    CHECK(test, !facebook_request_build(&input, &desc, &request_refusal_work, &built));
    facebook_request_audit_expect_refusal(test, &built, FACEBOOK_BUILD_UNSUPPORTED_OP, 1);
}

static void facebook_request_refusal_t_refuses_over_limit_text_and_body(ctest_t *test) {
    editorial_channel_desc desc = bench_facebook_desc();
    facebook_request_input input = facebook_request_audit_input(1);
    facebook_request_result built;
    desc.text_max_chars = 2;
    input.message = core_str_from_cstr("abc");
    CHECK(test, !facebook_request_build(&input, &desc, &request_refusal_work, &built));
    facebook_request_audit_expect_refusal(test, &built, FACEBOOK_BUILD_TEXT_TOO_LONG, 3);
    input = facebook_request_audit_input(1);
    memset(quoted_body_text, '"', sizeof quoted_body_text);
    input.message = (core_str_t){quoted_body_text, sizeof quoted_body_text};
    CHECK(test, !facebook_request_build(&input, NULL, &request_refusal_work, &built));
    facebook_request_audit_expect_refusal(test, &built, FACEBOOK_BUILD_BODY_TOO_LONG, 3);
}

static void facebook_request_refusal_t_maps_each_build_reason(ctest_t *test) {
    CHECK_EQ_U64(test, facebook_refuse_code(FACEBOOK_BUILD_OK), CHANNELS_REFUSE_NONE);
    CHECK_EQ_U64(test, facebook_refuse_code(FACEBOOK_BUILD_BAD_SERVICE), CHANNELS_REFUSE_BAD_ROUTE);
    CHECK_EQ_U64(test, facebook_refuse_code(FACEBOOK_BUILD_UNSUPPORTED_OP), CHANNELS_REFUSE_UNSUPPORTED_OP);
    CHECK_EQ_U64(test, facebook_refuse_code(FACEBOOK_BUILD_BAD_PAGE_ID), CHANNELS_REFUSE_BAD_ROUTE);
    CHECK_EQ_U64(test, facebook_refuse_code(FACEBOOK_BUILD_BAD_POST_ID), CHANNELS_REFUSE_BAD_ROUTE);
    CHECK_EQ_U64(test, facebook_refuse_code(FACEBOOK_BUILD_EMPTY_TEXT), CHANNELS_REFUSE_CONTENT_MISSING);
    CHECK_EQ_U64(test, facebook_refuse_code(FACEBOOK_BUILD_BAD_UTF8), CHANNELS_REFUSE_CONTENT_MISSING);
    CHECK_EQ_U64(test, facebook_refuse_code(FACEBOOK_BUILD_TEXT_TOO_LONG), CHANNELS_REFUSE_OVER_LIMIT);
    CHECK_EQ_U64(test, facebook_refuse_code(FACEBOOK_BUILD_BODY_TOO_LONG), CHANNELS_REFUSE_OVER_LIMIT);
    CHECK_EQ_U64(test, facebook_refuse_code(FACEBOOK_BUILD_BAD_URL), CHANNELS_REFUSE_CONTENT_MISSING);
    CHECK_EQ_U64(test, facebook_refuse_code(FACEBOOK_BUILD_BAD_SCHEDULE), CHANNELS_REFUSE_BAD_ROUTE);
    CHECK_EQ_U64(test, facebook_refuse_code(FACEBOOK_BUILD_TEMPLATE_ERR), CHANNELS_REFUSE_OVER_LIMIT);
    CHECK_EQ_U64(test, facebook_refuse_code((facebook_build_reason)99), CHANNELS_REFUSE_BAD_ROUTE);
    CHECK_EQ_STR(test, facebook_build_reason_text((facebook_build_reason)99), "unknown build error");
}

static void facebook_request_refusal_t_builds_maximum_legal_ids(ctest_t *test) {
    static char long_page[33];
    static char long_post[129];
    facebook_request_input input;
    facebook_request_result built;
    memset(long_page, '2', 32);
    long_page[32] = '\0';
    memset(long_post, '1', 128);
    long_post[32] = '_';
    long_post[128] = '\0';
    input = facebook_request_audit_input(1);
    input.message = core_str_from_cstr("Event");
    input.page_id = (core_str_t){long_page, 32};
    CHECK(test, facebook_request_build(&input, NULL, &request_refusal_work, &built));
    CHECK(test, built.built && built.path_tpl.len > 0);
    input = facebook_request_audit_input(2);
    input.message = core_str_from_cstr("Edited");
    input.page_id = (core_str_t){long_post, 32};
    input.post_id = (core_str_t){long_post, 128};
    CHECK(test, facebook_request_build(&input, NULL, &request_refusal_work, &built));
    CHECK(test, built.built && built.path_tpl.len > 0);
    input = facebook_request_audit_input(3);
    input.page_id = (core_str_t){long_post, 32};
    input.post_id = (core_str_t){long_post, 128};
    CHECK(test, facebook_request_build(&input, NULL, &request_refusal_work, &built));
    CHECK(test, built.built && built.path_tpl.len > 0);
}

CTEST_SUITE("facebook_request_refusal",
            {"refuses_null_build_arguments", facebook_request_refusal_t_refuses_null_build_arguments},
            {"refuses_form_encoder_null_and_overflow",
             facebook_request_refusal_t_refuses_form_encoder_null_and_overflow},
            {"refuses_null_message_pointer", facebook_request_refusal_t_refuses_null_message_pointer},
            {"refuses_edit_bad_post_and_text", facebook_request_refusal_t_refuses_edit_bad_post_and_text},
            {"refuses_photo_bad_url", facebook_request_refusal_t_refuses_photo_bad_url},
            {"refuses_link_bad_url_shapes", facebook_request_refusal_t_refuses_link_bad_url_shapes},
            {"refuses_link_encoding_overflow", facebook_request_refusal_t_refuses_link_encoding_overflow},
            {"refuses_bad_schedule_from_descriptor",
             facebook_request_refusal_t_refuses_bad_schedule_from_descriptor},
            {"refuses_bad_page_id_shapes", facebook_request_refusal_t_refuses_bad_page_id_shapes},
            {"refuses_service_and_operation_codes",
             facebook_request_refusal_t_refuses_service_and_operation_codes},
            {"refuses_over_limit_text_and_body",
             facebook_request_refusal_t_refuses_over_limit_text_and_body},
            {"maps_each_build_reason", facebook_request_refusal_t_maps_each_build_reason},
            {"builds_maximum_legal_ids", facebook_request_refusal_t_builds_maximum_legal_ids})
