#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/facebook/tests/facebook_bench.h"

static facebook_request_work req_work;
static char cyrillic_buf[130000];

static facebook_request_input send_input(void) {
    facebook_request_input input;
    memset(&input, 0, sizeof input);
    input.service = 4;
    input.operation = 1;
    input.page_id = core_str_from_cstr(FX_PAGE_ID);
    return input;
}

static void t_cyrillic_char_limit_is_63206(ctest_t *test) {
    size_t count = 0;
    bench_fill_cyrillic(cyrillic_buf, 63207);
    CHECK(test, facebook_count_utf8_chars((core_str_t){cyrillic_buf, 63206 * 2}, &count));
    CHECK_EQ_U64(test, count, 63206);
    CHECK(test, facebook_count_utf8_chars((core_str_t){cyrillic_buf, 63207 * 2}, &count));
    CHECK_EQ_U64(test, count, 63207);
}

static void t_cyrillic_v1_byte_limit_is_8192_bytes(ctest_t *test) {
    editorial_channel_desc desc = bench_facebook_desc();
    bench_fill_cyrillic(cyrillic_buf, 4097);
    CHECK_EQ_U64(test, facebook_request_check_text((core_str_t){cyrillic_buf, 4096 * 2}, &desc, false),
                 FACEBOOK_BUILD_OK);
    CHECK_EQ_U64(test, facebook_request_check_text((core_str_t){cyrillic_buf, 4097 * 2}, &desc, false),
                 FACEBOOK_BUILD_TEXT_TOO_LONG);
    CHECK_EQ_U64(test, facebook_request_check_text((core_str_t){cyrillic_buf, 4096 * 2}, &desc, true),
                 FACEBOOK_BUILD_OK);
    CHECK_EQ_U64(test, facebook_request_check_text((core_str_t){cyrillic_buf, 4097 * 2}, &desc, true),
                 FACEBOOK_BUILD_TEXT_TOO_LONG);
}

static void t_cyrillic_feed_body_limit_is_16384_bytes(ctest_t *test) {
    facebook_request_input input = send_input();
    editorial_channel_desc desc = bench_facebook_desc();
    static facebook_request_result built;
    bench_fill_cyrillic(cyrillic_buf, 2730);
    input.message = (core_str_t){cyrillic_buf, 2729 * 2};
    CHECK(test, facebook_request_build(&input, &desc, &req_work, &built));
    CHECK_EQ_U64(test, built.body_tpl.len - 4, 16382);
    input.message = (core_str_t){cyrillic_buf, 2730 * 2};
    CHECK(test, !facebook_request_build(&input, &desc, &req_work, &built));
    CHECK_EQ_U64(test, built.reason, FACEBOOK_BUILD_BODY_TOO_LONG);
    CHECK_EQ_U64(test, built.refusal.outcome, OUTCALL_OUTCOME_REFUSED);
}

static void t_cyrillic_photo_body_limit_accounts_for_url_field(ctest_t *test) {
    facebook_request_input input = send_input();
    editorial_channel_desc desc = bench_facebook_desc();
    static facebook_request_result built;
    bench_fill_cyrillic(cyrillic_buf, 2725);
    input.is_photo = true;
    input.image_url = core_str_from_cstr(FX_IMAGE_URL);
    input.message = (core_str_t){cyrillic_buf, 2721 * 2};
    CHECK(test, facebook_request_build(&input, &desc, &req_work, &built));
    CHECK_EQ_U64(test, built.body_tpl.len - 4, 16382);
    input.message = (core_str_t){cyrillic_buf, 2722 * 2};
    CHECK(test, !facebook_request_build(&input, &desc, &req_work, &built));
    CHECK_EQ_U64(test, built.reason, FACEBOOK_BUILD_BODY_TOO_LONG);
}

static void t_invalid_utf8_and_empty_text_are_refused(ctest_t *test) {
    facebook_request_input input = send_input();
    facebook_request_result built;
    static const char bad_utf8[] = "ok\xFF";
    input.message = (core_str_t){"", 0};
    CHECK(test, !facebook_request_build(&input, NULL, &req_work, &built));
    CHECK_EQ_U64(test, built.reason, FACEBOOK_BUILD_EMPTY_TEXT);
    input.message = (core_str_t){bad_utf8, 3};
    CHECK(test, !facebook_request_build(&input, NULL, &req_work, &built));
    CHECK_EQ_U64(test, built.reason, FACEBOOK_BUILD_BAD_UTF8);
}

static void t_schedule_window_pins_600_to_2592000(ctest_t *test) {
    facebook_request_input input = send_input();
    editorial_channel_desc desc = bench_facebook_desc();
    facebook_request_result built;
    input.message = core_str_from_cstr("Event");
    input.schedule_ahead_s = 599;
    CHECK(test, !facebook_request_build(&input, &desc, &req_work, &built));
    CHECK_EQ_U64(test, built.reason, FACEBOOK_BUILD_BAD_SCHEDULE);
    input.schedule_ahead_s = 600;
    CHECK(test, facebook_request_build(&input, &desc, &req_work, &built));
    input.schedule_ahead_s = 2592000;
    CHECK(test, facebook_request_build(&input, &desc, &req_work, &built));
    input.schedule_ahead_s = 2592001;
    CHECK(test, !facebook_request_build(&input, &desc, &req_work, &built));
    CHECK_EQ_U64(test, built.reason, FACEBOOK_BUILD_BAD_SCHEDULE);
}

static void t_bad_urls_page_ids_and_post_ids_are_refused(ctest_t *test) {
    facebook_request_input input = send_input();
    facebook_request_result built;
    input.message = core_str_from_cstr("Event");
    input.link = core_str_from_cstr("http://venue.example.test/event");
    CHECK(test, !facebook_request_build(&input, NULL, &req_work, &built));
    CHECK_EQ_U64(test, built.reason, FACEBOOK_BUILD_BAD_URL);
    input.link = (core_str_t){"", 0};
    input.page_id = core_str_from_cstr("100/../../evil");
    CHECK(test, !facebook_request_build(&input, NULL, &req_work, &built));
    CHECK_EQ_U64(test, built.reason, FACEBOOK_BUILD_BAD_PAGE_ID);
    input.operation = 3;
    input.post_id = core_str_from_cstr("100_200/extra");
    CHECK(test, !facebook_request_build(&input, NULL, &req_work, &built));
    CHECK_EQ_U64(test, built.reason, FACEBOOK_BUILD_BAD_POST_ID);
}

static void t_descriptor_tighter_char_limit_is_enforced(ctest_t *test) {
    editorial_channel_desc desc = bench_facebook_desc();
    desc.text_max_chars = 5;
    bench_fill_cyrillic(cyrillic_buf, 6);
    CHECK_EQ_U64(test, facebook_request_check_text((core_str_t){cyrillic_buf, 10}, &desc, false), FACEBOOK_BUILD_OK);
    CHECK_EQ_U64(test, facebook_request_check_text((core_str_t){cyrillic_buf, 12}, &desc, false),
                 FACEBOOK_BUILD_TEXT_TOO_LONG);
    CHECK(test, strlen(facebook_build_reason_text(FACEBOOK_BUILD_TEXT_TOO_LONG)) > 0);
}

CTEST_SUITE("facebook_limits",
            {"cyrillic_char_limit_is_63206", t_cyrillic_char_limit_is_63206},
            {"cyrillic_v1_byte_limit_is_8192_bytes", t_cyrillic_v1_byte_limit_is_8192_bytes},
            {"cyrillic_feed_body_limit_is_16384_bytes", t_cyrillic_feed_body_limit_is_16384_bytes},
            {"cyrillic_photo_body_limit_accounts_for_url_field", t_cyrillic_photo_body_limit_accounts_for_url_field},
            {"invalid_utf8_and_empty_text_are_refused", t_invalid_utf8_and_empty_text_are_refused},
            {"schedule_window_pins_600_to_2592000", t_schedule_window_pins_600_to_2592000},
            {"bad_urls_page_ids_and_post_ids_are_refused", t_bad_urls_page_ids_and_post_ids_are_refused},
            {"descriptor_tighter_char_limit_is_enforced", t_descriptor_tighter_char_limit_is_enforced})
