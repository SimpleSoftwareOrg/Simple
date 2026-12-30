#include <stdio.h>
#include <string.h>

#include "apps/club/clubd/press_ask/src/press_ask_internal.h"
#include "apps/club/clubd/tests/page_press_ask_sheet_kit.h"
#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"

enum { CHECK_LONG_TEXT = 4096, CHECK_REQUEST_BYTES = 20480, CHECK_REPLY_BYTES = 256 };

static char check_post[POSTS_KIT_DIGITS + 1];
static char check_wanted[CHECK_REPLY_BYTES];
static char check_request[CHECK_REQUEST_BYTES];

static bool check_refused_with(ctest_t *test, const char *seen, const char *words) {
    uint32_t asked = page_ask_in_log(MCP_PRESS_ASKED);
    int written = snprintf(check_wanted, sizeof check_wanted, "{\"outcome\":\"not_done\",\"words\":\"%s\"}", words);
    if (written <= 0 || (size_t)written >= sizeof check_wanted) return false;
    CHECK_EQ_U64(test, page_ask_tap_post(check_post, seen, "page01"), 200);
    CHECK_EQ_STR(test, page_kit_reply, check_wanted);
    CHECK_EQ_U64(test, page_ask_in_log(MCP_PRESS_ASKED), asked);
    return true;
}

static bool check_refused(ctest_t *test, const char *words) {
    return sheet_kit_show_post(check_post) && check_refused_with(test, sheet_kit_hash, words);
}

static void t_a_post_that_is_not_here_or_not_waiting(ctest_t *test) {
    CHECK(test, clubd_sheet_kit_start());
    memset(check_post, '0', POSTS_KIT_DIGITS);
    check_post[POSTS_KIT_DIGITS] = '\0';
    CHECK(test, sheet_kit_compose("here", "Two words.", sheet_kit_lines) && sheet_kit_show_post(sheet_kit_lines));
    CHECK(test, check_refused_with(test, sheet_kit_hash, "This post is not here."));
    CHECK(test, sheet_kit_compose("yes", "Two words more.", check_post) && sheet_kit_approve(check_post));
    CHECK(test, check_refused(test, "This post cannot be approved as it is now. Load the page again."));
}

static void t_a_post_a_channel_refused_before(ctest_t *test) {
    CHECK(test, clubd_sheet_kit_start());
    memcpy(check_post, posts_kit_numbers[POSTS_KIT_REFUSED], sizeof check_post);
    CHECK(test, sheet_kit_on_post("withdraw", check_post, ""));
    CHECK(test, sheet_kit_on_post("edit", check_post, ",\"text\":\"Once more.\""));
    CHECK(test, check_refused(test, "A channel refused this post before. Look at it with Claude first."));
}

static void t_signs_nobody_can_see(ctest_t *test) {
    CHECK(test, clubd_sheet_kit_start() && sheet_kit_event(check_post));
    sheet_kit_feed_now.from = "Paper Lanterns";
    sheet_kit_feed_now.other = "Paper\xe2\x80\x8bLanter";
    CHECK(test, keys_kit_call("caller01", "sync", "\"action\":\"run\"") && sheet_kit_run(SHEET_KIT_HOUR_MS));
    CHECK(test, sheet_kit_show_post(check_post));
    CHECK(test, check_refused(test, "This post holds signs nobody can see. Look at it with Claude first."));
}

static void t_two_texts_are_refused_as_not_waiting(ctest_t *test) {
    CHECK(test, clubd_sheet_kit_start() && sheet_kit_event(check_post));
    CHECK(test, sheet_kit_on_post("edit", check_post, ",\"text\":\"Lanterns, by a person.\""));
    sheet_kit_feed_now.from = "Paper Lanterns";
    sheet_kit_feed_now.other = "Paper Lantern2";
    CHECK(test, keys_kit_call("caller01", "sync", "\"action\":\"run\"") && sheet_kit_run(SHEET_KIT_HOUR_MS));
    CHECK(test, check_refused(test, "This post cannot be approved as it is now. Load the page again."));
    CHECK(test, strstr(sheet_kit_show, "\nchoose: ") != NULL);
}

static void t_an_older_text(ctest_t *test) {
    CHECK(test, clubd_sheet_kit_start() && sheet_kit_compose("older", "Two words.", check_post));
    CHECK(test, sheet_kit_show_post(check_post));
    sheet_kit_hash[0] = sheet_kit_hash[0] == '0' ? '1' : '0';
    CHECK(test, check_refused_with(test, sheet_kit_hash, "This page was drawn from an older text. Load it again."));
}

static void t_the_day_moves_between_tap_and_yes(ctest_t *test) {
    char number[PAGE_ASK_NUMBER_HEX + 1];
    uint8_t before = 0;
    uint8_t after = 0;
    CHECK(test, clubd_sheet_kit_start() && sheet_kit_event(check_post) && sheet_kit_show_post(check_post));
    CHECK(test, page_ask_post_state(check_post, &before));
    CHECK_EQ_U64(test, page_ask_tap_post(check_post, sheet_kit_hash, "page01"), 200);
    CHECK(test, page_ask_read_number(number));
    CHECK(test, sheet_kit_call("\"action\":\"rule_set\",\"kind\":\"cadence\",\"channel\":1,\"lead_s\":172800,\"min_gap_s\":0,"
                               "\"max_per_day\":3,\"pref_hour\":10,\"pref_minute\":30,\"quiet_weekdays\":0,"
                               "\"forbid_prices\":false,\"order_rank\":0"));
    page_ask_clock_ms += PAGE_ASK_WAIT_MS;
    CHECK_EQ_U64(test, page_ask_yes(number, "page01"), 200);
    CHECK(test, strstr(page_kit_reply, "\"outcome\":\"done\"") == NULL);
    CHECK(test, page_ask_post_state(check_post, &after));
    CHECK_EQ_U64(test, after, before);
}

static void t_signs_that_need_escapes_arrive_whole(ctest_t *test) {
    CHECK(test, clubd_sheet_kit_start() && sheet_kit_event(check_post));
    CHECK(test, sheet_kit_call("\"action\":\"route_ids_set\",\"route_id\":0,\"channel\":1,\"destinations\":"
                               "[{\"kind\":1,\"value\":\"-1009998887776\"},"
                               "{\"kind\":8,\"value\":\"https://club.example/a\\\"<b>/\"}]"));
    CHECK(test, sheet_kit_on_post("edit", check_post, ",\"text\":\"Say \\\"hi\\\" \\\\ <b>\\nЗдравей.\""));
    CHECK(test, sheet_kit_ask(check_post));
    CHECK(test, strstr(sheet_kit_lines, "|Say \"hi\" \\ <b>\nЗдравей.|") != NULL);
    CHECK(test, strstr(sheet_kit_lines, "|Button: https://club.example/a\"<b>/paper-lanterns-01-18/|") != NULL);
}

static bool check_compose_quotes(void) {
    hostsim_request request = {.token = hostsim_token("caller01")};
    core_buf_t body;
    uint32_t client;
    if (!core_buf_init(&body, check_request, sizeof check_request)) return false;
    core_buf_put_str(&body, core_str_from_cstr("{\"jsonrpc\":\"2.0\",\"id\":9,\"method\":\"tools/call\",\"params\":"
                                               "{\"name\":\"posting\",\"arguments\":{\"action\":\"edit\",\"post_id\":\""));
    core_buf_put_str(&body, core_str_from_cstr(check_post));
    core_buf_put_str(&body, core_str_from_cstr("\",\"text\":\""));
    for (size_t index = 0; index < CHECK_LONG_TEXT; index++) core_buf_put_str(&body, core_str_from_cstr("\\\""));
    core_buf_put_str(&body, core_str_from_cstr("\"}}}"));
    if (core_buf_overflow(&body)) return false;
    request.body = core_buf_str(&body);
    clubd_kit_sim.client_count = 0;
    client = hostsim_post(&clubd_kit_sim, hostsim_now(&clubd_kit_sim), &request);
    return client != 0 && clubd_kit_quiet() && strstr(hostsim_body_of(&clubd_kit_sim, client).ptr, "Edited post") != NULL;
}

static void t_the_longest_text_of_quotes_is_whole_or_no_question(ctest_t *test) {
    CHECK(test, clubd_sheet_kit_start() && sheet_kit_compose("long", "Two words.", check_post));
    CHECK(test, check_compose_quotes());
    char hash[PAGE_ASK_HASH_HEX + 1];
    CHECK(test, page_ask_compute_hash(check_post, hash));
    CHECK(test, sheet_kit_ask_seen(check_post, hash));
    const char *first = strchr(sheet_kit_lines, '"');
    CHECK(test, first != NULL);
    CHECK_EQ_U64(test, first == NULL ? 0 : strspn(first, "\""), CHECK_LONG_TEXT);
}

static void t_an_unknown_row_is_shown(ctest_t *test) {
    static char room[CHECK_REPLY_BYTES];
    static char answer[CHECK_REPLY_BYTES];
    core_buf_t buffer;
    json_writer_t writer;
    press_ask_out out = {.writer = &writer, .room = room, .capacity = sizeof room};
    CHECK(test, core_buf_init(&buffer, answer, sizeof answer) && json_w_init(&writer, &buffer));
    json_w_begin_array(&writer);
    press_ask_rows(&out, core_str_from_cstr("post: 1\nsomething new: 1\ntext:\nnot a row"));
    json_w_end_array(&writer);
    CHECK(test, json_w_done(&writer) && !out.lost);
    static const char wanted[] = "[\"something new: 1\"]";
    CHECK_EQ_MEM(test, answer, core_buf_len(&buffer), wanted, sizeof wanted - 1u);
}

CTEST_SUITE("clubd_page_press_ask_sheet_check",
            {"a_post_that_is_not_here_or_not_waiting", t_a_post_that_is_not_here_or_not_waiting},
            {"a_post_a_channel_refused_before", t_a_post_a_channel_refused_before},
            {"signs_nobody_can_see", t_signs_nobody_can_see}, {"two_texts_are_refused_as_not_waiting", t_two_texts_are_refused_as_not_waiting},
            {"an_older_text", t_an_older_text}, {"the_day_moves_between_tap_and_yes", t_the_day_moves_between_tap_and_yes},
            {"signs_that_need_escapes_arrive_whole", t_signs_that_need_escapes_arrive_whole},
            {"the_longest_text_of_quotes_is_whole_or_no_question", t_the_longest_text_of_quotes_is_whole_or_no_question},
            {"an_unknown_row_is_shown", t_an_unknown_row_is_shown})
