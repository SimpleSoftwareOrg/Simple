#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/viber/tests/viber_bench.h"

static posting_content_view request_refusal_view;
static viber_capture_out request_refusal_cap;
static char request_refusal_long_text[7001];
static unsigned char request_refusal_event[256];
static char request_refusal_small_room[16];
static uint16_t request_refusal_event_kind;
static uint32_t request_refusal_event_bytes;
static uint32_t request_refusal_event_count;

static unsigned char *request_refusal_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    (void)out;
    if (request_refusal_event_count != 0 || len > sizeof request_refusal_event) return NULL;
    request_refusal_event_kind = kind;
    request_refusal_event_bytes = len;
    memset(request_refusal_event, 0, len);
    return request_refusal_event;
}

static void request_refusal_commit(ev_out *out) {
    (void)out;
    request_refusal_event_count += 1;
}

static void *request_refusal_small_scratch(ev_out *out, uint32_t *bytes) {
    (void)out;
    *bytes = sizeof request_refusal_small_room;
    return request_refusal_small_room;
}

static void viber_request_refusal_check_result(ctest_t *test, const outcall_result *result, uint32_t expected_code) {
    channels_done_arg done;
    memcpy(&done, result->done_arg, sizeof done);
    CHECK_EQ_U64(test, result->outcome, 1);
    CHECK_EQ_U64(test, result->exchanged, 0);
    CHECK_EQ_U64(test, result->http_status, 0);
    CHECK_EQ_U64(test, done.flags, 2);
    CHECK_EQ_U64(test, done.error_code, expected_code);
}

static void viber_request_refusal_expect_refused(ctest_t *test, uint32_t expected_code) {
    outcall_result result;
    CHECK_EQ_U64(test, request_refusal_cap.count, 1);
    CHECK_EQ_U64(test, request_refusal_cap.first_kind, CHANNELS_OUTCALL_RESULT);
    CHECK_EQ_U64(test, request_refusal_cap.kind, CHANNELS_OUTCALL_RESULT);
    CHECK_EQ_U64(test, request_refusal_cap.len, sizeof result);
    memcpy(&result, request_refusal_cap.bytes, sizeof result);
    viber_request_refusal_check_result(test, &result, expected_code);
}

static void viber_request_refusal_setup(bool with_desc, const char *text) {
    viber_bench_init_view(&request_refusal_view, 20, 1, text);
    viber_bench_set_desc(&request_refusal_view, with_desc);
    viber_bench_set_member(&request_refusal_view, "admin-member-01=");
}

static void viber_request_refusal_run(ctest_t *test, const outcall_go *request, uint32_t expected_code) {
    viber_bench_run_request(&request_refusal_view, request, &request_refusal_cap);
    viber_request_refusal_expect_refused(test, expected_code);
}

static void t_non_single_step_is_refused_with_unsupported_op(ctest_t *test) {
    static const uint8_t steps[] = {1u, 2u};
    outcall_go request;
    channels_call_arg arg;
    viber_request_refusal_setup(true, "Hello");
    for (size_t idx = 0; idx < sizeof steps / sizeof steps[0]; idx++) {
        viber_bench_init_go(&request, 20, 2, 1);
        memcpy(&arg, request.arg, sizeof arg);
        arg.step = steps[idx];
        memcpy(request.arg, &arg, sizeof arg);
        viber_request_refusal_run(test, &request, 1);
    }
}

static void t_a_picture_without_a_text_is_refused(ctest_t *test) {
    outcall_go request;
    viber_request_refusal_setup(true, "");
    viber_bench_set_pic(&request_refusal_view, "https://media.example.test/img.jpg");
    viber_bench_init_go(&request, 20, 2, 1);
    viber_request_refusal_run(test, &request, 2);
    viber_request_refusal_setup(true, "Hello");
    viber_bench_set_pic(&request_refusal_view, "https://media.example.test/img.jpg");
    viber_bench_run_request(&request_refusal_view, &request, &request_refusal_cap);
    CHECK_EQ_U64(test, request_refusal_cap.kind, CHANNELS_OUTCALL_REQUEST_HEADERS);
}

static void t_channel_mismatch_is_refused_as_content_missing(ctest_t *test) {
    outcall_go request;
    channels_call_arg arg;
    viber_request_refusal_setup(true, "Hello");
    viber_bench_init_go(&request, 20, 2, 1);
    memcpy(&arg, request.arg, sizeof arg);
    arg.channel = 1;
    memcpy(request.arg, &arg, sizeof arg);
    viber_request_refusal_run(test, &request, 2);
}

static void t_oversize_call_ref_fallback_is_refused_as_bad_route(ctest_t *test) {
    outcall_go request;
    channels_call_arg arg;
    viber_bench_init_view(&request_refusal_view, 20, 1, "Hello");
    viber_bench_set_desc(&request_refusal_view, true);
    viber_bench_init_go(&request, 20, 2, 1);
    memcpy(&arg, request.arg, sizeof arg);
    arg.ref_bytes = 32;
    memcpy(request.arg, &arg, sizeof arg);
    viber_request_refusal_run(test, &request, 4);
}

static void t_call_ref_fallback_at_31_bytes_is_sent(ctest_t *test) {
    outcall_go request;
    channels_call_arg arg;
    viber_bench_init_view(&request_refusal_view, 21, 1, "Hello");
    viber_bench_set_desc(&request_refusal_view, true);
    viber_bench_init_go(&request, 21, 2, 1);
    memcpy(&arg, request.arg, sizeof arg);
    arg.ref_bytes = 31;
    memset(arg.ref, 'a', 31);
    memcpy(request.arg, &arg, sizeof arg);
    viber_bench_run_request(&request_refusal_view, &request, &request_refusal_cap);
    CHECK_EQ_U64(test, request_refusal_cap.count, 1);
    CHECK_EQ_U64(test, request_refusal_cap.kind, CHANNELS_OUTCALL_REQUEST_HEADERS);
}

static void t_text_escaping_over_body_cap_is_refused_as_over_limit(ctest_t *test) {
    outcall_go request;
    memset(request_refusal_long_text, 1, 7000);
    request_refusal_long_text[0] = 'A';
    request_refusal_long_text[7000] = '\0';
    viber_request_refusal_setup(false, request_refusal_long_text);
    viber_bench_init_go(&request, 20, 2, 1);
    viber_request_refusal_run(test, &request, 3);
}

static void t_insufficient_request_scratch_is_refused_as_over_limit(ctest_t *test) {
    outcall_go request;
    ev_view view;
    ev_head head = {.kind = CHANNELS_OUTCALL_GO, .len = sizeof request, .seq = 77};
    ev_out out;
    outcall_result result;
    unsigned char request_bytes[sizeof request];
    memset(&view, 0, sizeof view);
    static const ev_out_ops request_refusal_out_ops = {
        .reserve = request_refusal_reserve,
        .commit = request_refusal_commit,
        .scratch = request_refusal_small_scratch,
    };
    out = (ev_out){.ops = &request_refusal_out_ops, .host = NULL};
    request_refusal_event_count = 0;
    request_refusal_event_kind = 0;
    request_refusal_event_bytes = 0;
    viber_bench_init_go(&request, 20, 2, 1);
    memcpy(request_bytes, &request, sizeof request);
    viber_module.handlers[0].handle(&view, &head, request_bytes, &out);
    CHECK_EQ_U64(test, request_refusal_event_count, 1);
    CHECK_EQ_U64(test, request_refusal_event_kind, CHANNELS_OUTCALL_RESULT);
    CHECK_EQ_U64(test, request_refusal_event_bytes, sizeof result);
    memcpy(&result, request_refusal_event, sizeof result);
    viber_request_refusal_check_result(test, &result, 3);
}

static void t_count_chars_refuses_null_output_null_pointer_and_bad_utf8(ctest_t *test) {
    static const char bad_utf8[2] = {'a', (char)0xFF};
    uint32_t chars = 99;
    CHECK(test, !viber_request_count_chars(core_str_from_cstr("abc"), NULL));
    CHECK(test, !viber_request_count_chars((core_str_t){NULL, 1}, &chars));
    CHECK_EQ_U64(test, chars, 99);
    CHECK(test, !viber_request_count_chars((core_str_t){bad_utf8, 2}, &chars));
    CHECK_EQ_U64(test, chars, 99);
    CHECK(test, viber_request_count_chars((core_str_t){NULL, 0}, &chars));
    CHECK_EQ_U64(test, chars, 0);
}

static void t_escape_json_refuses_null_buffer_overflow_and_bad_utf8(ctest_t *test) {
    static const char bad_utf8[2] = {'a', (char)0xC0};
    core_buf_t out_buf;
    char room[4];
    CHECK(test, !viber_request_escape_json(NULL, core_str_from_cstr("a")));
    CHECK(test, core_buf_init(&out_buf, room, sizeof room));
    CHECK(test, !viber_request_escape_json(&out_buf, core_str_from_cstr("overflow")));
    CHECK(test, core_buf_overflow(&out_buf));
    CHECK(test, core_buf_len(&out_buf) < sizeof room);
    CHECK(test, core_buf_init(&out_buf, room, sizeof room));
    CHECK(test, !viber_request_escape_json(&out_buf, (core_str_t){bad_utf8, 2}));
    CHECK(test, !core_buf_overflow(&out_buf));
}

static void t_valid_member_refuses_empty_null_oversize_and_nonprintable(ctest_t *test) {
    char member[66];
    memset(member, 'a', 65);
    member[65] = '\0';
    CHECK(test, !viber_request_valid_member((core_str_t){NULL, 0}));
    CHECK(test, !viber_request_valid_member((core_str_t){member, 0}));
    CHECK(test, !viber_request_valid_member((core_str_t){NULL, 1}));
    CHECK(test, viber_request_valid_member((core_str_t){member, 64}));
    CHECK(test, !viber_request_valid_member((core_str_t){member, 65}));
    CHECK(test, !viber_request_valid_member(core_str_from_cstr("a b")));
    CHECK(test, !viber_request_valid_member(core_str_from_cstr("a\x7f")));
    CHECK(test, viber_request_valid_member(core_str_from_cstr("!~")));
}

static void t_valid_media_url_refuses_null_short_bad_scheme_and_split(ctest_t *test) {
    CHECK(test, !viber_request_valid_media_url((core_str_t){NULL, 0}, 2000));
    CHECK(test, !viber_request_valid_media_url((core_str_t){NULL, 9}, 2000));
    CHECK(test, !viber_request_valid_media_url(core_str_from_cstr("https://"), 2000));
    CHECK(test, !viber_request_valid_media_url(core_str_from_cstr("https://host"), 2000));
    CHECK(test, !viber_request_valid_media_url(core_str_from_cstr("http://host/x"), 2000));
    CHECK(test, !viber_request_valid_media_url(core_str_from_cstr("https://host/x"), 8));
    CHECK(test, !viber_request_valid_media_url(core_str_from_cstr("https://bad host/x"), 2000));
    CHECK(test, viber_request_valid_media_url(core_str_from_cstr("https://host/x"), 2000));
}

static void t_valid_picture_url_refuses_invalid_media_urls(ctest_t *test) {
    CHECK(test, !viber_request_valid_picture_url((core_str_t){NULL, 0}, 2000));
    CHECK(test, !viber_request_valid_picture_url(core_str_from_cstr("https://host"), 2000));
    CHECK(test, !viber_request_valid_picture_url(core_str_from_cstr("https://host/a.png"), 2000));
}

static void t_image_check_refuses_missing_content_and_missing_url(ctest_t *test) {
    CHECK_EQ_U64(test, viber_request_check_image(NULL, NULL), 1);
    viber_bench_init_view(&request_refusal_view, 60, 1, "Caption");
    viber_bench_set_desc(&request_refusal_view, true);
    request_refusal_view.image_count = 1;
    CHECK_EQ_U64(test, viber_request_check_image(&request_refusal_view, &request_refusal_view.desc), 1);
    request_refusal_view.images[0].has_url = 1;
    CHECK_EQ_U64(test, viber_request_check_image(&request_refusal_view, &request_refusal_view.desc), 1);
    request_refusal_view.images[0].url_len = 1;
    request_refusal_view.images[0].url[0] = 'x';
    CHECK_EQ_U64(test, viber_request_check_image(&request_refusal_view, &request_refusal_view.desc), 1);
    CHECK_EQ_U64(test, viber_request_image_refusal(VIBER_IMAGE_MISSING), 2);
}

CTEST_SUITE("viber_request_refusal",
            {"non_single_step_is_refused_with_unsupported_op",
             t_non_single_step_is_refused_with_unsupported_op},
            {"channel_mismatch_is_refused_as_content_missing",
             t_channel_mismatch_is_refused_as_content_missing},
            {"oversize_call_ref_fallback_is_refused_as_bad_route",
             t_oversize_call_ref_fallback_is_refused_as_bad_route},
            {"call_ref_fallback_at_31_bytes_is_sent", t_call_ref_fallback_at_31_bytes_is_sent},
            {"a_picture_without_a_text_is_refused", t_a_picture_without_a_text_is_refused},
            {"text_escaping_over_body_cap_is_refused_as_over_limit",
             t_text_escaping_over_body_cap_is_refused_as_over_limit},
            {"insufficient_request_scratch_is_refused_as_over_limit",
             t_insufficient_request_scratch_is_refused_as_over_limit},
            {"count_chars_refuses_null_output_null_pointer_and_bad_utf8",
             t_count_chars_refuses_null_output_null_pointer_and_bad_utf8},
            {"escape_json_refuses_null_buffer_overflow_and_bad_utf8",
             t_escape_json_refuses_null_buffer_overflow_and_bad_utf8},
            {"valid_member_refuses_empty_null_oversize_and_nonprintable",
             t_valid_member_refuses_empty_null_oversize_and_nonprintable},
            {"valid_media_url_refuses_null_short_bad_scheme_and_split",
             t_valid_media_url_refuses_null_short_bad_scheme_and_split},
            {"valid_picture_url_refuses_invalid_media_urls",
             t_valid_picture_url_refuses_invalid_media_urls},
            {"image_check_refuses_missing_content_and_missing_url",
             t_image_check_refuses_missing_content_and_missing_url})
