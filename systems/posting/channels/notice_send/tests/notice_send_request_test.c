#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/cred/cred.h"
#include "systems/posting/channels/notice_send/tests/notice_send_bench.h"

typedef struct text_row {
    const char *text;
    const char *json;
} text_row;

static notice_send_bench request_bench;
static notice_send_page request_page;
static char request_long[EDITORIAL_NOTICE_TEXT_MAX + 2];

static core_str_t text_of(const char *text) { return (core_str_t){.ptr = text, .len = strlen(text)}; }

static bool page_has(const char *words) {
    size_t len = strlen(words);
    for (size_t place = 0u; place + len <= sizeof request_page.body; place++) {
        if (memcmp(request_page.body + place, words, len) == 0) return true;
    }
    return false;
}

static bool write_text(core_str_t text) {
    const notice_send_letter letter = {.chat_id = SEND_BENCH_CHAT, .text = text};
    memset(&request_page, 0, sizeof request_page);
    return notice_send_write(&letter, &request_page);
}

static void t_notice_send_builds_one_plain_message(ctest_t *test) {
    send_bench_flight(&request_bench);
    CHECK_EQ_U64(test, request_bench.requests, 1u);
    CHECK(test, send_bench_find(&request_bench, "POSTapi.telegram.org"));
    CHECK(test, send_bench_find(&request_bench, "/sendMessage"));
    CHECK(test, send_bench_find(&request_bench, "TELEGRAM_STAFF_BOT_TOKEN"));
    CHECK(test, !send_bench_find(&request_bench, "TELEGRAM_BOT_TOKEN"));
    CHECK(test, send_bench_find(&request_bench, "{\"chat_id\":-1001234567890,\"text\":\"Winter ball: not sent.\","
                                                "\"link_preview_options\":{\"is_disabled\":true}}"));
    CHECK(test, !send_bench_find(&request_bench, "parse_mode"));
    CHECK_EQ_U64(test, request_bench.fixed.go_seq, request_bench.go_seq);
    CHECK_EQ_I64(test, cred_check((core_str_t){.ptr = send_bench_body(&request_bench), .len = request_bench.fixed.body_bytes}), CRED_OK);
    CHECK_EQ_I64(test, send_bench_body(&request_bench)[request_bench.fixed.body_bytes - 1u], '}');
}

static void t_notice_send_cleans_and_escapes_the_text(ctest_t *test) {
    static const text_row rows[] = {
        {"one\ntwo", "\"one\\u000atwo\""}, {"a\tb\rc\x01" "d\x7f" "e", "\"a b c d e\""}, {"say \"now\" \\ go", "\"say \\\"now\\\" \\\\ go\""},
        {"\xD0\x96", "\"\xD0\x96\""}, {"a{{TELEGRAM_STAFF_BOT_TOKEN}}b", "\"a{{TELEGRAM_STAFF_BOT_TOKEN}}b\""},
        {"\",\"chat_id\":-1009999999999,\"x\":\"", "\"\\\",\\\"chat_id\\\":-1009999999999,\\\"x\\\":\\\"\""},
    };
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        CHECK(test, write_text(text_of(rows[index].text)));
        CHECK_EQ_STR(test, page_has(rows[index].json) ? rows[index].json : request_page.body, rows[index].json);
    }
    CHECK(test, write_text((core_str_t){.ptr = "a\0b", .len = 3u}));
    CHECK(test, page_has("\"a b\""));
}

static void t_notice_send_refuses_a_text_it_cannot_send_whole(ctest_t *test) {
    memset(request_long, 'x', sizeof request_long);
    CHECK(test, write_text((core_str_t){.ptr = request_long, .len = EDITORIAL_NOTICE_TEXT_MAX}));
    CHECK(test, !write_text((core_str_t){.ptr = request_long, .len = EDITORIAL_NOTICE_TEXT_MAX + 1u}));
    CHECK(test, !write_text((core_str_t){.ptr = request_long, .len = 0u}));
    CHECK(test, !write_text(text_of("half \xD0")));
    memset(request_long, '"', sizeof request_long);
    CHECK(test, write_text((core_str_t){.ptr = request_long, .len = EDITORIAL_NOTICE_TEXT_MAX}));
}

static void t_notice_send_takes_only_the_number_of_a_group(ctest_t *test) {
    static const int64_t wrong[] = {0, 1, 1234567890, -1000000000000, -2000000000000, INT64_MIN, INT64_MAX};
    CHECK(test, notice_send_chat_valid(-1000000000001) && notice_send_chat_valid(-1999999999999));
    CHECK(test, notice_send_chat_valid(-1) && notice_send_chat_valid(-1234567890) && notice_send_chat_valid(-999999999999));
    for (size_t index = 0; index < sizeof wrong / sizeof wrong[0]; index++) {
        CHECK(test, !notice_send_chat_valid(wrong[index]));
        send_bench_open(&request_bench);
        send_bench_set(&request_bench, wrong[index], 1u);
        send_bench_wanted(&request_bench, 1u, "x");
        CHECK_EQ_U64(test, request_bench.wants, 0u);
        CHECK_EQ_U64(test, request_bench.ended.why, CHANNELS_NOTICE_WHY_OFF);
        CHECK_EQ_U64(test, request_bench.ended.result, CHANNELS_NOTICE_NOT_SENT);
    }
}

static void refused_go(ctest_t *test, uint8_t why) {
    CHECK_EQ_U64(test, request_bench.requests, 0u);
    CHECK_EQ_U64(test, request_bench.results, 1u);
    CHECK_EQ_U64(test, request_bench.result.exchanged, 0u);
    send_bench_done(&request_bench, request_bench.result.outcome);
    CHECK_EQ_U64(test, request_bench.ended.result, CHANNELS_NOTICE_NOT_SENT);
    CHECK_EQ_U64(test, request_bench.ended.why, why);
}

static void open_wanted(void) {
    send_bench_open(&request_bench);
    send_bench_set(&request_bench, SEND_BENCH_CHAT, 1u);
    send_bench_wanted(&request_bench, 1u, "x");
}

static void t_notice_send_nothing_leaves_after_a_change(ctest_t *test) {
    open_wanted();
    send_bench_set(&request_bench, SEND_BENCH_CHAT, 0u);
    send_bench_go(&request_bench, &request_bench.want, SEND_BENCH_NOON + 1);
    refused_go(test, CHANNELS_NOTICE_WHY_OFF);
    open_wanted();
    send_bench_set(&request_bench, SEND_BENCH_CHAT - 1, 1u);
    send_bench_go(&request_bench, &request_bench.want, SEND_BENCH_NOON + 1);
    refused_go(test, CHANNELS_NOTICE_WHY_OFF);
}

static void t_notice_send_nothing_leaves_late(ctest_t *test) {
    open_wanted();
    send_bench_go(&request_bench, &request_bench.want, SEND_BENCH_NOON + NOTICE_SEND_LATE_S);
    CHECK_EQ_U64(test, request_bench.requests, 1u);
    open_wanted();
    send_bench_restart(&request_bench);
    send_bench_go(&request_bench, &request_bench.want, SEND_BENCH_NOON + NOTICE_SEND_LATE_S + 1);
    refused_go(test, CHANNELS_NOTICE_WHY_LATE);
    open_wanted();
    send_bench_go(&request_bench, &request_bench.want, SEND_BENCH_NOON - 1);
    refused_go(test, CHANNELS_NOTICE_WHY_LATE);
}

static void t_notice_send_takes_no_call_of_a_channel(ctest_t *test) {
    outcall_want other;
    open_wanted();
    other = request_bench.want;
    other.operation = CHANNELS_OP_SEND;
    send_bench_go(&request_bench, &other, SEND_BENCH_NOON + 1);
    CHECK_EQ_U64(test, request_bench.requests, 0u);
    CHECK_EQ_U64(test, request_bench.results, 1u);
    CHECK_EQ_U64(test, request_bench.result.outcome, OUTCALL_OUTCOME_REFUSED);
    other.service = CHANNELS_SERVICE_BOT;
    send_bench_go(&request_bench, &other, SEND_BENCH_NOON + 1);
    CHECK_EQ_U64(test, request_bench.requests + request_bench.results, 1u);
}

static void t_notice_send_asks_once_at_its_next_tick(ctest_t *test) {
    send_bench_open(&request_bench);
    send_bench_set(&request_bench, SEND_BENCH_CHAT, 1u);
    send_bench_tick(&request_bench);
    CHECK_EQ_U64(test, request_bench.wants, 0u);
    send_bench_write(&request_bench, 1u, "x");
    CHECK_EQ_U64(test, request_bench.wakes, 1u);
    CHECK_EQ_U64(test, request_bench.wants, 0u);
    send_bench_restart(&request_bench);
    send_bench_tick(&request_bench);
    CHECK_EQ_U64(test, request_bench.wants, 1u);
    send_bench_tick(&request_bench);
    send_bench_restart(&request_bench);
    send_bench_tick(&request_bench);
    CHECK_EQ_U64(test, request_bench.wants, 1u);
    send_bench_set(&request_bench, SEND_BENCH_CHAT, 0u);
    send_bench_wanted(&request_bench, 2u, "x");
    send_bench_tick(&request_bench);
    CHECK_EQ_U64(test, request_bench.ends, 1u);
    CHECK_EQ_U64(test, request_bench.ended.number, 2u);
    CHECK_EQ_U64(test, request_bench.wants, 1u);
}

CTEST_SUITE("notice_send_request",
            {"builds_one_plain_message", t_notice_send_builds_one_plain_message},
            {"cleans_and_escapes_the_text", t_notice_send_cleans_and_escapes_the_text},
            {"refuses_a_text_it_cannot_send_whole", t_notice_send_refuses_a_text_it_cannot_send_whole},
            {"takes_only_the_number_of_a_group", t_notice_send_takes_only_the_number_of_a_group},
            {"nothing_leaves_after_a_change", t_notice_send_nothing_leaves_after_a_change},
            {"nothing_leaves_late", t_notice_send_nothing_leaves_late},
            {"takes_no_call_of_a_channel", t_notice_send_takes_no_call_of_a_channel},
            {"asks_once_at_its_next_tick", t_notice_send_asks_once_at_its_next_tick})
