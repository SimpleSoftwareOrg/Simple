#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/telegram/tests/telegram_bench.h"

static unsigned char req_arena[TELEGRAM_REQ_ARENA_BYTES];
static unsigned char req_tail[TELEGRAM_REQ_TAIL_BYTES];
static telegram_req_work req_work;
static telegram_req_out req_out;
static posting_content_view test_content;
static char test_text[TELEGRAM_TEXT_BUF_MAX + 16];

static uint32_t try_build(const posting_content_view *content, const outcall_go *event) {
    ev_head head = {.seq = 1u, .time_us = (int64_t)TG_BENCH_BASE_TIME_S * 1000000};
    telegram_req_call call = {.head = &head, .event = event};
    telegram_req_work_bind(&req_work, req_arena, sizeof req_arena);
    memset(&req_out, 0, sizeof req_out);
    req_out.tail = req_tail;
    req_out.tail_cap = sizeof req_tail;
    return telegram_request_build(content, &call, &req_work, &req_out);
}

static void fill_cyrillic(posting_content_view *content, size_t count) {
    size_t pos = 0;
    for (size_t idx = 0; idx < count; idx++) {
        test_text[pos] = (char)0xD0u;
        test_text[pos + 1u] = (char)0x90u;
        pos += 2u;
    }
    content->text = (core_str_t){test_text, pos};
}

static void fill_emoji(posting_content_view *content, size_t count) {
    size_t pos = 0;
    for (size_t idx = 0; idx < count; idx++) {
        test_text[pos] = (char)0xF0u;
        test_text[pos + 1u] = (char)0x9Fu;
        test_text[pos + 2u] = (char)0x8Eu;
        test_text[pos + 3u] = (char)0xB5u;
        pos += 4u;
    }
    content->text = (core_str_t){test_text, pos};
}

static void t_text_at_4096_ascii_passes_and_4097_refuses(ctest_t *test) {
    outcall_go event = tg_bench_make_go(CHANNELS_OP_SEND, NULL);
    tg_bench_default_content(&test_content, test_text);
    memset(test_text, 'a', 4096);
    test_content.text = (core_str_t){test_text, 4096};
    CHECK_EQ_U64(test, try_build(&test_content, &event), 0);
    test_text[4096] = 'b';
    test_content.text = (core_str_t){test_text, 4097};
    CHECK_EQ_U64(test, try_build(&test_content, &event), 3);
}

static void t_text_at_4096_cyrillic_passes_and_4097_refuses(ctest_t *test) {
    outcall_go event = tg_bench_make_go(CHANNELS_OP_SEND, NULL);
    tg_bench_default_content(&test_content, test_text);
    fill_cyrillic(&test_content, 4096);
    CHECK_EQ_U64(test, test_content.text.len, 8192);
    CHECK_EQ_U64(test, try_build(&test_content, &event), 0);
    test_content.text.len = 8194;
    CHECK_EQ_U64(test, try_build(&test_content, &event), 3);
}

static void t_caption_at_1024_ascii_passes_and_1025_refuses(ctest_t *test) {
    outcall_go event = tg_bench_make_go(CHANNELS_OP_SEND, NULL);
    tg_bench_default_content(&test_content, test_text);
    tg_bench_set_photo(&test_content, tg_fx_photo_url);
    memset(test_text, 'c', 1024);
    test_content.text = (core_str_t){test_text, 1024};
    CHECK_EQ_U64(test, try_build(&test_content, &event), 0);
    test_text[1024] = 'd';
    test_content.text = (core_str_t){test_text, 1025};
    CHECK_EQ_U64(test, try_build(&test_content, &event), 3);
}

static void t_caption_at_1024_cyrillic_passes_and_1025_refuses(ctest_t *test) {
    outcall_go event = tg_bench_make_go(CHANNELS_OP_SEND, NULL);
    tg_bench_default_content(&test_content, test_text);
    tg_bench_set_photo(&test_content, tg_fx_photo_url);
    fill_cyrillic(&test_content, 1024);
    CHECK_EQ_U64(test, test_content.text.len, 2048);
    CHECK_EQ_U64(test, try_build(&test_content, &event), 0);
    fill_cyrillic(&test_content, 1025);
    CHECK_EQ_U64(test, try_build(&test_content, &event), 3);
}

static void t_supplementary_emoji_counts_as_two_utf16_units(ctest_t *test) {
    outcall_go event = tg_bench_make_go(CHANNELS_OP_SEND, NULL);
    size_t units = 0;
    tg_bench_default_content(&test_content, test_text);
    tg_bench_set_photo(&test_content, tg_fx_photo_url);
    fill_emoji(&test_content, 512);
    CHECK(test, telegram_request_count_utf16(test_content.text, &units));
    CHECK_EQ_U64(test, units, 1024);
    CHECK_EQ_U64(test, try_build(&test_content, &event), 0);
    fill_emoji(&test_content, 513);
    CHECK_EQ_U64(test, try_build(&test_content, &event), 3);
}

static void t_empty_text_refused_for_send_and_edit_message(ctest_t *test) {
    outcall_go send_go = tg_bench_make_go(CHANNELS_OP_SEND, NULL);
    outcall_go edit_go = tg_bench_make_go(CHANNELS_OP_EDIT, "42");
    tg_bench_default_content(&test_content, test_text);
    test_content.text.len = 0;
    CHECK_EQ_U64(test, try_build(&test_content, &send_go), 2);
    CHECK_EQ_U64(test, try_build(&test_content, &edit_go), 2);
}

static void t_invalid_utf8_refused_before_call(ctest_t *test) {
    outcall_go event = tg_bench_make_go(CHANNELS_OP_SEND, NULL);
    tg_bench_default_content(&test_content, test_text);
    test_text[0] = (char)0xFFu;
    test_text[1] = (char)0xFEu;
    test_content.text = (core_str_t){test_text, 2};
    CHECK_EQ_U64(test, try_build(&test_content, &event), 2);
}

static void t_non_https_and_invalid_photo_url_refused(ctest_t *test) {
    outcall_go event = tg_bench_make_go(CHANNELS_OP_SEND, NULL);
    tg_bench_default_content(&test_content, test_text);
    tg_bench_set_photo(&test_content, "http://media.example.test/poster.jpg");
    CHECK_EQ_U64(test, try_build(&test_content, &event), 2);
    tg_bench_set_photo(&test_content, "https://media.example.test/has space.jpg");
    CHECK_EQ_U64(test, try_build(&test_content, &event), 2);
    tg_bench_set_photo(&test_content, "HTTPS://media.example.test/poster.jpg");
    CHECK_EQ_U64(test, try_build(&test_content, &event), 2);
}

static void t_check_token_refresh_and_publish_step_refused_as_not_supported(ctest_t *test) {
    outcall_go check_go = tg_bench_make_go(CHANNELS_OP_CHECK, "42");
    outcall_go token_go = tg_bench_make_go(CHANNELS_OP_TOKEN_REFRESH, NULL);
    outcall_go step_go = tg_bench_make_go(CHANNELS_OP_PUBLISH_STEP, "42");
    outcall_go none_go = tg_bench_make_go(CHANNELS_OP_NONE, NULL);
    tg_bench_default_content(&test_content, test_text);
    CHECK_EQ_U64(test, try_build(&test_content, &check_go), 1);
    CHECK_EQ_U64(test, try_build(&test_content, &token_go), 1);
    CHECK_EQ_U64(test, try_build(&test_content, &step_go), 1);
    CHECK_EQ_U64(test, try_build(&test_content, &none_go), 1);
}

static void t_wrong_service_and_wrong_step_refused(ctest_t *test) {
    outcall_go event = tg_bench_make_go(CHANNELS_OP_SEND, NULL);
    channels_call_arg arg;
    tg_bench_default_content(&test_content, test_text);
    event.service = 2u;
    CHECK_EQ_U64(test, try_build(&test_content, &event), 4);
    event = tg_bench_make_go(CHANNELS_OP_SEND, NULL);
    memcpy(&arg, event.arg, sizeof arg);
    arg.step = CHANNELS_STEP_CONTAINER;
    memcpy(event.arg, &arg, sizeof arg);
    CHECK_EQ_U64(test, try_build(&test_content, &event), 1);
}

static void t_bad_chat_id_and_mismatched_ref_refused(ctest_t *test) {
    outcall_go edit_go = tg_bench_make_go(CHANNELS_OP_EDIT, "-1001112223334:42");
    outcall_go bad_msg = tg_bench_make_go(CHANNELS_OP_DELETE, "0");
    tg_bench_default_content(&test_content, test_text);
    CHECK_EQ_U64(test, try_build(&test_content, &edit_go), 4);
    CHECK_EQ_U64(test, try_build(&test_content, &bad_msg), 4);
    tg_bench_set_chat(&test_content, "x");
    CHECK_EQ_U64(test, try_build(&test_content, &edit_go), 4);
}

static void t_escaped_body_over_16384_bytes_refused(ctest_t *test) {
    outcall_go event = tg_bench_make_go(CHANNELS_OP_SEND, NULL);
    tg_bench_default_content(&test_content, test_text);
    memset(test_text, 0x01, 3000);
    test_content.text = (core_str_t){test_text, 3000};
    CHECK_EQ_U64(test, try_build(&test_content, &event), 3);
}

static void t_unapproved_text_refused_for_send_and_edit_but_not_delete(ctest_t *test) {
    outcall_go send_go = tg_bench_make_go(CHANNELS_OP_SEND, NULL);
    outcall_go edit_go = tg_bench_make_go(CHANNELS_OP_EDIT, "42");
    outcall_go del_go = tg_bench_make_go(CHANNELS_OP_DELETE, "42");
    tg_bench_default_content(&test_content, test_text);
    test_content.approved = 0u;
    test_content.approved_edit = 0u;
    CHECK_EQ_U64(test, try_build(&test_content, &send_go), 2);
    CHECK_EQ_U64(test, try_build(&test_content, &edit_go), 2);
    CHECK_EQ_U64(test, try_build(&test_content, &del_go), 0);
}

static void t_two_pictures_are_refused_for_a_send_only(ctest_t *test) {
    outcall_go send_go = tg_bench_make_go(CHANNELS_OP_SEND, NULL);
    outcall_go edit_go = tg_bench_make_go(CHANNELS_OP_EDIT, "42");
    tg_bench_default_content(&test_content, test_text);
    tg_bench_set_photo(&test_content, tg_fx_photo_url);
    CHECK_EQ_U64(test, try_build(&test_content, &send_go), 0);
    test_content.image_count = 2u;
    CHECK_EQ_U64(test, try_build(&test_content, &send_go), 3);
    CHECK_EQ_U64(test, try_build(&test_content, &edit_go), 0);
    memset(test_text, 'a', 1025);
    test_content.text = (core_str_t){test_text, 1025};
    CHECK_EQ_U64(test, try_build(&test_content, &edit_go), 0);
    test_content.live_picture = 1u;
    CHECK_EQ_U64(test, try_build(&test_content, &edit_go), 3);
}

CTEST_SUITE("telegram_request_limit",
            {"text_at_4096_ascii_passes_and_4097_refuses", t_text_at_4096_ascii_passes_and_4097_refuses},
            {"text_at_4096_cyrillic_passes_and_4097_refuses", t_text_at_4096_cyrillic_passes_and_4097_refuses},
            {"caption_at_1024_ascii_passes_and_1025_refuses", t_caption_at_1024_ascii_passes_and_1025_refuses},
            {"caption_at_1024_cyrillic_passes_and_1025_refuses", t_caption_at_1024_cyrillic_passes_and_1025_refuses},
            {"supplementary_emoji_counts_as_two_utf16_units", t_supplementary_emoji_counts_as_two_utf16_units},
            {"empty_text_refused_for_send_and_edit_message", t_empty_text_refused_for_send_and_edit_message},
            {"invalid_utf8_refused_before_call", t_invalid_utf8_refused_before_call},
            {"non_https_and_invalid_photo_url_refused", t_non_https_and_invalid_photo_url_refused},
            {"check_token_refresh_and_publish_step_refused_as_not_supported",
             t_check_token_refresh_and_publish_step_refused_as_not_supported},
            {"wrong_service_and_wrong_step_refused", t_wrong_service_and_wrong_step_refused},
            {"bad_chat_id_and_mismatched_ref_refused", t_bad_chat_id_and_mismatched_ref_refused},
            {"escaped_body_over_16384_bytes_refused", t_escaped_body_over_16384_bytes_refused},
            {"two_pictures_are_refused_for_a_send_only", t_two_pictures_are_refused_for_a_send_only},
            {"unapproved_text_refused_for_send_and_edit_but_not_delete",
             t_unapproved_text_refused_for_send_and_edit_but_not_delete})
