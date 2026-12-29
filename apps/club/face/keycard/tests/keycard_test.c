#include "apps/club/face/keycard/keycard.h"

#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/jw/jw.h"

enum { KEYCARD_TEST_BYTES = 16384, KEYCARD_TEST_WORDS = 512 };

static unsigned char keycard_test_out[KEYCARD_TEST_BYTES];
static char keycard_test_json[KEYCARD_TEST_BYTES];
static char keycard_test_words[KEYCARD_TEST_WORDS];
static uint32_t keycard_test_bytes;

static void keycard_test_fill(rows *builder, const void *subject) {
    keycard_fill(builder, subject);
}

static core_str_t keycard_test_shown(void *context, uint8_t kind, core_str_t text) {
    (void)context;
    (void)kind;
    return text;
}

static const char *keycard_test_write(void) {
    rows_data data;
    rows_place place = {0};
    rows_words words = {.place = keycard_test_words, .capacity = sizeof keycard_test_words,
                        .shown = keycard_test_shown, .broken = core_str_from_cstr("?")};
    core_buf_t out;
    json_writer_t writer;
    memset(keycard_test_json, 0, sizeof keycard_test_json);
    if (!rows_data_open(&data, keycard_test_out, keycard_test_bytes, &keycard_table)) return "bad open";
    if (!core_buf_init(&out, keycard_test_json, sizeof keycard_test_json - 1u) || !json_w_init(&writer, &out)) return "bad buf";
    json_w_begin_array(&writer);
    while (rows_data_next(&data, &place)) (void)rows_data_write(&data, place, &words, &writer);
    json_w_end_array(&writer);
    return json_w_ok(&writer) ? keycard_test_json : "bad json";
}

static const char *keycard_test_run(const keycard_ask *ask) {
    rows_reply reply = {.fill = keycard_test_fill, .subject = ask};
    if (!rows_collect(&reply, keycard_test_out, sizeof keycard_test_out, &keycard_test_bytes)) return "bad out";
    return keycard_test_write();
}

static bool keycard_test_says(const keycard_ask *ask, const char *words) {
    return strstr(keycard_test_run(ask), words) != NULL;
}

static keycard_ask keycard_test_ask(keycard_state state, keycard_held held) {
    return (keycard_ask){.state = state, .held = {held, held, held}, .used = {false, true, false}, .linked = true};
}

static void t_keycard_table_is_sound(ctest_t *test) {
    CHECK(test, rows_table_sound(&keycard_table));
    CHECK(test, rows_table_told(&keycard_table));
}

static void t_keycard_no_picture_no_card(ctest_t *test) {
    keycard_ask ask = keycard_test_ask(KEYCARD_NOT_KNOWN, KEYCARD_HELD_NOT_KNOWN);
    CHECK_EQ_STR(test, keycard_test_run(&ask), "[]");
}

static void t_keycard_all_there_is_calm_and_never_on_the_evening(ctest_t *test) {
    keycard_ask ask = keycard_test_ask(KEYCARD_OPEN, KEYCARD_HELD_THERE);
    CHECK_EQ_STR(test, keycard_test_run(&ask), "[]");
    ask.show = KEYCARD_SHOW_FINE;
    CHECK(test, keycard_test_says(&ask, "All keys are there."));
    ask.held[0] = KEYCARD_HELD_NOT_KNOWN;
    CHECK(test, keycard_test_says(&ask, "Not every key has been looked at yet."));
    CHECK(test, !keycard_test_says(&ask, "\"unlock\":[{"));
    CHECK(test, !keycard_test_says(&ask, "Add the key"));
    ask.show = KEYCARD_SHOW_NOW;
    CHECK_EQ_STR(test, keycard_test_run(&ask), "[]");
}

static void t_keycard_one_missing_has_the_button(ctest_t *test) {
    keycard_ask ask = keycard_test_ask(KEYCARD_OPEN, KEYCARD_HELD_THERE);
    ask.held[2] = KEYCARD_HELD_MISSING;
    CHECK(test, keycard_test_says(&ask, "1 key is missing"));
    CHECK(test, keycard_test_says(&ask, "Posts to the Telegram staff group wait until it is added."));
    CHECK(test, keycard_test_says(&ask, "Add the key"));
    ask.show = KEYCARD_SHOW_FINE;
    CHECK_EQ_STR(test, keycard_test_run(&ask), "[]");
    ask.show = KEYCARD_SHOW_NOW;
    CHECK_EQ_STR(test, keycard_test_run(&ask), "[]");
    ask.used[2] = true;
    CHECK(test, keycard_test_says(&ask, "1 key is missing"));
}

static void t_keycard_all_missing_has_rows_and_no_button(ctest_t *test) {
    keycard_ask ask = keycard_test_ask(KEYCARD_OPEN, KEYCARD_HELD_MISSING);
    CHECK(test, keycard_test_says(&ask, "3 keys are missing"));
    CHECK(test, keycard_test_says(&ask, "Telegram, staff group"));
    CHECK(test, keycard_test_says(&ask, "\"Missing\"") && keycard_test_says(&ask, "\"Add\"") && !keycard_test_says(&ask, "Replace"));
    CHECK(test, !keycard_test_says(&ask, "Add the key"));
}

static void t_keycard_unusable_is_entered_again(ctest_t *test) {
    keycard_ask ask = keycard_test_ask(KEYCARD_OPEN, KEYCARD_HELD_THERE);
    ask.held[1] = KEYCARD_HELD_UNUSABLE;
    CHECK(test, keycard_test_says(&ask, "1 key must be entered again"));
    CHECK(test, keycard_test_says(&ask, "Enter the key again"));
    CHECK(test, keycard_test_says(&ask, "Not usable") && keycard_test_says(&ask, "\"Replace\""));
}

static void t_keycard_locked_has_unlock_and_no_key(ctest_t *test) {
    keycard_ask ask = keycard_test_ask(KEYCARD_LOCKED, KEYCARD_HELD_NOT_KNOWN);
    CHECK(test, keycard_test_says(&ask, "The keys are locked"));
    CHECK(test, keycard_test_says(&ask, "\"unlock\":[{"));
    CHECK(test, !keycard_test_says(&ask, "Telegram"));
    ask.linked = false;
    CHECK(test, !keycard_test_says(&ask, "\"unlock\":[{"));
    ask.show = KEYCARD_SHOW_NOW;
    ask.used[1] = false;
    CHECK_EQ_STR(test, keycard_test_run(&ask), "[]");
}

static void t_keycard_away_has_no_button(ctest_t *test) {
    keycard_ask ask = keycard_test_ask(KEYCARD_AWAY, KEYCARD_HELD_NOT_KNOWN);
    CHECK(test, keycard_test_says(&ask, "The keys cannot be reached"));
    CHECK(test, !keycard_test_says(&ask, "\"unlock\":[{"));
    ask.state = KEYCARD_REFUSES;
    CHECK(test, keycard_test_says(&ask, "Ask whoever set it up."));
}

static void t_keycard_without_an_address_the_rows_are_lines(ctest_t *test) {
    keycard_ask ask = keycard_test_ask(KEYCARD_OPEN, KEYCARD_HELD_MISSING);
    ask.linked = false;
    CHECK(test, keycard_test_says(&ask, "Telegram: key missing"));
    CHECK(test, !keycard_test_says(&ask, "Add the key"));
}

static void t_keycard_a_refused_name_has_no_button(ctest_t *test) {
    keycard_ask ask = keycard_test_ask(KEYCARD_OPEN, KEYCARD_HELD_THERE);
    ask.held[1] = KEYCARD_HELD_REFUSED;
    CHECK(test, keycard_test_says(&ask, "The keys need a look"));
    CHECK(test, keycard_test_says(&ask, "Telegram: the set-up needs a look"));
    CHECK(test, !keycard_test_says(&ask, "Add the key"));
    ask.show = KEYCARD_SHOW_NOW;
    CHECK(test, keycard_test_says(&ask, "The keys need a look"));
}

CTEST_SUITE("keycard",
            {"table_is_sound", t_keycard_table_is_sound},
           {"no_picture_no_card", t_keycard_no_picture_no_card},
           {"all_there_is_calm", t_keycard_all_there_is_calm_and_never_on_the_evening},
           {"one_missing_has_the_button", t_keycard_one_missing_has_the_button},
           {"all_missing_has_rows", t_keycard_all_missing_has_rows_and_no_button},
           {"unusable_is_entered_again", t_keycard_unusable_is_entered_again},
           {"locked_has_unlock", t_keycard_locked_has_unlock_and_no_key},
           {"away_has_no_button", t_keycard_away_has_no_button},
           {"without_an_address", t_keycard_without_an_address_the_rows_are_lines},
            {"a_refused_name_has_no_button", t_keycard_a_refused_name_has_no_button})
