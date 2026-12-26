#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/keytable/tests/keytable_kit.h"

enum { NO_CODE_AFTER = 160, BUTTONS_HELD = 8, SMALL_ROOM = 5 };

typedef struct spelling {
    const char *typed;
    const char *written;
} spelling;

static const spelling spellings[] = {
    {"Command+Enter", "Ctrl+Enter"}, {"Cmd+Enter", "Ctrl+Enter"},
    {"Control+Enter", "Ctrl+Enter"}, {"Ctrl+Return", "Ctrl+Enter"},
    {"Option+1", "Alt+1"},           {"shift+alt+ctrl+k", "Ctrl+Alt+Shift+K"},
    {"Command+Option+up", "Ctrl+Alt+Up"}, {"COMMAND+k", "Ctrl+K"},
    {"n", "N"},                      {"Shift+n", "Shift+N"},
    {"?", "?"},                      {"!", "!"},
    {"~", "~"},                      {"Ctrl+0", "Ctrl+0"},
    {"Ctrl+plus", "Ctrl+Plus"},      {"space", "Space"},
    {"Shift+Space", "Shift+Space"},  {"Esc", "Escape"},
    {"Shift+F10", "Shift+F10"},      {"F12", "F12"},
    {"a", "A"},                      {"z", "Z"},
};

static const char *const no_keys[] = {"",       "+",      "Ctrl",      "Ctrl+",    "Ctrl++",       "+K",  "Ctrl+Ctrl+K", "Ctrl+Command+K",
                                      "Hyper+K", "Ctrl+KK", "F13",      "F0",       "Ctrl+Entre",   " ",   "\t",          "\x7f",
                                      "\xd0\x9a", "\xe9", "K+Ctrl",    "Ctrl + K", "Shift+Shift+K", "Alt+Option+K"};

static const char *const shifted[] = {"Shift+1", "Shift+?", "Shift+Plus", "Ctrl+Shift+9", "Alt+Shift+/", "Shift+~"};

static void t_other_words_are_the_same_key(ctest_t *test) {
    for (uint32_t row = 0; row < sizeof spellings / sizeof spellings[0]; row++) {
        CHECK_EQ_STR(test, keytable_kit_write(keytable_kit_key(spellings[row].typed)), spellings[row].written);
    }
}

static void t_a_word_that_is_no_key(ctest_t *test) {
    for (uint32_t row = 0; row < sizeof no_keys / sizeof no_keys[0]; row++) {
        keytable_key key = {KEYTABLE_CTRL, 'K'};
        CHECK_EQ_I64(test, keytable_read(core_str_from_cstr(no_keys[row]), &key), KEYTABLE_KEY);
        CHECK_EQ_U64(test, key.code + key.hold, 0);
    }
}

static void t_shift_does_not_stand_before_a_sign(ctest_t *test) {
    for (uint32_t row = 0; row < sizeof shifted / sizeof shifted[0]; row++) {
        keytable_key key = {KEYTABLE_CTRL, 'K'};
        CHECK_EQ_I64(test, keytable_read(core_str_from_cstr(shifted[row]), &key), KEYTABLE_SIGN);
        CHECK_EQ_U64(test, key.code + key.hold, 0);
    }
}

static uint32_t check_code(ctest_t *test, uint32_t code) {
    uint32_t good = 0;
    for (uint32_t hold = 0; hold < BUTTONS_HELD; hold++) {
        keytable_key key = {.hold = hold & UINT8_MAX, .code = code & UINT8_MAX};
        keytable_key again = {0};
        const char *text = keytable_kit_write(key);
        if (strcmp(text, "none") == 0) continue;
        if (keytable_read(core_str_from_cstr(text), &again) != KEYTABLE_OK) continue;
        CHECK_EQ_U64(test, again.hold, key.hold);
        CHECK_EQ_U64(test, again.code, code >= 'a' && code <= 'z' ? code - 'a' + 'A' : code);
        good++;
    }
    return good;
}

static void t_every_key_reads_back(ctest_t *test) {
    uint32_t good = 0;
    for (uint32_t code = 0; code < NO_CODE_AFTER; code++) good += check_code(test, code);
    CHECK_EQ_U64(test, good, (26 + 26 + (KEYTABLE_F12 - KEYTABLE_ENTER + 1)) * BUTTONS_HELD + 42 * BUTTONS_HELD / 2);
}

static void t_what_cannot_be_written(ctest_t *test) {
    char bytes[SMALL_ROOM];
    core_buf_t text;
    CHECK_EQ_STR(test, keytable_kit_write((keytable_key){0}), "none");
    CHECK_EQ_STR(test, keytable_kit_write((keytable_key){KEYTABLE_CTRL, ' '}), "none");
    CHECK_EQ_STR(test, keytable_kit_write((keytable_key){0, 127}), "none");
    CHECK_EQ_STR(test, keytable_kit_write((keytable_key){0, KEYTABLE_F12 + 1}), "none");
    CHECK(test, core_buf_init(&text, bytes, sizeof bytes));
    CHECK(test, !keytable_write(keytable_kit_key("Ctrl+K"), &text));
}

CTEST_SUITE("keytable_key", {"other_words_are_the_same_key", t_other_words_are_the_same_key},
            {"a_word_that_is_no_key", t_a_word_that_is_no_key},
            {"shift_does_not_stand_before_a_sign", t_shift_does_not_stand_before_a_sign},
            {"every_key_reads_back", t_every_key_reads_back}, {"what_cannot_be_written", t_what_cannot_be_written})
