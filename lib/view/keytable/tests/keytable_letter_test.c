#include "ctest/ctest.h"
#include "lib/view/keytable/tests/keytable_kit.h"

enum { FIRST_SIGN = '!', LAST_SIGN = '~', LINE_ROOM = 32 };

typedef struct press {
    const char *key;
    bool final_may;
    bool again;
    uint8_t reserved[6];
} press;

static const press presses[] = {
    {"Shift+K", false, true, {0}},   {"Space", false, true, {0}},       {"Shift+Space", false, true, {0}},
    {"Enter", true, false, {0}},     {"Shift+Enter", true, false, {0}}, {"Ctrl+M", true, false, {0}},
    {"Ctrl+Alt+K", true, false, {0}}, {"Alt+K", true, true, {0}},       {"Delete", true, true, {0}},
    {"F2", true, true, {0}},
};

static keytable_rc start_with(keytable *table, const char *key, keytable_kind kind) {
    uint32_t which = 0;
    static keytable_action action;
    action = (keytable_action){.name = "stop", .key = key, .kind = kind};
    return keytable_start(table, &action, 1, &which);
}

static keytable_rc change_to(keytable *table, const char *key) {
    char bytes[LINE_ROOM];
    core_buf_t line;
    uint32_t which = 0;
    if (keytable_kit_start(table) == NULL || !core_buf_init(&line, bytes, sizeof bytes)) return KEYTABLE_NAME;
    core_buf_put_str(&line, core_str_from_cstr("key stop "));
    core_buf_put_str(&line, core_str_from_cstr(key));
    return keytable_kit_change(table, core_buf_cstr(&line), &which);
}

static void t_a_letter_never_does_what_cannot_be_undone(ctest_t *test) {
    static keytable table;
    for (uint8_t code = FIRST_SIGN; code <= LAST_SIGN; code++) {
        const char *key = keytable_kit_write((keytable_key){.code = code});
        CHECK_EQ_I64(test, start_with(&table, key, KEYTABLE_MOVES), KEYTABLE_OK);
        CHECK_EQ_I64(test, start_with(&table, key, KEYTABLE_FINAL), KEYTABLE_LETTER);
        CHECK_EQ_I64(test, change_to(&table, key), KEYTABLE_LETTER);
    }
}

static bool asks_again(const keytable *table, const char *key) {
    keytable_row row;
    return keytable_find(table, (core_str_t){0}, keytable_kit_key(key), &row) && row.again;
}

static void t_acting_needs_enter_or_ctrl_or_a_second_press(ctest_t *test) {
    static keytable table;
    for (uint32_t row = 0; row < sizeof presses / sizeof presses[0]; row++) {
        const press *now = &presses[row];
        keytable_rc wanted = now->final_may ? KEYTABLE_OK : KEYTABLE_LETTER;
        CHECK_EQ_I64(test, change_to(&table, now->key), wanted);
        CHECK_EQ_I64(test, start_with(&table, now->key, KEYTABLE_FINAL), wanted);
        CHECK(test, asks_again(&table, now->key) == (now->final_may && now->again));
        CHECK_EQ_I64(test, start_with(&table, now->key, KEYTABLE_ACTS), KEYTABLE_OK);
        CHECK(test, asks_again(&table, now->key) == now->again);
        CHECK_EQ_I64(test, start_with(&table, now->key, KEYTABLE_MOVES), KEYTABLE_OK);
        CHECK(test, !asks_again(&table, now->key));
    }
}

CTEST_SUITE("keytable_letter", {"a_letter_never_does_what_cannot_be_undone", t_a_letter_never_does_what_cannot_be_undone},
            {"acting_needs_enter_or_ctrl_or_a_second_press", t_acting_needs_enter_or_ctrl_or_a_second_press})
