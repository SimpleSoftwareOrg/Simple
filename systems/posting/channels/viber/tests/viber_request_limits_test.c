#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/viber/tests/viber_bench.h"

static posting_content_view view_slot;
static viber_capture_out cap_slot;
static char cyrillic_text[16000];
static char long_url[2100];
static char escape_room[256];

static void check_request_error(ctest_t *test, uint32_t expected_err) {
    outcall_go req;
    outcall_result res;
    channels_done_arg done;
    viber_bench_init_go(&req, 20, 2, 1);
    viber_bench_run_request(&view_slot, &req, &cap_slot);
    CHECK_EQ_U64(test, cap_slot.count, 1);
    CHECK_EQ_U64(test, cap_slot.kind, CHANNELS_OUTCALL_RESULT);
    memcpy(&res, cap_slot.bytes, sizeof res);
    memcpy(&done, res.done_arg, sizeof done);
    CHECK_EQ_U64(test, res.outcome, 1);
    CHECK_EQ_U64(test, res.exchanged, 0);
    CHECK_EQ_U64(test, done.flags, 2);
    CHECK_EQ_U64(test, done.error_code, expected_err);
}

static void check_request_sent(ctest_t *test) {
    outcall_go req;
    viber_bench_init_go(&req, 20, 2, 1);
    viber_bench_run_request(&view_slot, &req, &cap_slot);
    CHECK_EQ_U64(test, cap_slot.count, 1);
    CHECK_EQ_U64(test, cap_slot.kind, CHANNELS_OUTCALL_REQUEST_HEADERS);
}

static void t_default_and_descriptor_limits_are_pinned(ctest_t *test) {
    viber_limits limits;
    editorial_channel_desc desc;
    viber_request_default_limits(&limits);
    CHECK_EQ_U64(test, limits.text_max_chars, 7000);
    CHECK_EQ_U64(test, limits.caption_max_chars, 768);
    CHECK_EQ_U64(test, limits.media_url_max_bytes, 2000);
    CHECK_EQ_U64(test, limits.image_max, 1);
    CHECK_EQ_U64(test, limits.image_max_bytes, 1048576);
    CHECK_EQ_U64(test, limits.media_formats, 1);
    viber_bench_init_desc(&desc);
    viber_request_limits_of(&desc, &limits);
    CHECK_EQ_U64(test, limits.text_max_chars, 768);
    CHECK_EQ_U64(test, limits.caption_max_chars, 768);
    CHECK_EQ_U64(test, limits.media_url_max_bytes, 2000);
    CHECK_EQ_U64(test, limits.image_max, 1);
    CHECK_EQ_U64(test, limits.image_max_bytes, 1048576);
    desc.image_max = 4u;
    viber_request_limits_of(&desc, &limits);
    CHECK_EQ_U64(test, limits.image_max, 1);
}

static void setup_case(bool with_desc, const char *text) {
    viber_bench_init_view(&view_slot, 20, 1, text);
    viber_bench_set_desc(&view_slot, with_desc);
    viber_bench_set_member(&view_slot, "admin-member-01=");
}

static void t_cyrillic_text_at_and_over_descriptor_limit_768(ctest_t *test) {
    viber_bench_repeat_cyrillic(cyrillic_text, 768);
    setup_case(true, cyrillic_text);
    check_request_sent(test);
    viber_bench_repeat_cyrillic(cyrillic_text, 769);
    setup_case(true, cyrillic_text);
    check_request_error(test, 3);
}

static void t_cyrillic_caption_at_and_over_limit_768(ctest_t *test) {
    viber_bench_repeat_cyrillic(cyrillic_text, 768);
    setup_case(true, cyrillic_text);
    viber_bench_set_pic(&view_slot, "https://media.example.test/p.jpg");
    check_request_sent(test);
    viber_bench_repeat_cyrillic(cyrillic_text, 769);
    setup_case(true, cyrillic_text);
    viber_bench_set_pic(&view_slot, "https://media.example.test/p.jpg");
    check_request_error(test, 3);
}

static void t_ascii_text_at_and_over_fallback_limit_7000(ctest_t *test) {
    memset(cyrillic_text, 'x', 7000);
    cyrillic_text[7000] = '\0';
    setup_case(false, cyrillic_text);
    check_request_sent(test);
    cyrillic_text[7000] = 'y';
    cyrillic_text[7001] = '\0';
    setup_case(false, cyrillic_text);
    check_request_error(test, 3);
}

static void t_cyrillic_text_count_at_fallback_limit_7000(ctest_t *test) {
    viber_limits limits;
    uint32_t chars = 0;
    viber_request_default_limits(&limits);
    CHECK_EQ_U64(test, limits.text_max_chars, 7000);
    viber_bench_repeat_cyrillic(cyrillic_text, 7000);
    CHECK(test, viber_request_count_chars((core_str_t){cyrillic_text, 14000}, &chars));
    CHECK_EQ_U64(test, chars, 7000);
    viber_bench_repeat_cyrillic(cyrillic_text, 7001);
    CHECK(test, viber_request_count_chars((core_str_t){cyrillic_text, 14002}, &chars));
    CHECK_EQ_U64(test, chars, 7001);
}

static void t_media_url_over_limit_and_bad_url_and_count_refused(ctest_t *test) {
    const char *prefix = "https://media.example.test/";
    size_t pre_len = strlen(prefix);
    memset(long_url, 'a', sizeof long_url);
    memcpy(long_url, prefix, pre_len);
    long_url[2000] = '\0';
    CHECK(test, viber_request_valid_media_url(core_str_from_cstr(long_url), 2000));
    long_url[2000] = 'b';
    long_url[2001] = '\0';
    CHECK(test, !viber_request_valid_media_url(core_str_from_cstr(long_url), 2000));
    setup_case(true, "ok");
    viber_bench_set_pic(&view_slot, "http://media.example.test/p.jpg");
    check_request_error(test, 2);
    setup_case(true, "ok");
    viber_bench_set_pic(&view_slot, "https://media.example.test/p.jpg");
    view_slot.image_count = 2;
    check_request_error(test, 3);
}

static void t_picture_address_must_end_jpg_or_jpeg_before_query(ctest_t *test) {
    CHECK(test, viber_request_valid_picture_url(core_str_from_cstr("https://media.example.test/a.jpg"), 2000));
    CHECK(test, viber_request_valid_picture_url(core_str_from_cstr("https://media.example.test/a.JPG"), 2000));
    CHECK(test, viber_request_valid_picture_url(core_str_from_cstr("https://media.example.test/a.JpEg?size=1"), 2000));
    CHECK(test, !viber_request_valid_picture_url(core_str_from_cstr("https://media.example.test/a.png"), 2000));
    CHECK(test, !viber_request_valid_picture_url(core_str_from_cstr("https://media.example.test/a.jpgx"), 2000));
    CHECK(test, !viber_request_valid_picture_url(core_str_from_cstr("https://media.example.test/a.jpg/tail"), 2000));
    CHECK(test, !viber_request_valid_picture_url(core_str_from_cstr("https://media.example.test/a.png?file=.jpg"), 2000));
    CHECK(test, !viber_request_valid_picture_url(core_str_from_cstr("https://media.example.test/a.webp?x=.jpg"), 2000));
    CHECK(test, !viber_request_valid_picture_url(core_str_from_cstr("http://media.example.test/a.jpg"), 2000));
    setup_case(true, "ok");
    viber_bench_set_pic(&view_slot, "https://media.example.test/poster.png");
    check_request_error(test, 2);
    setup_case(true, "ok");
    viber_bench_set_pic(&view_slot, "https://media.example.test/poster");
    check_request_error(test, 2);
}

static void t_json_escaping_covers_quotes_slash_ctrl_amp_pct_and_cyrillic(ctest_t *test) {
    core_buf_t out_buf;
    const char *raw = "a\"b\\c\n\t\x01&% \xD0\x9F\xD1\x80\xD0\xB8\xD0\xB2\xD0\xB5\xD1\x82";
    CHECK(test, core_buf_init(&out_buf, escape_room, sizeof escape_room));
    CHECK(test, viber_request_escape_json(&out_buf, core_str_from_cstr(raw)));
    CHECK_EQ_STR(test, core_buf_cstr(&out_buf),
                 "\"a\\\"b\\\\c\\u000a\\u0009\\u0001&% \xD0\x9F\xD1\x80\xD0\xB8\xD0\xB2\xD0\xB5\xD1\x82\"");
}

static void t_empty_text_and_bad_utf8_are_refused(ctest_t *test) {
    static char bad_text[] = "bad";
    setup_case(true, "");
    check_request_error(test, 2);
    bad_text[1] = (char)0xFF;
    setup_case(true, bad_text);
    check_request_error(test, 2);
}

CTEST_SUITE("viber_request_limits",
            {"default_and_descriptor_limits_are_pinned", t_default_and_descriptor_limits_are_pinned},
            {"cyrillic_text_at_and_over_descriptor_limit_768", t_cyrillic_text_at_and_over_descriptor_limit_768},
            {"cyrillic_caption_at_and_over_limit_768", t_cyrillic_caption_at_and_over_limit_768},
            {"ascii_text_at_and_over_fallback_limit_7000", t_ascii_text_at_and_over_fallback_limit_7000},
            {"cyrillic_text_count_at_fallback_limit_7000", t_cyrillic_text_count_at_fallback_limit_7000},
            {"media_url_over_limit_and_bad_url_and_count_refused",
             t_media_url_over_limit_and_bad_url_and_count_refused},
            {"picture_address_must_end_jpg_or_jpeg_before_query",
             t_picture_address_must_end_jpg_or_jpeg_before_query},
            {"json_escaping_covers_quotes_slash_ctrl_amp_pct_and_cyrillic",
             t_json_escaping_covers_quotes_slash_ctrl_amp_pct_and_cyrillic},
            {"empty_text_and_bad_utf8_are_refused", t_empty_text_and_bad_utf8_are_refused})
