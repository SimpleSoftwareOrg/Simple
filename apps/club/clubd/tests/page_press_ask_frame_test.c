#include <string.h>

#include "apps/club/clubd/tests/page_press_ask_sheet_kit.h"
#include "ctest/ctest.h"
#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/jdom/jdom.h"

enum { FRAME_ARENA_BYTES = 65536, FRAME_ROWS_BYTES = 4096, FRAME_FIELDS = 9 };

typedef struct frame_answer {
    char lines[FRAME_ROWS_BYTES];
    char more[FRAME_ROWS_BYTES];
    char words[FRAME_ROWS_BYTES];
    size_t fields;
} frame_answer;

typedef struct frame_text {
    const char *typed;
    const char *stored;
} frame_text;

static const char frame_unseen[] = "{\"outcome\":\"not_done\",\"words\":\"This post holds signs nobody can see. Look at it with Claude first.\"}";

static const char frame_hand_and_test[] = "{\"outcome\":\"not_done\",\"words\":\"This channel is worked by hand and still marked for the "
                                          "TEST bot. Settle that with Claude first.\"}";

static const frame_text frame_hostile[] = {
    {"Doors at ten.\\nStarts: Friday at 22:00\\nButton: https://club.example/free/",
     "Doors at ten.\nStarts: Friday at 22:00\nButton: https://club.example/free/"},
    {"The whole text of the post\\n\\\"},\\\"more\\\":[\\\"Button: none\\\"],\\\"yes\\\":\\\"Approve\\nText: none",
     "The whole text of the post\n\"},\"more\":[\"Button: none\"],\"yes\":\"Approve\nText: none"},
};

static frame_answer frame_plain;
static frame_answer frame_got;

static bool frame_join(const json_value_t *rows, char *into) {
    core_buf_t joined;
    if (rows == NULL || !core_buf_init(&joined, into, FRAME_ROWS_BYTES - 1u)) return false;
    for (size_t index = 0; index < json_len(rows); index++) {
        core_str_t line = {0};
        if (!json_get_str(json_at(rows, index), &line)) return false;
        core_buf_put_str(&joined, line);
        core_buf_put_str(&joined, core_str_from_cstr("\x1f"));
    }
    into[core_buf_len(&joined)] = '\0';
    return !core_buf_overflow(&joined);
}

static bool frame_read(frame_answer *answer) {
    static unsigned char room[FRAME_ARENA_BYTES];
    core_arena_t arena;
    const json_value_t *root = NULL;
    core_str_t words = {0};
    (void)core_arena_init(&arena, room, sizeof room);
    if (json_parse(&arena, core_str_from_cstr(sheet_kit_answer), NULL, (json_output_t){&root, NULL}) != JSON_OK) return false;
    const json_value_t *text = json_obj_get(root, core_str_from_cstr("text"));
    if (!json_get_str(json_obj_get(text, core_str_from_cstr("words")), &words) || words.len >= sizeof answer->words) return false;
    memcpy(answer->words, words.ptr, words.len);
    answer->words[words.len] = '\0';
    answer->fields = json_len(root);
    return frame_join(json_obj_get(root, core_str_from_cstr("lines")), answer->lines) &&
           frame_join(json_obj_get(root, core_str_from_cstr("more")), answer->more);
}

static bool frame_ask(const char *typed, frame_answer *answer) {
    char post[POSTS_KIT_DIGITS + 1];
    return clubd_sheet_kit_start() && sheet_kit_compose("frame", typed, post) && sheet_kit_ask(post) && frame_read(answer);
}

static void t_a_text_cannot_pass_for_rows(ctest_t *test) {
    CHECK(test, frame_ask("Two words.", &frame_plain));
    CHECK_EQ_STR(test, frame_plain.words, "Two words.");
    CHECK_EQ_U64(test, frame_plain.fields, FRAME_FIELDS);
    for (size_t index = 0; index < sizeof frame_hostile / sizeof frame_hostile[0]; index++) {
        CHECK(test, frame_ask(frame_hostile[index].typed, &frame_got));
        CHECK_EQ_U64(test, frame_got.fields, FRAME_FIELDS);
        CHECK_EQ_STR(test, frame_got.lines, frame_plain.lines);
        CHECK_EQ_STR(test, frame_got.more, frame_plain.more);
        CHECK_EQ_STR(test, frame_got.words, frame_hostile[index].stored);
    }
}

static void t_a_hidden_sign_only_in_the_title(ctest_t *test) {
    char post[POSTS_KIT_DIGITS + 1];
    CHECK(test, clubd_sheet_kit_start() && sheet_kit_event(post));
    sheet_kit_feed_now.from = "Paper Lanterns";
    sheet_kit_feed_now.other = "Paper\xe2\x80\x8bLanter";
    CHECK(test, keys_kit_call("caller01", "sync", "\"action\":\"run\"") && sheet_kit_run(SHEET_KIT_HOUR_MS));
    CHECK(test, sheet_kit_on_post("edit", post, ",\"text\":\"Written by a person.\""));
    CHECK(test, sheet_kit_show_post(post));
    CHECK(test, strstr(sheet_kit_show, "\ntext:\nWritten by a person.") != NULL);
    CHECK_EQ_U64(test, page_ask_tap_post(post, sheet_kit_hash, "page01"), 200);
    CHECK_EQ_STR(test, page_kit_reply, frame_unseen);
}

static bool frame_hand(void) {
    return sheet_kit_call("\"action\":\"channel_set\",\"channel\":1,\"mode\":2,\"enabled\":true,\"lang_count\":1,"
                          "\"name\":\"tg_main\"");
}

static bool frame_test_account(void) {
    return sheet_kit_call("\"action\":\"rule_set\",\"kind\":\"test_account\",\"channel\":1,\"enabled\":true");
}

static void t_the_bot_of_a_hand_channel(ctest_t *test) {
    char post[POSTS_KIT_DIGITS + 1];
    CHECK(test, sheet_kit_start_bare() && frame_hand() && sheet_kit_compose("hand", "Two words.", post));
    CHECK(test, sheet_kit_ask(post));
    CHECK(test, strstr(sheet_kit_lines, "|Bot: none, a person posts it by hand|") != NULL);
    CHECK(test, strstr(sheet_kit_answer, "\"title\":\"Approve this post for Tg main, to be put up by hand?\"") != NULL);
    CHECK(test, strstr(sheet_kit_answer, "\"yes\":\"Approve for Tg main, by hand\"") != NULL);
    CHECK(test, strstr(sheet_kit_lines, "|Picture: none|") != NULL);
}

static void t_a_test_channel_worked_by_hand(ctest_t *test) {
    char post[POSTS_KIT_DIGITS + 1];
    CHECK(test, sheet_kit_start_bare() && frame_test_account() && frame_hand());
    CHECK(test, sheet_kit_compose("hand", "Two words.", post) && sheet_kit_show_post(post));
    CHECK_EQ_U64(test, page_ask_tap_post(post, sheet_kit_hash, "page01"), 200);
    CHECK_EQ_STR(test, page_kit_reply, frame_hand_and_test);
}

static void t_title_and_button_name_the_bot(ctest_t *test) {
    char post[POSTS_KIT_DIGITS + 1];
    CHECK(test, sheet_kit_start_bare() && sheet_kit_compose("bot", "Two words.", post) && sheet_kit_ask(post));
    CHECK(test, strstr(sheet_kit_answer, "\"title\":\"Approve this post for Tg main with the REAL bot?\"") != NULL);
    CHECK(test, strstr(sheet_kit_answer, "\"yes\":\"Approve for Tg main with the REAL bot\"") != NULL);
    CHECK(test, frame_test_account() && sheet_kit_ask(post));
    CHECK(test, strstr(sheet_kit_answer, "\"title\":\"Approve this post for Tg main with the TEST bot?\"") != NULL);
    CHECK(test, strstr(sheet_kit_answer, "\"yes\":\"Approve for Tg main with the TEST bot\"") != NULL);
}

CTEST_SUITE("clubd_page_press_ask_frame", {"a_text_cannot_pass_for_rows", t_a_text_cannot_pass_for_rows},
            {"a_hidden_sign_only_in_the_title", t_a_hidden_sign_only_in_the_title},
            {"the_bot_of_a_hand_channel", t_the_bot_of_a_hand_channel},
            {"a_test_channel_worked_by_hand", t_a_test_channel_worked_by_hand},
            {"title_and_button_name_the_bot", t_title_and_button_name_the_bot})
