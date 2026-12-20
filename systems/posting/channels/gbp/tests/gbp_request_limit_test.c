#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/gbp/tests/gbp_request_bench.h"

static gbp_request_scratch scratch;
static gbp_request_built built;
static unsigned char cyrillic_buf[3100];

static size_t fill_cyrillic(size_t chars) {
    size_t pos = 0;
    for (size_t idx = 0; idx < chars; idx++) {
        cyrillic_buf[pos] = 0xd0;
        cyrillic_buf[pos + 1] = 0x90;
        pos += 2;
    }
    return pos;
}

static void t_cyrillic_summary_at_1500_passes_and_1501_refuses(ctest_t *test) {
    gbp_request_call call = gbp_bench_call_of(CHANNELS_OP_SEND, 1);
    gbp_post_input input = gbp_bench_post();
    size_t bytes = fill_cyrillic(1500);
    CHECK_EQ_U64(test, bytes, 3000);
    input.summary = (core_str_t){(const char *)cyrillic_buf, bytes};
    CHECK_EQ_I64(test, gbp_request_build_send(&call, &input, &scratch, &built), GBP_REQ_OK);
    bytes = fill_cyrillic(1501);
    input.summary = (core_str_t){(const char *)cyrillic_buf, bytes};
    CHECK_EQ_I64(test, gbp_request_build_send(&call, &input, &scratch, &built), GBP_REQ_TEXT_LIMIT);
}

static void t_cyrillic_title_at_58_passes_and_59_refuses(ctest_t *test) {
    gbp_request_call call = gbp_bench_call_of(CHANNELS_OP_SEND, 2);
    gbp_post_input input = gbp_bench_post();
    size_t bytes = fill_cyrillic(58);
    CHECK_EQ_U64(test, bytes, 116);
    input.title = (core_str_t){(const char *)cyrillic_buf, bytes};
    CHECK_EQ_I64(test, gbp_request_build_send(&call, &input, &scratch, &built), GBP_REQ_OK);
    bytes = fill_cyrillic(59);
    input.title = (core_str_t){(const char *)cyrillic_buf, bytes};
    CHECK_EQ_I64(test, gbp_request_build_send(&call, &input, &scratch, &built), GBP_REQ_TITLE_LIMIT);
    input.title = core_str_from_cstr("");
    CHECK_EQ_I64(test, gbp_request_build_send(&call, &input, &scratch, &built), GBP_REQ_TITLE_LIMIT);
}

static void t_media_limit_is_one_https_picture(ctest_t *test) {
    gbp_request_call call = gbp_bench_call_of(CHANNELS_OP_SEND, 3);
    gbp_post_input input = gbp_bench_post();
    input.media_count = 2;
    input.media_url = core_str_from_cstr("https://media.example/one.jpg");
    CHECK_EQ_I64(test, gbp_request_build_send(&call, &input, &scratch, &built), GBP_REQ_MEDIA_LIMIT);
    input.media_count = 1;
    input.media_url = core_str_from_cstr("http://media.example/one.jpg");
    CHECK_EQ_I64(test, gbp_request_build_send(&call, &input, &scratch, &built), GBP_REQ_BAD_URL);
    input.media_count = 0;
    input.media_url = core_str_from_cstr("");
    input.cta_url = core_str_from_cstr("http://tickets.example/show");
    CHECK_EQ_I64(test, gbp_request_build_send(&call, &input, &scratch, &built), GBP_REQ_BAD_URL);
}

static void t_missing_local_time_or_reversed_schedule_refuses(ctest_t *test) {
    gbp_request_call call = gbp_bench_call_of(CHANNELS_OP_SEND, 4);
    gbp_post_input input = gbp_bench_post();
    input.has_local_time = 0;
    CHECK_EQ_I64(test, gbp_request_build_send(&call, &input, &scratch, &built), GBP_REQ_NO_LOCAL_TIME);
    input.has_local_time = 1;
    input.end_utc = input.start_utc;
    CHECK_EQ_I64(test, gbp_request_build_send(&call, &input, &scratch, &built), GBP_REQ_BAD_TIME);
    input.end_utc = GBP_BENCH_END_UTC;
    input.start_offset_s = 60000;
    CHECK_EQ_I64(test, gbp_request_build_send(&call, &input, &scratch, &built), GBP_REQ_BAD_TIME);
}

static void t_invalid_utf8_lang_name_service_and_op_refuse(ctest_t *test) {
    static const unsigned char bad_utf8[] = {'a', 0xff};
    gbp_request_call call = gbp_bench_call_of(CHANNELS_OP_SEND, 5);
    gbp_post_input input = gbp_bench_post();
    input.summary = (core_str_t){(const char *)bad_utf8, sizeof bad_utf8};
    CHECK_EQ_I64(test, gbp_request_build_send(&call, &input, &scratch, &built), GBP_REQ_INVALID_UTF8);
    input = gbp_bench_post();
    input.lang = core_str_from_cstr("e");
    CHECK_EQ_I64(test, gbp_request_build_send(&call, &input, &scratch, &built), GBP_REQ_BAD_LANG);
    call.outgoing.service = 4;
    CHECK_EQ_I64(test, gbp_request_build_check(&call, &scratch, &built), GBP_REQ_BAD_SERVICE);
    call = gbp_bench_call_of(CHANNELS_OP_PUBLISH_STEP, 6);
    CHECK_EQ_I64(test, gbp_request_build_send(&call, &input, &scratch, &built), GBP_REQ_UNSUPPORTED_OP);
    call = gbp_bench_call_of(CHANNELS_OP_DELETE, 7);
    CHECK_EQ_I64(test, gbp_request_build_delete(&call, core_str_from_cstr("bad-name"), &scratch, &built),
                 GBP_REQ_BAD_NAME);
}

CTEST_SUITE("gbp_request_limit",
            {"cyrillic_summary_at_1500_passes_and_1501_refuses", t_cyrillic_summary_at_1500_passes_and_1501_refuses},
            {"cyrillic_title_at_58_passes_and_59_refuses", t_cyrillic_title_at_58_passes_and_59_refuses},
            {"media_limit_is_one_https_picture", t_media_limit_is_one_https_picture},
            {"missing_local_time_or_reversed_schedule_refuses", t_missing_local_time_or_reversed_schedule_refuses},
            {"invalid_utf8_lang_name_service_and_op_refuse", t_invalid_utf8_lang_name_service_and_op_refuse})
