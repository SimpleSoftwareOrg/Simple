#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/viber/tests/viber_bench.h"

static viber_config cfg_slot;
static viber_draft draft_slot;
static viber_capture_out cap_slot;
static char cyrillic_text[16000];
static char long_url[2100];
static char escape_room[256];

static void check_request_error(ctest_t *test, uint32_t expected_err) {
    outcall_go req;
    outcall_result res;
    channels_done_arg done;
    viber_bench_init_go(&req, 20, 2, 1);
    viber_bench_run_request(&cfg_slot, &draft_slot, &req, &cap_slot);
    CHECK_EQ_U64(test, cap_slot.count, 1);
    CHECK_EQ_U64(test, cap_slot.kind, CHANNELS_OUTCALL_RESULT);
    memcpy(&res, cap_slot.bytes, sizeof res);
    memcpy(&done, res.done_arg, sizeof done);
    CHECK_EQ_U64(test, res.outcome, 1);
    CHECK_EQ_U64(test, res.exchanged, 0);
    CHECK_EQ_U64(test, done.flags, 2);
    CHECK_EQ_U64(test, done.error_code, expected_err);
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
}

static void t_cyrillic_text_at_and_over_descriptor_limit_768(ctest_t *test) {
    outcall_go req;
    viber_bench_init_config(&cfg_slot, true, "admin-member-01=");
    viber_bench_repeat_cyrillic(cyrillic_text, 768);
    viber_bench_init_draft_text(&draft_slot, 20, 1, cyrillic_text);
    viber_bench_init_go(&req, 20, 2, 1);
    viber_bench_run_request(&cfg_slot, &draft_slot, &req, &cap_slot);
    CHECK_EQ_U64(test, cap_slot.kind, CHANNELS_OUTCALL_REQUEST);
    viber_bench_repeat_cyrillic(cyrillic_text, 769);
    viber_bench_init_draft_text(&draft_slot, 20, 1, cyrillic_text);
    check_request_error(test, 9008);
}

static void t_cyrillic_caption_at_and_over_limit_768(ctest_t *test) {
    outcall_go req;
    viber_bench_init_config(&cfg_slot, true, "admin-member-01=");
    viber_bench_repeat_cyrillic(cyrillic_text, 768);
    viber_bench_init_draft_pic(&draft_slot, 20, cyrillic_text, "https://media.example.test/p.jpg");
    viber_bench_init_go(&req, 20, 2, 1);
    viber_bench_run_request(&cfg_slot, &draft_slot, &req, &cap_slot);
    CHECK_EQ_U64(test, cap_slot.kind, CHANNELS_OUTCALL_REQUEST);
    viber_bench_repeat_cyrillic(cyrillic_text, 769);
    viber_bench_init_draft_pic(&draft_slot, 20, cyrillic_text, "https://media.example.test/p.jpg");
    check_request_error(test, 9009);
}

static void t_ascii_text_at_and_over_fallback_limit_7000(ctest_t *test) {
    outcall_go req;
    viber_bench_init_config(&cfg_slot, false, "admin-member-01=");
    memset(cyrillic_text, 'x', 7000);
    cyrillic_text[7000] = '\0';
    viber_bench_init_draft_text(&draft_slot, 20, 1, cyrillic_text);
    viber_bench_init_go(&req, 20, 2, 1);
    viber_bench_run_request(&cfg_slot, &draft_slot, &req, &cap_slot);
    CHECK_EQ_U64(test, cap_slot.kind, CHANNELS_OUTCALL_REQUEST);
    cyrillic_text[7000] = 'y';
    cyrillic_text[7001] = '\0';
    viber_bench_init_draft_text(&draft_slot, 20, 1, cyrillic_text);
    check_request_error(test, 9008);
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

static void t_media_url_at_and_over_limit_2000(ctest_t *test) {
    outcall_go req;
    const char *prefix = "https://media.example.test/";
    size_t pre_len = strlen(prefix);
    viber_bench_init_config(&cfg_slot, true, "admin-member-01=");
    memset(long_url, 'a', sizeof long_url);
    memcpy(long_url, prefix, pre_len);
    long_url[2000] = '\0';
    viber_bench_init_draft_pic(&draft_slot, 20, "ok", long_url);
    viber_bench_init_go(&req, 20, 2, 1);
    viber_bench_run_request(&cfg_slot, &draft_slot, &req, &cap_slot);
    CHECK_EQ_U64(test, cap_slot.kind, CHANNELS_OUTCALL_REQUEST);
    long_url[2000] = 'b';
    long_url[2001] = '\0';
    viber_bench_init_draft_pic(&draft_slot, 20, "ok", long_url);
    check_request_error(test, 9012);
}

static void t_media_rules_refuse_bad_url_format_count_and_size(ctest_t *test) {
    viber_bench_init_config(&cfg_slot, true, "admin-member-01=");
    viber_bench_init_draft_pic(&draft_slot, 20, "ok", "http://media.example.test/p.jpg");
    check_request_error(test, 9013);
    viber_bench_init_draft_pic(&draft_slot, 20, "ok", "https://media.example.test/p.jpg");
    draft_slot.image_count = 2;
    check_request_error(test, 9011);
    viber_bench_init_draft_pic(&draft_slot, 20, "ok", "https://media.example.test/p.png");
    draft_slot.media_format = EDITORIAL_MEDIA_PNG;
    check_request_error(test, 9014);
    viber_bench_init_draft_pic(&draft_slot, 20, "ok", "https://media.example.test/big.jpg");
    draft_slot.image_size_bytes = 1048577;
    check_request_error(test, 9015);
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
    viber_bench_init_config(&cfg_slot, true, "admin-member-01=");
    viber_bench_init_draft_text(&draft_slot, 20, 1, "");
    check_request_error(test, 9007);
    viber_bench_init_draft_text(&draft_slot, 20, 1, "bad");
    draft_slot.text[1] = (char)0xFF;
    check_request_error(test, 9010);
}

CTEST_SUITE("viber_request_limits",
            {"default_and_descriptor_limits_are_pinned", t_default_and_descriptor_limits_are_pinned},
            {"cyrillic_text_at_and_over_descriptor_limit_768", t_cyrillic_text_at_and_over_descriptor_limit_768},
            {"cyrillic_caption_at_and_over_limit_768", t_cyrillic_caption_at_and_over_limit_768},
            {"ascii_text_at_and_over_fallback_limit_7000", t_ascii_text_at_and_over_fallback_limit_7000},
            {"cyrillic_text_count_at_fallback_limit_7000", t_cyrillic_text_count_at_fallback_limit_7000},
            {"media_url_at_and_over_limit_2000", t_media_url_at_and_over_limit_2000},
            {"media_rules_refuse_bad_url_format_count_and_size", t_media_rules_refuse_bad_url_format_count_and_size},
            {"json_escaping_covers_quotes_slash_ctrl_amp_pct_and_cyrillic",
             t_json_escaping_covers_quotes_slash_ctrl_amp_pct_and_cyrillic},
            {"empty_text_and_bad_utf8_are_refused", t_empty_text_and_bad_utf8_are_refused})
