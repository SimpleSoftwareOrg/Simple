#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/telegram/tests/telegram_bench.h"

static unsigned char req_arena[TELEGRAM_REQ_ARENA_BYTES];
static unsigned char req_tail[TELEGRAM_REQ_TAIL_BYTES];
static char path_room[CRED_PATH_MAX];
static char body_room[CRED_BODY_MAX];
static telegram_req_work req_work;
static telegram_req_out req_out;
static posting_content_view test_content;
static char test_text[EDITORIAL_TEXT_MAX];

typedef struct built_req {
    tg_req_parts parts;
    core_str_t path;
    core_str_t body;
} built_req;

static bool build_and_fill(const posting_content_view *content, const outcall_go *event, built_req *res) {
    ev_head head = {.seq = 7u, .time_us = (int64_t)TG_BENCH_BASE_TIME_S * 1000000};
    telegram_req_call call = {.head = &head, .event = event};
    tg_fill_cfg path_cfg = {CRED_PATH_MAX, sizeof path_room, tg_fx_fake_token, path_room};
    tg_fill_cfg body_cfg = {CRED_BODY_MAX, sizeof body_room, tg_fx_fake_token, body_room};
    telegram_req_work_bind(&req_work, req_arena, sizeof req_arena);
    memset(&req_out, 0, sizeof req_out);
    req_out.tail = req_tail;
    req_out.tail_cap = sizeof req_tail;
    if (telegram_request_build(content, &call, &req_work, &req_out) != CHANNELS_REFUSE_NONE) return false;
    if (!tg_bench_parts_of(&req_out.fixed, req_out.tail, req_out.tail_bytes, &res->parts)) return false;
    if (tg_bench_fill(res->parts.path, &path_cfg, &res->path) != CRED_OK) return false;
    return tg_bench_fill(res->parts.body, &body_cfg, &res->body) == CRED_OK;
}

static void t_send_message_builds_plain_text_post_request(ctest_t *test) {
    outcall_go event = tg_bench_make_go(CHANNELS_OP_SEND, NULL);
    built_req res;
    tg_bench_default_content(&test_content, test_text);
    CHECK(test, build_and_fill(&test_content, &event, &res));
    CHECK(test, tg_bench_str_is(res.parts.method, "POST"));
    CHECK(test, tg_bench_str_is(res.parts.host, "api.telegram.org"));
    CHECK(test, tg_bench_str_is(res.parts.content_type, "application/json"));
    CHECK(test, tg_bench_str_is(res.path, "/bot900000001:FAKE_BOT_TOKEN_FOR_TESTS_ONLY_XYZ/sendMessage"));
    CHECK(test, tg_bench_str_is(res.body, "{\"chat_id\":\"-1009998887776\",\"text\":\"Evening concert at 20:00\"}"));
    CHECK(test, !tg_bench_contains(res.body.ptr, res.body.len, "parse_mode"));
    CHECK_EQ_U64(test, req_out.fixed.to_blob, 0);
}

static void t_send_photo_with_caption_builds_photo_post_request(ctest_t *test) {
    outcall_go event = tg_bench_make_go(CHANNELS_OP_SEND, NULL);
    built_req res;
    tg_bench_default_content(&test_content, test_text);
    tg_bench_set_photo(&test_content, tg_fx_photo_url);
    CHECK(test, build_and_fill(&test_content, &event, &res));
    CHECK(test, tg_bench_str_is(res.path, "/bot900000001:FAKE_BOT_TOKEN_FOR_TESTS_ONLY_XYZ/sendPhoto"));
    CHECK(test, tg_bench_str_is(
                    res.body,
                    "{\"chat_id\":\"-1009998887776\","
                    "\"photo\":\"https://media.example.test/posters/event-one.jpg\","
                    "\"caption\":\"Evening concert at 20:00\"}"));
    CHECK(test, !tg_bench_contains(res.body.ptr, res.body.len, "parse_mode"));
}

static void t_send_photo_without_caption_omits_caption_field(ctest_t *test) {
    outcall_go event = tg_bench_make_go(CHANNELS_OP_SEND, NULL);
    built_req res;
    tg_bench_default_content(&test_content, test_text);
    tg_bench_set_photo(&test_content, tg_fx_photo_url);
    test_content.text = (core_str_t){test_text, 0};
    CHECK(test, build_and_fill(&test_content, &event, &res));
    CHECK(test, tg_bench_str_is(res.path, "/bot900000001:FAKE_BOT_TOKEN_FOR_TESTS_ONLY_XYZ/sendPhoto"));
    CHECK(test, tg_bench_str_is(
                    res.body,
                    "{\"chat_id\":\"-1009998887776\","
                    "\"photo\":\"https://media.example.test/posters/event-one.jpg\"}"));
}

static void t_edit_text_builds_request_with_message_id(ctest_t *test) {
    outcall_go event = tg_bench_make_go(CHANNELS_OP_EDIT, "42");
    built_req res;
    tg_bench_default_content(&test_content, test_text);
    CHECK(test, build_and_fill(&test_content, &event, &res));
    CHECK(test, tg_bench_str_is(res.path, "/bot900000001:FAKE_BOT_TOKEN_FOR_TESTS_ONLY_XYZ/editMessageText"));
    CHECK(test, tg_bench_str_is(
                    res.body,
                    "{\"chat_id\":\"-1009998887776\",\"message_id\":42,\"text\":\"Evening concert at 20:00\"}"));
    CHECK(test, !tg_bench_contains(res.body.ptr, res.body.len, "parse_mode"));
}

static void t_edit_caption_builds_request_with_message_id(ctest_t *test) {
    outcall_go event = tg_bench_make_go(CHANNELS_OP_EDIT, "43");
    built_req res;
    tg_bench_default_content(&test_content, test_text);
    tg_bench_set_photo(&test_content, tg_fx_photo_url);
    test_content.live_picture = 1u;
    CHECK(test, build_and_fill(&test_content, &event, &res));
    CHECK(test, tg_bench_str_is(res.path, "/bot900000001:FAKE_BOT_TOKEN_FOR_TESTS_ONLY_XYZ/editMessageCaption"));
    CHECK(test, tg_bench_str_is(
                    res.body,
                    "{\"chat_id\":\"-1009998887776\",\"message_id\":43,\"caption\":\"Evening concert at 20:00\"}"));
}

static void t_edit_carries_no_picture(ctest_t *test) {
    outcall_go event = tg_bench_make_go(CHANNELS_OP_EDIT, "43");
    built_req res;
    tg_bench_default_content(&test_content, test_text);
    tg_bench_set_photo(&test_content, tg_fx_photo_url);
    test_content.live_picture = 1u;
    CHECK(test, build_and_fill(&test_content, &event, &res));
    CHECK(test, !tg_bench_contains(res.body.ptr, res.body.len, "media.example.test"));
    CHECK(test, !tg_bench_contains(res.path.ptr, res.path.len, "media.example.test"));
}

static void t_delete_builds_request_with_message_id(ctest_t *test) {
    outcall_go event = tg_bench_make_go(CHANNELS_OP_DELETE, "-1009998887776:42");
    built_req res;
    tg_bench_default_content(&test_content, test_text);
    CHECK(test, build_and_fill(&test_content, &event, &res));
    CHECK(test, tg_bench_str_is(res.path, "/bot900000001:FAKE_BOT_TOKEN_FOR_TESTS_ONLY_XYZ/deleteMessage"));
    CHECK(test, tg_bench_str_is(res.body, "{\"chat_id\":\"-1009998887776\",\"message_id\":42}"));
}

static void t_json_escaping_handles_quotes_backslashes_controls_and_cyrillic(ctest_t *test) {
    const char tricky[] = "A \"q\" \\ \n\t\x01 \xD0\x9A\xD0\xBE\xD0\xBD\xD1\x86\xD0\xB5\xD1\x80\xD1\x82";
    outcall_go event = tg_bench_make_go(CHANNELS_OP_SEND, NULL);
    built_req res;
    tg_bench_default_content(&test_content, test_text);
    tg_bench_set_chat(&test_content, tg_fx_chat_user);
    memcpy(test_text, tricky, sizeof tricky - 1u);
    test_content.text = (core_str_t){test_text, sizeof tricky - 1u};
    CHECK(test, build_and_fill(&test_content, &event, &res));
    CHECK(test, tg_bench_str_is(
                    res.body,
                    "{\"chat_id\":\"@example_venue_chan\","
                    "\"text\":\"A \\\"q\\\" \\\\ \\u000a\\u0009\\u0001 "
                    "\xD0\x9A\xD0\xBE\xD0\xBD\xD1\x86\xD0\xB5\xD1\x80\xD1\x82\"}"));
}

static void t_edit_accepts_combined_chat_and_message_ref(ctest_t *test) {
    outcall_go event = tg_bench_make_go(CHANNELS_OP_EDIT, "-1009998887776:987");
    built_req res;
    tg_bench_default_content(&test_content, test_text);
    CHECK(test, build_and_fill(&test_content, &event, &res));
    CHECK(test, tg_bench_contains(res.body.ptr, res.body.len, "\"message_id\":987"));
}

CTEST_SUITE("telegram_request_build",
            {"send_message_builds_plain_text_post_request", t_send_message_builds_plain_text_post_request},
            {"send_photo_with_caption_builds_photo_post_request", t_send_photo_with_caption_builds_photo_post_request},
            {"send_photo_without_caption_omits_caption_field", t_send_photo_without_caption_omits_caption_field},
            {"edit_text_builds_request_with_message_id", t_edit_text_builds_request_with_message_id},
            {"edit_caption_builds_request_with_message_id", t_edit_caption_builds_request_with_message_id},
            {"edit_carries_no_picture", t_edit_carries_no_picture},
            {"delete_builds_request_with_message_id", t_delete_builds_request_with_message_id},
            {"json_escaping_handles_quotes_backslashes_controls_and_cyrillic",
             t_json_escaping_handles_quotes_backslashes_controls_and_cyrillic},
            {"edit_accepts_combined_chat_and_message_ref", t_edit_accepts_combined_chat_and_message_ref})
