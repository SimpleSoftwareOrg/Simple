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

static void keycard_test_all(ctest_t *test, const keycard_ask *ask, const char *const *words, size_t count) {
    for (size_t index = 0; index < count; index++) {
        bool absent = words[index][0] == '!';
        const char *word = absent ? words[index] + 1 : words[index];
        CHECK_EQ_STR(test, keycard_test_says(ask, word) == absent ? words[index] : "", "");
    }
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
    CHECK(test, keycard_test_says(&ask, "\"3 keys there\""));
    CHECK(test, keycard_test_says(&ask, "Open the key store") && keycard_go(&ask) == KEYCARD_GO_KEYS);
    CHECK(test, !keycard_test_says(&ask, " keys there.") && !keycard_test_says(&ask, "add the key"));
    ask.held[0] = KEYCARD_HELD_NOT_KNOWN;
    CHECK(test, keycard_test_says(&ask, "Not every key has been looked at yet."));
    ask.show = KEYCARD_SHOW_NOW;
    CHECK_EQ_STR(test, keycard_test_run(&ask), "[]");
    CHECK_EQ_U64(test, keycard_go(&ask), KEYCARD_GO_NOWHERE);
}

static void t_keycard_one_missing_has_its_row_and_the_others_one_line(ctest_t *test) {
    static const char *const words[] = {"1 key is missing", "No messages to the Telegram staff group until it is added.",
                                        "Telegram, staff group: add the key", "2 keys there.", "!Add the key"};
    keycard_ask ask = keycard_test_ask(KEYCARD_OPEN, KEYCARD_HELD_THERE);
    ask.held[2] = KEYCARD_HELD_MISSING;
    keycard_test_all(test, &ask, words, sizeof words / sizeof words[0]);
    CHECK(test, keycard_adds(&ask, 2) && !keycard_adds(&ask, 1));
    CHECK(test, !keycard_adds(&ask, KEYCARD_KEYS));
    CHECK_EQ_U64(test, keycard_go(&ask), KEYCARD_GO_NOWHERE);
    ask.show = KEYCARD_SHOW_FINE;
    CHECK_EQ_STR(test, keycard_test_run(&ask), "[]");
}

static void t_keycard_the_evening_has_one_button_and_no_rows(ctest_t *test) {
    static const char *const words[] = {"1 key is missing", "Add the key", "!keys there", "!: add the key"};
    keycard_ask ask = keycard_test_ask(KEYCARD_OPEN, KEYCARD_HELD_THERE);
    ask.held[2] = KEYCARD_HELD_MISSING;
    ask.show = KEYCARD_SHOW_NOW;
    CHECK_EQ_STR(test, keycard_test_run(&ask), "[]");
    ask.used[2] = true;
    keycard_test_all(test, &ask, words, sizeof words / sizeof words[0]);
    CHECK_EQ_U64(test, keycard_go(&ask), KEYCARD_GO_KEY + 2);
}

static void t_keycard_the_evening_names_only_keys_in_use(ctest_t *test) {
    keycard_ask ask = keycard_test_ask(KEYCARD_OPEN, KEYCARD_HELD_MISSING);
    ask.show = KEYCARD_SHOW_NOW;
    CHECK(test, keycard_test_says(&ask, "1 key is missing") && keycard_test_says(&ask, "Posts to Telegram wait until it is added."));
    ask.used[2] = true;
    CHECK(test, keycard_test_says(&ask, "2 keys are missing") && keycard_test_says(&ask, "Add the first key"));
    CHECK(test, keycard_test_says(&ask, "Posts to Telegram wait until then. No messages to the Telegram staff group until then."));
    CHECK_EQ_U64(test, keycard_go(&ask), KEYCARD_GO_KEY + 1);
}

static void t_keycard_says_how_late_a_post_still_goes(ctest_t *test) {
    keycard_ask ask = keycard_test_ask(KEYCARD_OPEN, KEYCARD_HELD_MISSING);
    ask.show = KEYCARD_SHOW_NOW;
    ask.late_limit_s = 21600u;
    CHECK(test, keycard_test_says(&ask, "wait until it is added. Posts up to 6 hours late then go out at once."));
    ask.late_limit_s = 3600u;
    CHECK(test, keycard_test_says(&ask, "Posts up to 1 hour late then go out at once."));
    ask.late_limit_s = 5400u;
    CHECK(test, keycard_test_says(&ask, "Posts up to 90 minutes late then go out at once."));
    ask.used[1] = false;
    ask.used[2] = true;
    CHECK(test, keycard_test_says(&ask, "staff group until it is added.") && !keycard_test_says(&ask, " late then go out"));
}

static void t_keycard_promises_nothing_for_a_channel_that_is_off(ctest_t *test) {
    keycard_ask ask = keycard_test_ask(KEYCARD_OPEN, KEYCARD_HELD_MISSING);
    ask.show = KEYCARD_SHOW_NOW;
    ask.late_limit_s = 21600u;
    ask.off[1] = KEYCARD_OFF_ALL;
    CHECK(test, keycard_test_says(&ask, "\"Posts to Telegram wait until it is added. The channel stays off until a person switches it on.\""));
    ask.off[1] = KEYCARD_OFF_SOME;
    CHECK(test, keycard_test_says(&ask, "go out at once. A channel that is off stays off until a person switches it on.\""));
    ask.show = KEYCARD_SHOW_WRONG;
    ask.off[0] = KEYCARD_OFF_ALL;
    ask.off[1] = KEYCARD_OFF_NONE;
    CHECK(test, keycard_test_says(&ask, "go out at once. A channel that is off stays off until a person switches it on. "
                                        "No messages to the Telegram staff group until then.\""));
    ask.off[1] = KEYCARD_OFF_ALL;
    CHECK(test, keycard_test_says(&ask, "wait until then. Each channel stays off until a person switches it on. No messages"));
}

static void t_keycard_all_missing_has_three_rows(ctest_t *test) {
    keycard_ask ask = keycard_test_ask(KEYCARD_OPEN, KEYCARD_HELD_MISSING);
    CHECK(test, keycard_test_says(&ask, "3 keys are missing"));
    CHECK(test, keycard_test_says(&ask, "Posts to Telegram and the Telegram test channel wait until then."));
    CHECK(test, keycard_test_says(&ask, "No messages to the Telegram staff group until then."));
    CHECK(test, keycard_test_says(&ask, "Telegram: add the key") && keycard_test_says(&ask, "Telegram, test: add the key"));
    CHECK(test, !keycard_test_says(&ask, "Replace") && keycard_test_says(&ask, "No key is there yet."));
}

static void t_keycard_unusable_is_entered_again(ctest_t *test) {
    keycard_ask ask = keycard_test_ask(KEYCARD_OPEN, KEYCARD_HELD_THERE);
    ask.held[1] = KEYCARD_HELD_UNUSABLE;
    CHECK(test, keycard_test_says(&ask, "1 key must be entered again"));
    CHECK(test, keycard_test_says(&ask, "Telegram: enter the key again"));
    ask.show = KEYCARD_SHOW_NOW;
    CHECK(test, keycard_test_says(&ask, "Enter the key again"));
}

static void t_keycard_locked_has_unlock_and_no_key(ctest_t *test) {
    keycard_ask ask = keycard_test_ask(KEYCARD_LOCKED, KEYCARD_HELD_NOT_KNOWN);
    CHECK(test, keycard_test_says(&ask, "The keys are locked"));
    CHECK(test, keycard_test_says(&ask, "\"Unlock\"") && keycard_go(&ask) == KEYCARD_GO_UNLOCK);
    CHECK(test, !keycard_test_says(&ask, "Telegram") && keycard_test_says(&ask, "\"Posts that need a key wait.\""));
    CHECK(test, keycard_test_says(&ask, "\"Everything else works.\""));
    ask.linked = false;
    CHECK(test, !keycard_test_says(&ask, "\"Unlock\"") && keycard_go(&ask) == KEYCARD_GO_NOWHERE);
    ask.show = KEYCARD_SHOW_NOW;
    ask.used[1] = false;
    CHECK_EQ_STR(test, keycard_test_run(&ask), "[]");
}

static void t_keycard_away_has_no_button(ctest_t *test) {
    keycard_ask ask = keycard_test_ask(KEYCARD_AWAY, KEYCARD_HELD_NOT_KNOWN);
    CHECK(test, keycard_test_says(&ask, "The keys cannot be reached"));
    CHECK(test, !keycard_test_says(&ask, "\"Unlock\"") && keycard_go(&ask) == KEYCARD_GO_NOWHERE);
    ask.state = KEYCARD_REFUSES;
    CHECK(test, keycard_test_says(&ask, "Ask whoever set it up."));
}

static void t_keycard_without_an_address_the_rows_are_lines(ctest_t *test) {
    keycard_ask ask = keycard_test_ask(KEYCARD_OPEN, KEYCARD_HELD_MISSING);
    ask.linked = false;
    CHECK(test, keycard_test_says(&ask, "Telegram: key missing"));
    CHECK(test, !keycard_test_says(&ask, "dd the key") && !keycard_adds(&ask, 1));
}

static void t_keycard_a_refused_name_has_no_button(ctest_t *test) {
    keycard_ask ask = keycard_test_ask(KEYCARD_OPEN, KEYCARD_HELD_THERE);
    ask.held[1] = KEYCARD_HELD_REFUSED;
    CHECK(test, keycard_test_says(&ask, "The keys need a look"));
    CHECK(test, keycard_test_says(&ask, "Telegram: the set-up needs a look"));
    CHECK(test, !keycard_test_says(&ask, "dd the key") && keycard_test_says(&ask, "2 keys there"));
    ask.show = KEYCARD_SHOW_NOW;
    CHECK(test, keycard_test_says(&ask, "The keys need a look"));
}

CTEST_SUITE("keycard",
            {"table_is_sound", t_keycard_table_is_sound},
            {"no_picture_no_card", t_keycard_no_picture_no_card},
            {"all_there_is_calm", t_keycard_all_there_is_calm_and_never_on_the_evening},
            {"one_missing_has_its_row", t_keycard_one_missing_has_its_row_and_the_others_one_line},
            {"the_evening_has_one_button", t_keycard_the_evening_has_one_button_and_no_rows},
            {"the_evening_names_only_keys_in_use", t_keycard_the_evening_names_only_keys_in_use},
            {"says_how_late_a_post_still_goes", t_keycard_says_how_late_a_post_still_goes},
            {"promises_nothing_for_a_channel_that_is_off", t_keycard_promises_nothing_for_a_channel_that_is_off},
            {"all_missing_has_three_rows", t_keycard_all_missing_has_three_rows},
            {"unusable_is_entered_again", t_keycard_unusable_is_entered_again},
            {"locked_has_unlock", t_keycard_locked_has_unlock_and_no_key},
            {"away_has_no_button", t_keycard_away_has_no_button},
            {"without_an_address", t_keycard_without_an_address_the_rows_are_lines},
            {"a_refused_name_has_no_button", t_keycard_a_refused_name_has_no_button})
