#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/gbp/tests/gbp_request_bench.h"

static gbp_request_scratch gbp_req_refusal_scratch;
static gbp_request_built gbp_req_refusal_built;
static char gbp_req_refusal_summary[1500];
static char gbp_req_refusal_title[58];
static char gbp_req_refusal_url[512];
static char gbp_req_refusal_media[513];
static char gbp_req_refusal_long_summary[1502];

static void gbp_req_refusal_mark_built(void) {
    memset(&gbp_req_refusal_built, 0x5A, sizeof gbp_req_refusal_built);
}

static void gbp_req_refusal_expect_built_untouched(ctest_t *test) {
    CHECK_EQ_U64(test, gbp_req_refusal_built.fixed.go_seq, 0x5A5A5A5A5A5A5A5Au);
    CHECK_EQ_U64(test, gbp_req_refusal_built.tail_len, 0x5A5A5A5Au);
    CHECK_EQ_U64(test, gbp_req_refusal_built.tail[0], 0x5Au);
    CHECK_EQ_U64(test, gbp_req_refusal_built.tail[GBP_REQUEST_TAIL_ROOM - 1u], 0x5Au);
}

static void gbp_req_refusal_fill_max_input(gbp_post_input *input) {
    size_t idx = 0;
    for (idx = 0; idx < 1500; idx++) {
        gbp_req_refusal_summary[idx] = (char)1;
    }
    for (idx = 0; idx < 58; idx++) {
        gbp_req_refusal_title[idx] = (char)1;
    }
    memcpy(gbp_req_refusal_url, "https://", 8);
    for (idx = 8; idx < 512; idx++) {
        gbp_req_refusal_url[idx] = '\\';
    }
    *input = gbp_bench_post();
    input->lang = core_str_from_cstr("abcdefghijklmnop");
    input->summary = (core_str_t){gbp_req_refusal_summary, 1500};
    input->title = (core_str_t){gbp_req_refusal_title, 58};
    input->media_count = 1;
    input->media_url = (core_str_t){gbp_req_refusal_url, 512};
    input->cta_url = (core_str_t){gbp_req_refusal_url, 512};
}

static void t_check_post_null_input_refuses_bad_arg(ctest_t *test) {
    CHECK_EQ_I64(test, gbp_request_check_post(NULL, false), GBP_REQ_BAD_ARG);
    CHECK_EQ_I64(test, gbp_request_check_post(NULL, true), GBP_REQ_BAD_ARG);
}

static void t_build_null_input_scratch_or_built_refuses_bad_arg(ctest_t *test) {
    gbp_request_call call = gbp_bench_call_of(CHANNELS_OP_SEND, 1);
    gbp_post_input input = gbp_bench_post();
    gbp_req_refusal_mark_built();
    CHECK_EQ_I64(test, gbp_request_build_send(&call, NULL, &gbp_req_refusal_scratch, &gbp_req_refusal_built),
                 GBP_REQ_BAD_ARG);
    CHECK_EQ_I64(test, gbp_request_build_send(&call, &input, NULL, &gbp_req_refusal_built), GBP_REQ_BAD_ARG);
    CHECK_EQ_I64(test, gbp_request_build_send(&call, &input, &gbp_req_refusal_scratch, NULL), GBP_REQ_BAD_ARG);
    gbp_req_refusal_expect_built_untouched(test);
}

static void t_build_null_call_refuses_with_current_codes(ctest_t *test) {
    gbp_post_input input = gbp_bench_post();
    gbp_req_refusal_mark_built();
    CHECK_EQ_I64(test, gbp_request_build_send(NULL, &input, &gbp_req_refusal_scratch, &gbp_req_refusal_built),
                 GBP_REQ_UNSUPPORTED_OP);
    CHECK_EQ_I64(test, gbp_request_build_edit(NULL, &input, &gbp_req_refusal_scratch, &gbp_req_refusal_built),
                 GBP_REQ_UNSUPPORTED_OP);
    CHECK_EQ_I64(test,
                 gbp_request_build_delete(NULL, core_str_from_cstr(gbp_fx_remote_name), &gbp_req_refusal_scratch,
                                          &gbp_req_refusal_built),
                 GBP_REQ_BAD_ARG);
    CHECK_EQ_I64(test, gbp_request_build_check(NULL, &gbp_req_refusal_scratch, &gbp_req_refusal_built),
                 GBP_REQ_BAD_ARG);
    CHECK_EQ_I64(test, gbp_request_build_refresh(NULL, &gbp_req_refusal_scratch, &gbp_req_refusal_built),
                 GBP_REQ_BAD_ARG);
    gbp_req_refusal_expect_built_untouched(test);
}

static void t_build_wrong_operation_refuses_unsupported_op(ctest_t *test) {
    gbp_post_input input = gbp_bench_post();
    gbp_request_call call = gbp_bench_call_of(CHANNELS_OP_SEND, 2);
    input.remote_name = core_str_from_cstr(gbp_fx_remote_name);
    gbp_req_refusal_mark_built();
    CHECK_EQ_I64(test, gbp_request_build_edit(&call, &input, &gbp_req_refusal_scratch, &gbp_req_refusal_built),
                 GBP_REQ_UNSUPPORTED_OP);
    call = gbp_bench_call_of(CHANNELS_OP_CHECK, 3);
    CHECK_EQ_I64(test,
                 gbp_request_build_delete(&call, core_str_from_cstr(gbp_fx_remote_name), &gbp_req_refusal_scratch,
                                          &gbp_req_refusal_built),
                 GBP_REQ_UNSUPPORTED_OP);
    CHECK_EQ_I64(test, gbp_request_build_refresh(&call, &gbp_req_refusal_scratch, &gbp_req_refusal_built),
                 GBP_REQ_UNSUPPORTED_OP);
    call = gbp_bench_call_of(CHANNELS_OP_DELETE, 4);
    CHECK_EQ_I64(test, gbp_request_build_check(&call, &gbp_req_refusal_scratch, &gbp_req_refusal_built),
                 GBP_REQ_UNSUPPORTED_OP);
    gbp_req_refusal_expect_built_untouched(test);
}

static void t_build_send_edit_delete_refresh_refuse_bad_service(ctest_t *test) {
    gbp_post_input input = gbp_bench_post();
    gbp_request_call call = gbp_bench_call_of(CHANNELS_OP_SEND, 5);
    input.remote_name = core_str_from_cstr(gbp_fx_remote_name);
    call.outgoing.service = 4;
    gbp_req_refusal_mark_built();
    CHECK_EQ_I64(test, gbp_request_build_send(&call, &input, &gbp_req_refusal_scratch, &gbp_req_refusal_built),
                 GBP_REQ_BAD_SERVICE);
    call.outgoing.operation = CHANNELS_OP_EDIT;
    CHECK_EQ_I64(test, gbp_request_build_edit(&call, &input, &gbp_req_refusal_scratch, &gbp_req_refusal_built),
                 GBP_REQ_BAD_SERVICE);
    call.outgoing.operation = CHANNELS_OP_DELETE;
    CHECK_EQ_I64(test,
                 gbp_request_build_delete(&call, core_str_from_cstr(gbp_fx_remote_name), &gbp_req_refusal_scratch,
                                          &gbp_req_refusal_built),
                 GBP_REQ_BAD_SERVICE);
    call.outgoing.operation = CHANNELS_OP_TOKEN_REFRESH;
    CHECK_EQ_I64(test, gbp_request_build_refresh(&call, &gbp_req_refusal_scratch, &gbp_req_refusal_built),
                 GBP_REQ_BAD_SERVICE);
    gbp_req_refusal_expect_built_untouched(test);
}

static void t_check_post_bad_lang_refuses_long_and_unsafe(ctest_t *test) {
    gbp_request_call call = gbp_bench_call_of(CHANNELS_OP_SEND, 6);
    gbp_post_input input = gbp_bench_post();
    input.lang = core_str_from_cstr("abcdefghijklmnop");
    CHECK_EQ_I64(test, gbp_request_build_send(&call, &input, &gbp_req_refusal_scratch, &gbp_req_refusal_built),
                 GBP_REQ_OK);
    gbp_req_refusal_mark_built();
    input.lang = core_str_from_cstr("abcdefghijklmnopq");
    CHECK_EQ_I64(test, gbp_request_build_send(&call, &input, &gbp_req_refusal_scratch, &gbp_req_refusal_built),
                 GBP_REQ_BAD_LANG);
    input.lang = core_str_from_cstr("en_US");
    CHECK_EQ_I64(test, gbp_request_build_send(&call, &input, &gbp_req_refusal_scratch, &gbp_req_refusal_built),
                 GBP_REQ_BAD_LANG);
    input.lang = (core_str_t){NULL, 2};
    CHECK_EQ_I64(test, gbp_request_build_send(&call, &input, &gbp_req_refusal_scratch, &gbp_req_refusal_built),
                 GBP_REQ_BAD_LANG);
    gbp_req_refusal_expect_built_untouched(test);
}

static void t_check_post_title_invalid_utf8_refuses(ctest_t *test) {
    static const unsigned char bad_title[] = {'S', 0xff};
    gbp_request_call call = gbp_bench_call_of(CHANNELS_OP_SEND, 7);
    gbp_post_input input = gbp_bench_post();
    input.title = (core_str_t){(const char *)bad_title, sizeof bad_title};
    gbp_req_refusal_mark_built();
    CHECK_EQ_I64(test, gbp_request_build_send(&call, &input, &gbp_req_refusal_scratch, &gbp_req_refusal_built),
                 GBP_REQ_INVALID_UTF8);
    gbp_req_refusal_expect_built_untouched(test);
}

static void t_check_post_bad_target_name_and_ref_refuse(ctest_t *test) {
    gbp_post_input input = gbp_bench_post();
    gbp_request_call call = gbp_bench_call_of(CHANNELS_OP_EDIT, 8);
    input.remote_name = core_str_from_cstr("bad-name");
    gbp_req_refusal_mark_built();
    CHECK_EQ_I64(test, gbp_request_check_post(&input, true), GBP_REQ_BAD_NAME);
    CHECK_EQ_I64(test, gbp_request_build_edit(&call, &input, &gbp_req_refusal_scratch, &gbp_req_refusal_built),
                 GBP_REQ_BAD_NAME);
    input.remote_name = (core_str_t){NULL, 0};
    input.post_id_ref = core_str_from_cstr("bad/ref");
    CHECK_EQ_I64(test, gbp_request_check_post(&input, true), GBP_REQ_BAD_NAME);
    input.post_id_ref = core_str_from_cstr("01234567890123456789012345678901");
    CHECK_EQ_I64(test, gbp_request_check_post(&input, true), GBP_REQ_BAD_NAME);
    input.post_id_ref = core_str_from_cstr("0123456789012345678901234567890");
    CHECK_EQ_I64(test, gbp_request_check_post(&input, true), GBP_REQ_OK);
    gbp_req_refusal_expect_built_untouched(test);
}

static void t_check_post_ref_names_a_post_and_never_a_folder(ctest_t *test) {
    static const char *const BAD[] = {".", "..", "...", "7.7", "%2e%2e", "77/..", "..?x"};
    gbp_post_input input = gbp_bench_post();
    input.remote_name = (core_str_t){NULL, 0};
    for (size_t index = 0; index < sizeof BAD / sizeof BAD[0]; index++) {
        input.post_id_ref = core_str_from_cstr(BAD[index]);
        CHECK_EQ_I64(test, gbp_request_check_post(&input, true), GBP_REQ_BAD_NAME);
    }
    input.post_id_ref = core_str_from_cstr("7-7_a");
    CHECK_EQ_I64(test, gbp_request_check_post(&input, true), GBP_REQ_OK);
    input.remote_name = core_str_from_cstr("accounts/100001/locations/200002/localPosts/..");
    CHECK_EQ_I64(test, gbp_request_check_post(&input, true), GBP_REQ_BAD_NAME);
}

static void t_check_post_media_without_count_or_short_url_refuses(ctest_t *test) {
    gbp_request_call call = gbp_bench_call_of(CHANNELS_OP_SEND, 9);
    gbp_post_input input = gbp_bench_post();
    size_t idx = 0;
    memcpy(gbp_req_refusal_media, "https://", 8);
    for (idx = 8; idx < 513; idx++) {
        gbp_req_refusal_media[idx] = 'a';
    }
    gbp_req_refusal_mark_built();
    input.media_count = 0;
    input.media_url = core_str_from_cstr("https://media.example/one.jpg");
    CHECK_EQ_I64(test, gbp_request_build_send(&call, &input, &gbp_req_refusal_scratch, &gbp_req_refusal_built),
                 GBP_REQ_BAD_URL);
    input.media_count = 1;
    input.media_url = core_str_from_cstr("");
    CHECK_EQ_I64(test, gbp_request_build_send(&call, &input, &gbp_req_refusal_scratch, &gbp_req_refusal_built),
                 GBP_REQ_BAD_URL);
    input.media_url = (core_str_t){gbp_req_refusal_media, 513};
    CHECK_EQ_I64(test, gbp_request_build_send(&call, &input, &gbp_req_refusal_scratch, &gbp_req_refusal_built),
                 GBP_REQ_BAD_URL);
    gbp_req_refusal_expect_built_untouched(test);
}

static void t_check_post_bad_utc_and_offset_refuses(ctest_t *test) {
    gbp_request_call call = gbp_bench_call_of(CHANNELS_OP_SEND, 10);
    gbp_post_input input = gbp_bench_post();
    gbp_req_refusal_mark_built();
    input.start_utc = 0;
    CHECK_EQ_I64(test, gbp_request_build_send(&call, &input, &gbp_req_refusal_scratch, &gbp_req_refusal_built),
                 GBP_REQ_BAD_TIME);
    input = gbp_bench_post();
    input.end_utc = 7258032000;
    CHECK_EQ_I64(test, gbp_request_build_send(&call, &input, &gbp_req_refusal_scratch, &gbp_req_refusal_built),
                 GBP_REQ_BAD_TIME);
    input = gbp_bench_post();
    input.start_offset_s = -43201;
    CHECK_EQ_I64(test, gbp_request_build_send(&call, &input, &gbp_req_refusal_scratch, &gbp_req_refusal_built),
                 GBP_REQ_BAD_TIME);
    input = gbp_bench_post();
    input.end_offset_s = 50401;
    CHECK_EQ_I64(test, gbp_request_build_send(&call, &input, &gbp_req_refusal_scratch, &gbp_req_refusal_built),
                 GBP_REQ_BAD_TIME);
    gbp_req_refusal_expect_built_untouched(test);
}

static void t_refuse_code_maps_each_reason_by_literal(ctest_t *test) {
    CHECK_EQ_U64(test, gbp_refuse_code(GBP_REQ_OK), 0);
    CHECK_EQ_U64(test, gbp_refuse_code(GBP_REQ_UNSUPPORTED_OP), 1);
    CHECK_EQ_U64(test, gbp_refuse_code(GBP_REQ_NO_LOCAL_TIME), 2);
    CHECK_EQ_U64(test, gbp_refuse_code(GBP_REQ_BAD_TIME), 2);
    CHECK_EQ_U64(test, gbp_refuse_code(GBP_REQ_BAD_URL), 2);
    CHECK_EQ_U64(test, gbp_refuse_code(GBP_REQ_INVALID_UTF8), 2);
    CHECK_EQ_U64(test, gbp_refuse_code(GBP_REQ_BAD_LANG), 2);
    CHECK_EQ_U64(test, gbp_refuse_code(GBP_REQ_TEXT_LIMIT), 3);
    CHECK_EQ_U64(test, gbp_refuse_code(GBP_REQ_TITLE_LIMIT), 3);
    CHECK_EQ_U64(test, gbp_refuse_code(GBP_REQ_MEDIA_LIMIT), 3);
    CHECK_EQ_U64(test, gbp_refuse_code(GBP_REQ_TOO_LARGE), 3);
    CHECK_EQ_U64(test, gbp_refuse_code(GBP_REQ_BAD_ARG), 4);
    CHECK_EQ_U64(test, gbp_refuse_code(GBP_REQ_BAD_SERVICE), 4);
    CHECK_EQ_U64(test, gbp_refuse_code(GBP_REQ_BAD_NAME), 4);
    CHECK_EQ_U64(test, gbp_refuse_code((gbp_req_reason)99), 2);
}

static void t_max_valid_post_is_accepted_without_too_large(ctest_t *test) {
    gbp_request_call call = gbp_bench_call_of(CHANNELS_OP_SEND, 11);
    gbp_post_input input;
    gbp_req_refusal_fill_max_input(&input);
    CHECK_EQ_I64(test, gbp_request_build_send(&call, &input, &gbp_req_refusal_scratch, &gbp_req_refusal_built),
                 GBP_REQ_OK);
    CHECK_EQ_U64(test, gbp_req_refusal_built.fixed.body_bytes, 11789);
    CHECK(test, gbp_req_refusal_built.tail_len < 13312);
}

static void t_module_send_over_summary_limit_refuses_code_3(ctest_t *test) {
    gbp_post_input post = gbp_bench_post();
    gbp_request_call call;
    memset(gbp_req_refusal_long_summary, 'a', 1501);
    gbp_req_refusal_long_summary[1501] = '\0';
    post.summary = (core_str_t){gbp_req_refusal_long_summary, 1501};
    CHECK(test, gbp_bench_open());
    gbp_bench_seed(&post, true, true);
    call = gbp_bench_call_of(CHANNELS_OP_SEND, 0);
    gbp_bench_fill_pub(&call.outgoing);
    CHECK_EQ_I64(test, gbp_bench_step_go(&call.outgoing), EVTEST_OK);
    CHECK_EQ_U64(test, gbp_bench_outputs(), 1);
    CHECK(test, gbp_bench_is_refused_code(gbp_bench_last_seq(), 3));
}

static void t_module_small_scratch_refuses_code_3(ctest_t *test) {
    gbp_request_call call = gbp_bench_call_of(CHANNELS_OP_SEND, 0);
    CHECK(test, gbp_bench_open());
    gbp_bench_set_small_scratch(true);
    CHECK_EQ_I64(test, gbp_bench_step_go(&call.outgoing), EVTEST_OK);
    CHECK_EQ_U64(test, gbp_bench_outputs(), 1);
    CHECK(test, gbp_bench_is_refused_code(gbp_bench_last_seq(), 3));
}

static void t_module_refuses_stale_revision_as_code_2(ctest_t *test) {
    gbp_post_input post = gbp_bench_post();
    gbp_request_call call;
    channels_call_arg arg;
    CHECK(test, gbp_bench_open());
    gbp_bench_seed(&post, true, true);
    call = gbp_bench_call_of(CHANNELS_OP_SEND, 0);
    gbp_bench_fill_pub(&call.outgoing);
    memcpy(&arg, call.outgoing.arg, sizeof arg);
    arg.revision = 2;
    memcpy(call.outgoing.arg, &arg, sizeof arg);
    CHECK_EQ_I64(test, gbp_bench_step_go(&call.outgoing), EVTEST_OK);
    CHECK(test, gbp_bench_is_refused_code(gbp_bench_last_seq(), 2));
}

static void t_module_refuses_unknown_pub_as_code_2(ctest_t *test) {
    gbp_post_input post = gbp_bench_post();
    gbp_request_call call;
    channels_call_arg arg;
    CHECK(test, gbp_bench_open());
    gbp_bench_seed(&post, true, true);
    call = gbp_bench_call_of(CHANNELS_OP_SEND, 0);
    gbp_bench_fill_pub(&call.outgoing);
    memcpy(&arg, call.outgoing.arg, sizeof arg);
    arg.pub_id[0] = 0x99u;
    memcpy(call.outgoing.arg, &arg, sizeof arg);
    CHECK_EQ_I64(test, gbp_bench_step_go(&call.outgoing), EVTEST_OK);
    CHECK(test, gbp_bench_is_refused_code(gbp_bench_last_seq(), 2));
}

static void t_module_refuses_bad_zone_as_code_2(ctest_t *test) {
    gbp_post_input post = gbp_bench_post();
    gbp_request_call call;
    post.start_offset_s = 60000;
    post.end_offset_s = 60000;
    CHECK(test, gbp_bench_open());
    gbp_bench_seed(&post, true, true);
    call = gbp_bench_call_of(CHANNELS_OP_SEND, 0);
    gbp_bench_fill_pub(&call.outgoing);
    CHECK_EQ_I64(test, gbp_bench_step_go(&call.outgoing), EVTEST_OK);
    CHECK(test, gbp_bench_is_refused_code(gbp_bench_last_seq(), 2));
}

CTEST_SUITE("gbp_request_refusal",
            {"check_post_ref_names_a_post_and_never_a_folder", t_check_post_ref_names_a_post_and_never_a_folder},
            {"check_post_null_input_refuses_bad_arg", t_check_post_null_input_refuses_bad_arg},
            {"build_null_input_scratch_or_built_refuses_bad_arg",
             t_build_null_input_scratch_or_built_refuses_bad_arg},
            {"build_null_call_refuses_with_current_codes", t_build_null_call_refuses_with_current_codes},
            {"build_wrong_operation_refuses_unsupported_op", t_build_wrong_operation_refuses_unsupported_op},
            {"build_send_edit_delete_refresh_refuse_bad_service",
             t_build_send_edit_delete_refresh_refuse_bad_service},
            {"check_post_bad_lang_refuses_long_and_unsafe", t_check_post_bad_lang_refuses_long_and_unsafe},
            {"check_post_title_invalid_utf8_refuses", t_check_post_title_invalid_utf8_refuses},
            {"check_post_bad_target_name_and_ref_refuse", t_check_post_bad_target_name_and_ref_refuse},
            {"check_post_media_without_count_or_short_url_refuses",
             t_check_post_media_without_count_or_short_url_refuses},
            {"check_post_bad_utc_and_offset_refuses", t_check_post_bad_utc_and_offset_refuses},
            {"refuse_code_maps_each_reason_by_literal", t_refuse_code_maps_each_reason_by_literal},
            {"max_valid_post_is_accepted_without_too_large", t_max_valid_post_is_accepted_without_too_large},
            {"module_send_over_summary_limit_refuses_code_3", t_module_send_over_summary_limit_refuses_code_3},
            {"module_small_scratch_refuses_code_3", t_module_small_scratch_refuses_code_3},
            {"module_refuses_stale_revision_as_code_2", t_module_refuses_stale_revision_as_code_2},
            {"module_refuses_unknown_pub_as_code_2", t_module_refuses_unknown_pub_as_code_2},
            {"module_refuses_bad_zone_as_code_2", t_module_refuses_bad_zone_as_code_2})
