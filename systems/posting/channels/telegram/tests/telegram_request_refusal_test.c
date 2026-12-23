#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/telegram/tests/telegram_bench.h"

static unsigned char telegram_refusal_arena[TELEGRAM_REQ_ARENA_BYTES];
static unsigned char telegram_refusal_tail[TELEGRAM_REQ_TAIL_BYTES];
static telegram_req_work telegram_refusal_work;
static telegram_req_out telegram_refusal_out;
static posting_content_view telegram_refusal_content;
static char telegram_refusal_text[TELEGRAM_TEXT_BUF_MAX + 16];

static bool telegram_refusal_bytes_are_guard(const unsigned char *bytes, size_t count) {
    for (size_t index = 0; index < count; index++) {
        if (bytes[index] != (unsigned char)0xA5u) return false;
    }
    return true;
}

static telegram_req_call telegram_refusal_prepare(const outcall_go *event, ev_head *head) {
    telegram_req_call call = {.head = head, .event = event};
    head->seq = 7u;
    head->time_us = (int64_t)TG_BENCH_BASE_TIME_S * 1000000;
    memset(telegram_refusal_arena, 0xA5, sizeof telegram_refusal_arena);
    memset(telegram_refusal_tail, 0xA5, sizeof telegram_refusal_tail);
    telegram_req_work_bind(&telegram_refusal_work, telegram_refusal_arena, sizeof telegram_refusal_arena);
    memset(&telegram_refusal_out, 0, sizeof telegram_refusal_out);
    telegram_refusal_out.tail = telegram_refusal_tail;
    telegram_refusal_out.tail_cap = sizeof telegram_refusal_tail;
    return call;
}

static uint32_t telegram_refusal_try(const posting_content_view *content, const outcall_go *event) {
    ev_head head;
    telegram_req_call call = telegram_refusal_prepare(event, &head);
    return telegram_request_build(content, &call, &telegram_refusal_work, &telegram_refusal_out);
}

static void telegram_refusal_expect(ctest_t *test, const posting_content_view *content,
                                    const outcall_go *event, uint64_t expected) {
    uint32_t code = telegram_refusal_try(content, event);
    CHECK_EQ_U64(test, code, expected);
    CHECK_EQ_U64(test, telegram_refusal_out.tail_bytes, 0);
    CHECK(test, telegram_refusal_bytes_are_guard(telegram_refusal_tail, sizeof telegram_refusal_tail));
}

static void telegram_refusal_default_content(posting_content_view *content) {
    tg_bench_default_content(content, telegram_refusal_text);
}

static void t_telegram_refusal_request_build_null_built(ctest_t *test) {
    outcall_go event = tg_bench_make_go(CHANNELS_OP_SEND, NULL);
    ev_head head;
    telegram_req_call call;
    uint32_t code;
    telegram_refusal_default_content(&telegram_refusal_content);
    call = telegram_refusal_prepare(&event, &head);
    code = telegram_request_build(&telegram_refusal_content, &call, &telegram_refusal_work, NULL);
    CHECK_EQ_U64(test, code, 3);
    CHECK(test, telegram_refusal_bytes_are_guard(telegram_refusal_arena, sizeof telegram_refusal_arena));
}

static void t_telegram_refusal_request_build_null_arguments(ctest_t *test) {
    outcall_go event = tg_bench_make_go(CHANNELS_OP_SEND, NULL);
    ev_head head;
    telegram_req_call call;
    uint32_t code;
    telegram_refusal_default_content(&telegram_refusal_content);
    call = telegram_refusal_prepare(&event, &head);
    code = telegram_request_build(&telegram_refusal_content, NULL, &telegram_refusal_work, &telegram_refusal_out);
    CHECK_EQ_U64(test, code, 3);
    call.head = NULL;
    code = telegram_request_build(&telegram_refusal_content, &call, &telegram_refusal_work, &telegram_refusal_out);
    CHECK_EQ_U64(test, code, 3);
    call = telegram_refusal_prepare(&event, &head);
    call.event = NULL;
    code = telegram_request_build(&telegram_refusal_content, &call, &telegram_refusal_work, &telegram_refusal_out);
    CHECK_EQ_U64(test, code, 3);
    call = telegram_refusal_prepare(&event, &head);
    code = telegram_request_build(&telegram_refusal_content, &call, NULL, &telegram_refusal_out);
    CHECK_EQ_U64(test, code, 3);
    CHECK(test, telegram_refusal_bytes_are_guard(telegram_refusal_tail, sizeof telegram_refusal_tail));
}

static void t_telegram_refusal_request_build_unbound_work(ctest_t *test) {
    outcall_go event = tg_bench_make_go(CHANNELS_OP_SEND, NULL);
    ev_head head;
    telegram_req_call call;
    telegram_req_work unbound;
    uint32_t code;
    telegram_refusal_default_content(&telegram_refusal_content);
    call = telegram_refusal_prepare(&event, &head);
    memset(&unbound, 0, sizeof unbound);
    code = telegram_request_build(&telegram_refusal_content, &call, &unbound, &telegram_refusal_out);
    CHECK_EQ_U64(test, code, 3);
    telegram_req_work_bind(&unbound, telegram_refusal_arena, TELEGRAM_REQ_ARENA_BYTES - 1u);
    code = telegram_request_build(&telegram_refusal_content, &call, &unbound, &telegram_refusal_out);
    CHECK_EQ_U64(test, code, 3);
    CHECK(test, telegram_refusal_bytes_are_guard(telegram_refusal_tail, sizeof telegram_refusal_tail));
}

static void t_telegram_refusal_request_build_null_content(ctest_t *test) {
    outcall_go event = tg_bench_make_go(CHANNELS_OP_SEND, NULL);
    ev_head head;
    telegram_req_call call;
    uint32_t code;
    call = telegram_refusal_prepare(&event, &head);
    code = telegram_request_build(NULL, &call, &telegram_refusal_work, &telegram_refusal_out);
    CHECK_EQ_U64(test, code, 2);
    CHECK_EQ_U64(test, telegram_refusal_out.tail_bytes, 0);
    CHECK(test, telegram_refusal_bytes_are_guard(telegram_refusal_tail, sizeof telegram_refusal_tail));
}

static void t_telegram_refusal_request_build_content_mismatch(ctest_t *test) {
    outcall_go event = tg_bench_make_go(CHANNELS_OP_SEND, NULL);
    telegram_refusal_default_content(&telegram_refusal_content);
    telegram_refusal_content.revision = 2u;
    telegram_refusal_expect(test, &telegram_refusal_content, &event, 2);
    telegram_refusal_default_content(&telegram_refusal_content);
    telegram_refusal_content.pub_id[0] = 0x99u;
    telegram_refusal_expect(test, &telegram_refusal_content, &event, 2);
    telegram_refusal_default_content(&telegram_refusal_content);
    telegram_refusal_content.channel = CHANNELS_SLOT_BROADCAST;
    telegram_refusal_expect(test, &telegram_refusal_content, &event, 2);
}

static void t_telegram_refusal_request_build_missing_remote_id(ctest_t *test) {
    outcall_go edit_event = tg_bench_make_go(CHANNELS_OP_EDIT, NULL);
    outcall_go delete_event = tg_bench_make_go(CHANNELS_OP_DELETE, NULL);
    telegram_refusal_default_content(&telegram_refusal_content);
    telegram_refusal_content.has_remote_id = 0u;
    telegram_refusal_expect(test, &telegram_refusal_content, &edit_event, 4);
    telegram_refusal_expect(test, &telegram_refusal_content, &delete_event, 4);
}

static void t_telegram_refusal_request_build_bad_photo_fields(ctest_t *test) {
    outcall_go event = tg_bench_make_go(CHANNELS_OP_SEND, NULL);
    telegram_refusal_default_content(&telegram_refusal_content);
    telegram_refusal_content.image_count = 1u;
    telegram_refusal_content.images[0].has_url = 0u;
    telegram_refusal_expect(test, &telegram_refusal_content, &event, 2);
    telegram_refusal_default_content(&telegram_refusal_content);
    telegram_refusal_content.image_count = 1u;
    telegram_refusal_content.images[0].has_url = 1u;
    telegram_refusal_content.images[0].url_len = 0u;
    telegram_refusal_expect(test, &telegram_refusal_content, &event, 2);
    telegram_refusal_default_content(&telegram_refusal_content);
    telegram_refusal_content.image_count = 1u;
    telegram_refusal_content.images[0].has_url = 1u;
    telegram_refusal_content.images[0].url_len = 513u;
    telegram_refusal_expect(test, &telegram_refusal_content, &event, 2);
}

static void t_telegram_refusal_request_build_descriptor_limit(ctest_t *test) {
    outcall_go event = tg_bench_make_go(CHANNELS_OP_SEND, NULL);
    telegram_refusal_default_content(&telegram_refusal_content);
    telegram_refusal_content.has_desc = 1u;
    telegram_refusal_content.desc.text_max_chars = 5u;
    telegram_refusal_expect(test, &telegram_refusal_content, &event, 3);
    telegram_refusal_default_content(&telegram_refusal_content);
    tg_bench_set_photo(&telegram_refusal_content, tg_fx_photo_url);
    telegram_refusal_content.has_desc = 1u;
    telegram_refusal_content.desc.caption_max_chars = 3u;
    telegram_refusal_expect(test, &telegram_refusal_content, &event, 3);
}

static void t_telegram_refusal_request_build_tail_capacity(ctest_t *test) {
    outcall_go event = tg_bench_make_go(CHANNELS_OP_SEND, NULL);
    ev_head head;
    telegram_req_call call;
    uint32_t code;
    telegram_refusal_default_content(&telegram_refusal_content);
    call = telegram_refusal_prepare(&event, &head);
    telegram_refusal_out.tail = NULL;
    code = telegram_request_build(&telegram_refusal_content, &call, &telegram_refusal_work, &telegram_refusal_out);
    CHECK_EQ_U64(test, code, 3);
    call = telegram_refusal_prepare(&event, &head);
    telegram_refusal_out.tail_cap = 10u;
    code = telegram_request_build(&telegram_refusal_content, &call, &telegram_refusal_work, &telegram_refusal_out);
    CHECK_EQ_U64(test, code, 3);
    CHECK_EQ_U64(test, telegram_refusal_out.tail_bytes, 0);
    CHECK(test, telegram_refusal_bytes_are_guard(telegram_refusal_tail, sizeof telegram_refusal_tail));
}

static void t_telegram_refusal_chat_id_numeric_refusals(ctest_t *test) {
    CHECK(test, !telegram_request_chat_id_valid((core_str_t){NULL, 0}));
    CHECK(test, !telegram_request_chat_id_valid(core_str_from_cstr("")));
    CHECK(test, !telegram_request_chat_id_valid(core_str_from_cstr("-")));
    CHECK(test, !telegram_request_chat_id_valid(core_str_from_cstr("0")));
    CHECK(test, !telegram_request_chat_id_valid(core_str_from_cstr("12a")));
    CHECK(test, !telegram_request_chat_id_valid(core_str_from_cstr("123456789012345678901")));
    CHECK(test, !telegram_request_chat_id_valid(core_str_from_cstr("18446744073709551616")));
    CHECK(test, telegram_request_chat_id_valid(core_str_from_cstr("-1009998887776")));
}

static void t_telegram_refusal_chat_id_username_refusals(ctest_t *test) {
    CHECK(test, !telegram_request_chat_id_valid(core_str_from_cstr("@")));
    CHECK(test, !telegram_request_chat_id_valid(core_str_from_cstr("@bad-name")));
    CHECK(test, telegram_request_chat_id_valid(core_str_from_cstr("@example_venue_chan")));
}

static void t_telegram_refusal_chat_id_username_32_accepted(ctest_t *test) {
    static const char username32[] = "@aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
    static const char username31[] = "@aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
    outcall_go event = tg_bench_make_go(CHANNELS_OP_SEND, NULL);
    CHECK(test, telegram_request_chat_id_valid(core_str_from_cstr(username32)));
    CHECK(test, telegram_request_chat_id_valid(core_str_from_cstr(username31)));
    telegram_refusal_default_content(&telegram_refusal_content);
    tg_bench_set_chat(&telegram_refusal_content, username32);
    CHECK_EQ_U64(test, telegram_refusal_try(&telegram_refusal_content, &event), 0);
}

static void t_telegram_refusal_chat_id_username_33_refused(ctest_t *test) {
    static const char username33[] = "@aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
    outcall_go event = tg_bench_make_go(CHANNELS_OP_SEND, NULL);
    CHECK(test, !telegram_request_chat_id_valid(core_str_from_cstr(username33)));
    telegram_refusal_default_content(&telegram_refusal_content);
    tg_bench_set_chat(&telegram_refusal_content, username33);
    telegram_refusal_expect(test, &telegram_refusal_content, &event, 4);
}

static void t_telegram_refusal_chat_id_int64_max_accepted(ctest_t *test) {
    static const char max_text[] = "9223372036854775807";
    outcall_go event = tg_bench_make_go(CHANNELS_OP_SEND, NULL);
    CHECK(test, telegram_request_chat_id_valid(core_str_from_cstr(max_text)));
    telegram_refusal_default_content(&telegram_refusal_content);
    tg_bench_set_chat(&telegram_refusal_content, max_text);
    CHECK_EQ_U64(test, telegram_refusal_try(&telegram_refusal_content, &event), 0);
}

static void t_telegram_refusal_chat_id_int64_max_plus_one_refused(ctest_t *test) {
    static const char over_text[] = "9223372036854775808";
    outcall_go event = tg_bench_make_go(CHANNELS_OP_SEND, NULL);
    CHECK(test, !telegram_request_chat_id_valid(core_str_from_cstr(over_text)));
    telegram_refusal_default_content(&telegram_refusal_content);
    tg_bench_set_chat(&telegram_refusal_content, over_text);
    telegram_refusal_expect(test, &telegram_refusal_content, &event, 4);
}

static void t_telegram_refusal_chat_id_int64_min_accepted(ctest_t *test) {
    static const char min_text[] = "-9223372036854775808";
    outcall_go event = tg_bench_make_go(CHANNELS_OP_SEND, NULL);
    CHECK(test, telegram_request_chat_id_valid(core_str_from_cstr(min_text)));
    telegram_refusal_default_content(&telegram_refusal_content);
    tg_bench_set_chat(&telegram_refusal_content, min_text);
    CHECK_EQ_U64(test, telegram_refusal_try(&telegram_refusal_content, &event), 0);
}

static void t_telegram_refusal_chat_id_int64_min_minus_one_refused(ctest_t *test) {
    static const char under_text[] = "-9223372036854775809";
    outcall_go event = tg_bench_make_go(CHANNELS_OP_SEND, NULL);
    CHECK(test, !telegram_request_chat_id_valid(core_str_from_cstr(under_text)));
    telegram_refusal_default_content(&telegram_refusal_content);
    tg_bench_set_chat(&telegram_refusal_content, under_text);
    telegram_refusal_expect(test, &telegram_refusal_content, &event, 4);
}

static void t_telegram_refusal_chat_id_above_int64_refused(ctest_t *test) {
    static const char above_int64[] = "18446744073709551615";
    static const char below_int64[] = "-18446744073709551615";
    outcall_go event = tg_bench_make_go(CHANNELS_OP_SEND, NULL);
    CHECK(test, !telegram_request_chat_id_valid(core_str_from_cstr(above_int64)));
    CHECK(test, !telegram_request_chat_id_valid(core_str_from_cstr(below_int64)));
    telegram_refusal_default_content(&telegram_refusal_content);
    tg_bench_set_chat(&telegram_refusal_content, above_int64);
    telegram_refusal_expect(test, &telegram_refusal_content, &event, 4);
    tg_bench_set_chat(&telegram_refusal_content, below_int64);
    telegram_refusal_expect(test, &telegram_refusal_content, &event, 4);
}

static void t_telegram_refusal_photo_url_valid_refusals(ctest_t *test) {
    memset(telegram_refusal_text, 'a', sizeof telegram_refusal_text);
    CHECK(test, !telegram_request_photo_url_valid((core_str_t){NULL, 10}));
    CHECK(test, !telegram_request_photo_url_valid(core_str_from_cstr("")));
    CHECK(test, !telegram_request_photo_url_valid(core_str_from_cstr("https://")));
    CHECK(test, !telegram_request_photo_url_valid(core_str_from_cstr("http://media.example.test/x.jpg")));
    CHECK(test, !telegram_request_photo_url_valid(core_str_from_cstr("HTTPS://media.example.test/x.jpg")));
    CHECK(test, !telegram_request_photo_url_valid(core_str_from_cstr("https://media.example.test/has space.jpg")));
    CHECK(test, !telegram_request_photo_url_valid((core_str_t){telegram_refusal_text, 513}));
    CHECK(test, telegram_request_photo_url_valid(core_str_from_cstr(tg_fx_photo_url)));
}

static void t_telegram_refusal_message_id_text_structure_refusals(ctest_t *test) {
    core_str_t chat = core_str_from_cstr("-1001");
    uint64_t message_id = 99u;
    CHECK(test, !telegram_request_message_id_text(core_str_from_cstr("42"), chat, NULL));
    CHECK(test, !telegram_request_message_id_text((core_str_t){NULL, 0}, chat, &message_id));
    CHECK(test, !telegram_request_message_id_text(core_str_from_cstr(""), chat, &message_id));
    CHECK(test, !telegram_request_message_id_text(core_str_from_cstr("-1002:42"), chat, &message_id));
    CHECK(test, !telegram_request_message_id_text(core_str_from_cstr("-1001:"), chat, &message_id));
    CHECK(test, telegram_request_message_id_text(core_str_from_cstr("-1001:42"), chat, &message_id));
    CHECK_EQ_U64(test, message_id, 42);
}

static void t_telegram_refusal_name_and_number_are_one_chat(ctest_t *test) {
    core_str_t name = core_str_from_cstr("@example_one");
    core_str_t chat = core_str_from_cstr("-1001");
    uint64_t message_id = 0;
    CHECK(test, telegram_request_message_id_text(core_str_from_cstr("-1001:42"), name, &message_id));
    CHECK_EQ_U64(test, message_id, 42);
    CHECK(test, telegram_request_message_id_text(core_str_from_cstr("@example_one:43"), chat, &message_id));
    CHECK_EQ_U64(test, message_id, 43);
    CHECK(test, telegram_request_message_id_text(core_str_from_cstr("@example_one:44"), name, &message_id));
    CHECK(test, !telegram_request_message_id_text(core_str_from_cstr("@example_two:42"), name, &message_id));
    CHECK(test, !telegram_request_message_id_text(core_str_from_cstr("@:42"), chat, &message_id));
    CHECK(test, !telegram_request_message_id_text(core_str_from_cstr("-10x1:42"), name, &message_id));
    CHECK(test, !telegram_request_message_id_text(core_str_from_cstr(":42"), name, &message_id));
}

static void t_telegram_refusal_an_unknown_account_takes_no_key(ctest_t *test) {
    static const uint8_t unknown[] = {0, 3, 255};
    outcall_go event = tg_bench_make_go(CHANNELS_OP_SEND, NULL);
    telegram_refusal_default_content(&telegram_refusal_content);
    for (size_t index = 0; index < sizeof unknown / sizeof unknown[0]; index++) {
        telegram_refusal_content.account = unknown[index];
        telegram_refusal_expect(test, &telegram_refusal_content, &event, CHANNELS_REFUSE_BAD_ROUTE);
    }
}

static void t_telegram_refusal_moved_message_is_neither_edited_nor_deleted(ctest_t *test) {
    static const uint16_t changes[] = {CHANNELS_OP_EDIT, CHANNELS_OP_DELETE};
    outcall_go event;
    telegram_refusal_default_content(&telegram_refusal_content);
    for (size_t index = 0; index < sizeof changes / sizeof changes[0]; index++) {
        event = tg_bench_make_go(changes[index], "-1009998887776:42");
        telegram_refusal_content.message_moved = 0;
        CHECK_EQ_U64(test, telegram_refusal_try(&telegram_refusal_content, &event), CHANNELS_REFUSE_NONE);
        telegram_refusal_content.message_moved = 1;
        telegram_refusal_expect(test, &telegram_refusal_content, &event, CHANNELS_REFUSE_BAD_ROUTE);
    }
    event = tg_bench_make_go(CHANNELS_OP_SEND, NULL);
    CHECK_EQ_U64(test, telegram_refusal_try(&telegram_refusal_content, &event), CHANNELS_REFUSE_NONE);
}

static void t_telegram_refusal_message_id_text_number_refusals(ctest_t *test) {
    core_str_t chat = core_str_from_cstr("-1001");
    uint64_t message_id = 99u;
    CHECK(test, !telegram_request_message_id_text(core_str_from_cstr("0"), chat, &message_id));
    CHECK(test, !telegram_request_message_id_text(core_str_from_cstr("-5"), chat, &message_id));
    CHECK(test, !telegram_request_message_id_text(core_str_from_cstr("12a"), chat, &message_id));
    CHECK(test, !telegram_request_message_id_text(core_str_from_cstr("12345678901234567890"), chat, &message_id));
    CHECK(test, !telegram_request_message_id_text(core_str_from_cstr("9223372036854775808"), chat, &message_id));
}

static void t_telegram_refusal_message_id_of_refusals(ctest_t *test) {
    channels_call_arg arg;
    core_str_t chat = core_str_from_cstr("-1001");
    uint64_t message_id = 0u;
    memset(&arg, 0, sizeof arg);
    CHECK(test, !telegram_request_message_id_of(NULL, chat, &message_id));
    CHECK(test, !telegram_request_message_id_of(&arg, chat, &message_id));
    arg.ref_bytes = 32u;
    CHECK(test, !telegram_request_message_id_of(&arg, chat, &message_id));
    memcpy(arg.ref, "-1001:42", 8u);
    arg.ref_bytes = 8u;
    CHECK(test, telegram_request_message_id_of(&arg, chat, &message_id));
    CHECK_EQ_U64(test, message_id, 42);
}

static void t_telegram_refusal_count_utf16_refusals(ctest_t *test) {
    size_t units = 7u;
    static const char invalid[] = {(char)0xFFu, (char)0xFEu};
    CHECK(test, !telegram_request_count_utf16(core_str_from_cstr("A"), NULL));
    CHECK(test, !telegram_request_count_utf16((core_str_t){NULL, 2}, &units));
    CHECK(test, !telegram_request_count_utf16((core_str_t){invalid, 2}, &units));
    CHECK(test, telegram_request_count_utf16(core_str_from_cstr(""), &units));
    CHECK_EQ_U64(test, units, 0);
    CHECK(test, telegram_request_count_utf16(core_str_from_cstr("A"), &units));
    CHECK_EQ_U64(test, units, 1);
}

CTEST_SUITE("telegram_request_refusal",
            {"an_unknown_account_takes_no_key", t_telegram_refusal_an_unknown_account_takes_no_key},
            {"request_build_null_built", t_telegram_refusal_request_build_null_built},
            {"request_build_null_arguments", t_telegram_refusal_request_build_null_arguments},
            {"request_build_unbound_work", t_telegram_refusal_request_build_unbound_work},
            {"request_build_null_content", t_telegram_refusal_request_build_null_content},
            {"request_build_content_mismatch", t_telegram_refusal_request_build_content_mismatch},
            {"request_build_missing_remote_id", t_telegram_refusal_request_build_missing_remote_id},
            {"request_build_bad_photo_fields", t_telegram_refusal_request_build_bad_photo_fields},
            {"request_build_descriptor_limit", t_telegram_refusal_request_build_descriptor_limit},
            {"request_build_tail_capacity", t_telegram_refusal_request_build_tail_capacity},
            {"chat_id_numeric_refusals", t_telegram_refusal_chat_id_numeric_refusals},
            {"chat_id_username_refusals", t_telegram_refusal_chat_id_username_refusals},
            {"chat_id_username_32_accepted", t_telegram_refusal_chat_id_username_32_accepted},
            {"chat_id_username_33_refused", t_telegram_refusal_chat_id_username_33_refused},
            {"chat_id_int64_max_accepted", t_telegram_refusal_chat_id_int64_max_accepted},
            {"chat_id_int64_max_plus_one_refused", t_telegram_refusal_chat_id_int64_max_plus_one_refused},
            {"chat_id_int64_min_accepted", t_telegram_refusal_chat_id_int64_min_accepted},
            {"chat_id_int64_min_minus_one_refused", t_telegram_refusal_chat_id_int64_min_minus_one_refused},
            {"chat_id_above_int64_refused", t_telegram_refusal_chat_id_above_int64_refused},
            {"photo_url_valid_refusals", t_telegram_refusal_photo_url_valid_refusals},
            {"message_id_text_structure_refusals", t_telegram_refusal_message_id_text_structure_refusals},
            {"name_and_number_are_one_chat", t_telegram_refusal_name_and_number_are_one_chat},
            {"moved_message_is_neither_edited_nor_deleted", t_telegram_refusal_moved_message_is_neither_edited_nor_deleted},
            {"message_id_text_number_refusals", t_telegram_refusal_message_id_text_number_refusals},
            {"message_id_of_refusals", t_telegram_refusal_message_id_of_refusals},
            {"count_utf16_refusals", t_telegram_refusal_count_utf16_refusals})
