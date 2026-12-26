#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/view/keytable/tests/keytable_kit.h"

enum { PIECES = 16, LINE_BYTES = 128, WORDS_OF_A_CHANGE = 4, TEXT_BYTES = 32 };

static const char *const names[PIECES] = {"find", "fresh", "next", "open_it", "approve", "send_back", "discard", "stop",
                                          "find", "fresh", "next", "open_it", "approve", "send_back", "standard", ""};
static const char *const holds[PIECES] = {"", "", "", "", "", "", "Ctrl+", "Ctrl+", "Command+",
                                          "Alt+", "Shift+", "Ctrl+Shift+", "Ctrl+Alt+", "Shift+Alt+", "Ctrl+Cmd+", "+"};
static const char *const words[PIECES] = {"a", "B", "J", "n", "K", "W", "1", "?", "Enter", "Delete", "Up", "F11", "Tab", "off", "standard", "Plus"};

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds_true) {
    if (!holds_true) abort();
}

static bool same_key(keytable_key left, keytable_key right) {
    return left.hold == right.hold && left.code == right.code;
}

static void check_action(const keytable *table, uint32_t action) {
    core_str_t panel = core_str_from_cstr(keytable_kit_actions[action].place);
    keytable_key key = table->keys[action];
    char bytes[TEXT_BYTES];
    core_buf_t text;
    keytable_key again;
    keytable_row row;
    if (key.code == 0) return;
    require(keytable_find(table, panel, key, &row) && row.action == action);
    require(keytable_kit_actions[action].kind != KEYTABLE_FINAL || key.code >= KEYTABLE_ENTER || (key.hold & (KEYTABLE_CTRL | KEYTABLE_ALT)) != 0);
    require(core_buf_init(&text, bytes, sizeof bytes) && keytable_write(key, &text));
    require(keytable_read(core_buf_str(&text), &again) == KEYTABLE_OK && same_key(key, again));
}

static void check(keytable *table, core_str_t line) {
    static keytable before;
    uint32_t which = UINT32_MAX;
    before = *table;
    if (keytable_change(table, line, &which) != KEYTABLE_OK) require(memcmp(table, &before, sizeof before) == 0);
    require(which <= KEYTABLE_NONE);
    for (uint32_t action = 0; action < KEYTABLE_KIT_ACTIONS; action++) check_action(table, action);
}

static void check_pieces(keytable *table, const uint8_t *data) {
    char bytes[LINE_BYTES];
    core_buf_t line;
    require(core_buf_init(&line, bytes, sizeof bytes));
    core_buf_put_str(&line, core_str_from_cstr(data[0] % PIECES == 0 ? "keys " : "key "));
    core_buf_put_str(&line, core_str_from_cstr(names[data[1] % PIECES]));
    if (data[0] % PIECES != 1) core_buf_put_char(&line, ' ');
    core_buf_put_str(&line, core_str_from_cstr(holds[data[2] % PIECES]));
    core_buf_put_str(&line, core_str_from_cstr(words[data[3] % PIECES]));
    check(table, core_buf_str(&line));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static keytable table;
    require(keytable_kit_start(&table) != NULL);
    check(&table, (core_str_t){.ptr = (const char *)data, .len = size});
    for (size_t start = 0; start + WORDS_OF_A_CHANGE <= size; start += WORDS_OF_A_CHANGE) check_pieces(&table, data + start);
    check(&table, core_str_from_cstr("key standard"));
    require(keytable_kit_is_standard(&table));
    return 0;
}
