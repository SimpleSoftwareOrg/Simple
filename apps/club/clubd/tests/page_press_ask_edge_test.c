#include <stdio.h>
#include <string.h>

#include "apps/club/clubd/tests/page_press_ask_kit.h"
#include "ctest/ctest.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"

enum { PAGE_ASK_EDGE_ARENA = 131072, PAGE_ASK_LONG_ROOM = 8200, PAGE_ASK_OUT_BYTES = 1024, PAGE_ASK_MARK_HEX = 16 };

static unsigned char page_ask_edge_arena[PAGE_ASK_EDGE_ARENA];
static char page_ask_long_text[PAGE_ASK_LONG_ROOM];
static char page_ask_out[PAGE_ASK_OUT_BYTES];
static char page_ask_mark[PAGE_ASK_MARK_HEX + 1];

static void page_ask_fill_ascii(size_t count) {
    memset(page_ask_long_text, 'a', count);
    page_ask_long_text[count] = '\0';
}

static void t_person_waiting_keeps_question_open(ctest_t *test) {
    const page_ask_direct_args args = {.number_hex = page_ask_number, .out = page_ask_out, .ticket = 700002, .person = 1, .cap = sizeof page_ask_out};
    CHECK(test, page_ask_start(page_ask_on_lines));
    CHECK(test, page_ask_compute_hash(posts_kit_numbers[POSTS_KIT_WAITING], page_ask_hash));
    CHECK_EQ_U64(test, page_ask_tap_post(posts_kit_numbers[POSTS_KIT_WAITING], page_ask_hash, "page01"), 200);
    CHECK(test, page_ask_read_number(page_ask_number));
    CHECK(test, page_ask_hold_person_press(1));
    page_ask_clock_ms += 1500;
    CHECK_EQ_I64(test, page_ask_direct_yes(&args), PAGESERVE_DONE);
    CHECK_EQ_STR(test, page_ask_out, "{\"outcome\":\"not_done\",\"words\":\"Your last press is still at work. Wait a moment and look at the page.\"}");
    CHECK(test, page_kit_wait());
    CHECK_EQ_U64(test, page_ask_yes(page_ask_number, "page01"), 200);
    CHECK_EQ_STR(test, page_kit_reply, "{\"outcome\":\"done\",\"words\":\"Done.\"}");
}

static void t_full_book_keeps_question_open(ctest_t *test) {
    const page_ask_direct_args args = {.number_hex = page_ask_number, .out = page_ask_out, .ticket = 700001, .person = 1, .cap = sizeof page_ask_out};
    CHECK(test, page_ask_start(page_ask_on_lines));
    CHECK(test, page_ask_compute_hash(posts_kit_numbers[POSTS_KIT_WAITING], page_ask_hash));
    CHECK_EQ_U64(test, page_ask_tap_post(posts_kit_numbers[POSTS_KIT_WAITING], page_ask_hash, "page01"), 200);
    CHECK(test, page_ask_read_number(page_ask_number));
    CHECK(test, page_ask_fill_open_presses(64));
    page_ask_clock_ms += 1500;
    CHECK_EQ_I64(test, page_ask_direct_yes(&args), PAGESERVE_DONE);
    CHECK_EQ_STR(test, page_ask_out, "{\"outcome\":\"not_done\",\"words\":\"Too many presses are still open. Wait a moment and try again.\"}");
    CHECK(test, page_kit_wait());
    CHECK_EQ_U64(test, page_ask_yes(page_ask_number, "page01"), 200);
    CHECK_EQ_STR(test, page_kit_reply, "{\"outcome\":\"done\",\"words\":\"Done.\"}");
}

static void t_special_signs_and_cyrillic_roundtrip_as_sound_json(ctest_t *test) {
    static const char raw_json[] = "Quote \\\" slash \\\\ tag <b>bold</b>\\nCyrillic \\u041f\\u0440\\u0438\\u0432\\u0435\\u0442";
    static const char want[] = "Quote \" slash \\ tag <b>bold</b>\nCyrillic Привет";
    char post_id[POSTS_KIT_DIGITS + 1];
    core_arena_t arena;
    const json_value_t *root = NULL;
    const json_value_t *lines;
    core_str_t body_text = {0};
    CHECK(test, page_ask_start(page_ask_on_lines));
    CHECK(test, page_ask_compose("invented-special", raw_json, post_id));
    CHECK(test, page_ask_compute_hash(post_id, page_ask_hash));
    CHECK_EQ_U64(test, page_ask_tap_post(post_id, page_ask_hash, "page01"), 200);
    (void)core_arena_init(&arena, page_ask_edge_arena, sizeof page_ask_edge_arena);
    CHECK_EQ_I64(test, json_parse(&arena, core_str_from_cstr(page_kit_reply), NULL, (json_output_t){&root, NULL}), JSON_OK);
    lines = json_obj_get(root, core_str_from_cstr("lines"));
    CHECK(test, lines != NULL && json_type(lines) == JSON_ARRAY && json_len(lines) == 6);
    CHECK_EQ_U64(test, json_len(json_obj_get(root, core_str_from_cstr("more"))), 7);
    const json_value_t *text = json_obj_get(root, core_str_from_cstr("text"));
    CHECK(test, json_get_str(json_obj_get(text, core_str_from_cstr("words")), &body_text));
    CHECK_EQ_MEM(test, body_text.ptr, body_text.len, want, strlen(want));
    CHECK_EQ_U64(test, page_ask_in_log(MCP_PRESS_ASKED), 0);
}

static void t_missing_and_unseen_posts_return_identical_bytes(ctest_t *test) {
    static const char missing_id[] = "ffffffffffffffffffffffffffffffff";
    static char missing_reply[PAGE_ASK_OUT_BYTES];
    CHECK(test, page_ask_start(page_ask_on_lines));
    CHECK(test, posts_kit_call("\"action\":\"editors_set\",\"person\":2,\"role\":2"));
    CHECK(test, posts_kit_call("\"action\":\"approvers_set\",\"person\":2,\"enabled\":true"));
    CHECK(test, page_ask_compute_hash(posts_kit_numbers[POSTS_KIT_WAITING], page_ask_hash));
    CHECK_EQ_U64(test, page_ask_tap_post(missing_id, page_ask_hash, "page01"), 200);
    CHECK(test, strlen(page_kit_reply) < sizeof missing_reply);
    strcpy(missing_reply, page_kit_reply);
    CHECK_EQ_STR(test, missing_reply, "{\"outcome\":\"not_done\",\"words\":\"This post is not here.\"}");
    CHECK_EQ_U64(test, page_ask_tap_post(posts_kit_numbers[POSTS_KIT_WAITING], page_ask_hash, "page02"), 200);
    CHECK_EQ_STR(test, page_kit_reply, missing_reply);
    CHECK(test, posts_kit_role("0"));
    CHECK_EQ_U64(test, page_ask_tap_post(posts_kit_numbers[POSTS_KIT_WAITING], page_ask_hash, "page01"), 200);
    CHECK_EQ_STR(test, page_kit_reply, missing_reply);
    CHECK_EQ_U64(test, page_ask_in_log(MCP_PRESS_ASKED), 0);
}

static void t_a_bad_hash_and_a_planned_post_are_refused(ctest_t *test) {
    static const char wrong_hash[] = "0000000000000000000000000000000000000000000000000000000000000001";
    CHECK(test, page_ask_start(page_ask_on_lines));
    CHECK(test, page_ask_compute_hash(posts_kit_numbers[POSTS_KIT_WAITING], page_ask_hash));
    CHECK_EQ_U64(test, page_ask_tap_post(posts_kit_numbers[POSTS_KIT_WAITING], wrong_hash, "page01"), 200);
    CHECK_EQ_STR(test, page_kit_reply, "{\"outcome\":\"not_done\",\"words\":\"This page was drawn from an older text. Load it again.\"}");
    CHECK_EQ_U64(test, page_ask_tap_post(posts_kit_numbers[POSTS_KIT_WAITING], "short", "page01"), 200);
    CHECK_EQ_STR(test, page_kit_reply, "{\"outcome\":\"not_done\",\"words\":\"This page was drawn from an older text. Load it again.\"}");
    CHECK_EQ_U64(test, page_ask_tap_post(posts_kit_numbers[POSTS_KIT_PLANNED], page_ask_hash, "page01"), 200);
    CHECK_EQ_STR(test, page_kit_reply, "{\"outcome\":\"not_done\",\"words\":\"This post cannot be approved as it is now. Load the page again.\"}");
}

static void page_ask_fill_two_bytes(size_t signs) {
    for (size_t index = 0; index < signs; index++) memcpy(page_ask_long_text + index * 2u, "\xd0\xb0", 2);
    page_ask_long_text[signs * 2u] = '\0';
}

static bool page_ask_long(const char *key) {
    char post[POSTS_KIT_DIGITS + 1];
    return page_ask_compose(key, page_ask_long_text, post) && page_ask_compute_hash(post, page_ask_hash) &&
           page_ask_tap_post(post, page_ask_hash, "page01") == 200u;
}

static bool page_ask_long_whole(const char *key) {
    return page_ask_long(key) && page_ask_read_number(page_ask_number) && strstr(page_kit_reply, page_ask_long_text) != NULL;
}

static void t_a_text_the_channel_takes_is_asked_whole(ctest_t *test) {
    char post[POSTS_KIT_DIGITS + 1];
    CHECK(test, page_ask_start(page_ask_on_lines));
    CHECK(test, keys_kit_call("caller01", "posting",
                              "\"action\":\"channel_desc_set\",\"channel\":1,\"mode\":1,\"outcome_class\":2,\"service\":1,"
                              "\"enabled\":true,\"text_max_chars\":8192,\"image_rule\":1,\"langs\":[\"en\"],\"name\":\"tg_main\""));
    page_ask_fill_ascii(4096);
    CHECK(test, page_ask_long_whole("signs-4096"));
    page_ask_fill_two_bytes(4096);
    CHECK(test, page_ask_long_whole("bytes-8192"));
    page_ask_fill_ascii(4097);
    CHECK(test, page_ask_long("signs-4097"));
    CHECK_EQ_STR(test, page_kit_reply, "{\"outcome\":\"not_done\",\"words\":\"This post cannot be approved as it is now. Load the page again.\"}");
    page_ask_fill_ascii(8193);
    CHECK(test, !page_ask_compose("signs-8193", page_ask_long_text, post));
}

static void t_random_failure_refuses_without_opening_question(ctest_t *test) {
    CHECK(test, page_ask_start(page_ask_on_lines));
    CHECK(test, page_ask_compute_hash(posts_kit_numbers[POSTS_KIT_WAITING], page_ask_hash));
    page_ask_random_fail = true;
    CHECK_EQ_U64(test, page_ask_tap_post(posts_kit_numbers[POSTS_KIT_WAITING], page_ask_hash, "page01"), 200);
    CHECK_EQ_STR(test, page_kit_reply, "{\"outcome\":\"not_done\",\"words\":\"No question could be opened just now. Try again.\"}");
    CHECK_EQ_U64(test, page_ask_in_log(MCP_PRESS_ASKED), 0);
}

static void t_push_failure_after_yes_reports_unknown_and_consumes_question(ctest_t *test) {
    const page_ask_direct_args args = {.number_hex = page_ask_number, .out = page_ask_out,
                                       .ticket = UINT64_C(0x100000000), .person = 1, .cap = sizeof page_ask_out};
    CHECK(test, page_ask_start(page_ask_on_lines));
    CHECK(test, page_ask_compute_hash(posts_kit_numbers[POSTS_KIT_WAITING], page_ask_hash));
    CHECK_EQ_U64(test, page_ask_tap_post(posts_kit_numbers[POSTS_KIT_WAITING], page_ask_hash, "page01"), 200);
    CHECK(test, page_ask_read_number(page_ask_number));
    page_ask_clock_ms += 1500;
    CHECK_EQ_I64(test, page_ask_direct_yes(&args), PAGESERVE_DONE);
    CHECK_EQ_STR(test, page_ask_out, page_ask_unknown);
    CHECK_EQ_U64(test, page_ask_yes(page_ask_number, "page01"), 200);
    CHECK_EQ_STR(test, page_kit_reply, page_ask_no_question);
    CHECK_EQ_U64(test, page_ask_in_log(MCP_PRESS_ASKED), 0);
}

static bool page_ask_with_mark(const char *form, const char *mark) {
    static char body[PAGE_ASK_BODY_MAX];
    int written = snprintf(body, sizeof body, "{%s,\"who\":\"%s\"}", form, mark);
    return written > 0 && (size_t)written < sizeof body && page_ask_send(body, "page01") == 200;
}

static bool page_ask_keep_mark(const char *token_name) {
    const char *place;
    if (page_kit_get("/look?at=/posts&wide=412&line=38", token_name) != 200) return false;
    place = strstr(page_kit_reply, "\"me\":\"");
    if (place == NULL || strspn(place + 6, "0123456789abcdef") != PAGE_ASK_MARK_HEX) return false;
    memcpy(page_ask_mark, place + 6, PAGE_ASK_MARK_HEX);
    page_ask_mark[PAGE_ASK_MARK_HEX] = '\0';
    return true;
}

static bool page_ask_tap_with_mark(const char *mark) {
    int written = snprintf(page_ask_out, sizeof page_ask_out, "\"tap\":\"posting.approve\",\"thing\":\"%s\",\"seen\":\"%s\",\"number\":\"%032x\"",
                           posts_kit_numbers[POSTS_KIT_WAITING], page_ask_hash, 7u);
    return written > 0 && page_ask_with_mark(page_ask_out, mark);
}

static bool page_ask_yes_with_mark(const char *mark) {
    int written = snprintf(page_ask_out, sizeof page_ask_out, "\"yes\":\"%s\"", page_ask_number);
    return written > 0 && page_ask_with_mark(page_ask_out, mark);
}

static void t_a_page_of_another_person_neither_asks_nor_says_yes(ctest_t *test) {
    static const char other[] = "{\"outcome\":\"not_done\",\"words\":\"Somebody else is signed in on this phone now. Load the page again.\"}";
    CHECK(test, page_ask_start(page_ask_on_lines));
    CHECK(test, page_ask_compute_hash(posts_kit_numbers[POSTS_KIT_WAITING], page_ask_hash));
    CHECK(test, page_ask_keep_mark("page02"));
    CHECK(test, page_ask_tap_with_mark(page_ask_mark));
    CHECK_EQ_STR(test, page_kit_reply, other);
    CHECK_EQ_U64(test, page_ask_tap_post(posts_kit_numbers[POSTS_KIT_WAITING], page_ask_hash, "page01"), 200);
    CHECK(test, page_ask_read_number(page_ask_number));
    page_ask_clock_ms += PAGE_ASK_WAIT_MS;
    CHECK(test, page_ask_yes_with_mark(page_ask_mark));
    CHECK_EQ_STR(test, page_kit_reply, other);
    CHECK_EQ_U64(test, page_ask_in_log(MCP_PRESS_ASKED), 0);
    CHECK(test, page_ask_keep_mark("page01"));
    CHECK(test, page_ask_yes_with_mark(page_ask_mark));
    CHECK_EQ_STR(test, page_kit_reply, "{\"outcome\":\"done\",\"words\":\"Done.\"}");
    CHECK_EQ_U64(test, page_ask_in_log(MCP_PRESS_ASKED), 1);
}

CTEST_SUITE("clubd_page_press_ask_edge",
            {"person_waiting_keeps_question_open", t_person_waiting_keeps_question_open},
            {"full_book_keeps_question_open", t_full_book_keeps_question_open},
            {"special_signs_and_cyrillic_roundtrip_as_sound_json", t_special_signs_and_cyrillic_roundtrip_as_sound_json},
            {"missing_and_unseen_posts_return_identical_bytes", t_missing_and_unseen_posts_return_identical_bytes},
            {"a_bad_hash_and_a_planned_post_are_refused", t_a_bad_hash_and_a_planned_post_are_refused},
            {"a_text_the_channel_takes_is_asked_whole", t_a_text_the_channel_takes_is_asked_whole},
            {"random_failure_refuses_without_opening_question", t_random_failure_refuses_without_opening_question},
            {"push_failure_after_yes_reports_unknown_and_consumes_question", t_push_failure_after_yes_reports_unknown_and_consumes_question},
            {"a_page_of_another_person_neither_asks_nor_says_yes", t_a_page_of_another_person_neither_asks_nor_says_yes})
