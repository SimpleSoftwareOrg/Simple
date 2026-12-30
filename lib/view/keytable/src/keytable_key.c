#include "lib/base/core/narrow.h"
#include "lib/view/keytable/src/keytable_internal.h"

enum { HOLDS = 3, HOLD_WORDS = 4, KEY_WORDS = 2, NAMED = KEYTABLE_F12 - KEYTABLE_ENTER + 1 };

static const char *const holds[HOLDS * HOLD_WORDS] = {"Ctrl", "Control", "Command", "Cmd", "Alt", "Option", NULL, NULL, "Shift"};

static const char *const named[NAMED * KEY_WORDS] = {
    "Enter", "Return", "Escape", "Esc", "Tab",      NULL, "Space",  NULL, "Backspace", NULL, "Delete", NULL, "Insert", NULL,
    "Home",  NULL,     "End",    NULL,  "PageUp",   NULL, "PageDown", NULL, "Up",      NULL, "Down",   NULL, "Left",   NULL,
    "Right", NULL,     "F1",     NULL,  "F2",       NULL, "F3",     NULL, "F4",        NULL, "F5",     NULL, "F6",     NULL,
    "F7",    NULL,     "F8",     NULL,  "F9",       NULL, "F10",    NULL, "F11",       NULL, "F12",
};

static uint32_t large(char sign) {
    uint32_t code = (uint8_t)sign;
    return code >= 'a' && code <= 'z' ? code - ('a' - 'A') : code;
}

static bool is_word(core_str_t text, const char *word) {
    core_str_t wanted = core_str_from_cstr(word);
    if (text.len == 0 || text.len != wanted.len) return false;
    for (size_t index = 0; index < text.len; index++) {
        if (large(text.ptr[index]) != large(wanted.ptr[index])) return false;
    }
    return true;
}

static uint32_t find_word(core_str_t text, const char *const *words, uint32_t count) {
    uint32_t place = 0;
    while (place < count && !is_word(text, words[place])) place++;
    return place;
}

static bool is_letter(uint32_t code) {
    return code >= 'A' && code <= 'Z';
}

static bool is_visible(uint32_t code) {
    return code > ' ' && code <= '~';
}

static uint32_t code_of(core_str_t word) {
    uint32_t place = find_word(word, named, NAMED * KEY_WORDS);
    if (place < NAMED * KEY_WORDS) return KEYTABLE_ENTER + place / KEY_WORDS;
    if (is_word(word, "Plus")) return '+';
    return word.len == 1 && is_visible(large(word.ptr[0])) ? large(word.ptr[0]) : 0;
}

keytable_rc keytable_read(core_str_t text, keytable_key *key) {
    core_str_t word;
    uint32_t held = 0;
    uint32_t code;
    *key = (keytable_key){0};
    while (core_str_split_once(text, core_str_from_cstr("+"), &word, &text)) {
        uint32_t place = find_word(word, holds, HOLDS * HOLD_WORDS);
        uint32_t hold = 1u << (place / HOLD_WORDS);
        if (place == HOLDS * HOLD_WORDS || (held & hold) != 0) return KEYTABLE_KEY;
        held |= hold;
    }
    code = code_of(word);
    if (code == 0) return KEYTABLE_KEY;
    if ((held & KEYTABLE_SHIFT) != 0 && is_visible(code) && !is_letter(code)) return KEYTABLE_SIGN;
    if (!core_narrow_u8(held, &key->hold) || !core_narrow_u8(code, &key->code)) return KEYTABLE_KEY;
    return KEYTABLE_OK;
}

static core_str_t word_of(const keytable_key *key, char *sign) {
    if (key->code >= KEYTABLE_ENTER && key->code <= KEYTABLE_F12) return core_str_from_cstr(named[(key->code - KEYTABLE_ENTER) * KEY_WORDS]);
    if (key->code == '+') return core_str_from_cstr("Plus");
    *sign = (char)key->code;
    return (core_str_t){sign, is_visible(key->code) ? 1u : 0u};
}

bool keytable_write(keytable_key key, core_buf_t *text) {
    char sign = '\0';
    core_str_t word = word_of(&key, &sign);
    if (word.len == 0) return false;
    for (uint32_t hold = 0; hold < HOLDS; hold++) {
        if ((key.hold & 1u << hold) == 0) continue;
        core_buf_put_str(text, core_str_from_cstr(holds[hold * HOLD_WORDS]));
        core_buf_put_char(text, '+');
    }
    core_buf_put_str(text, word);
    return !core_buf_overflow(text);
}

bool keytable_is_typed(keytable_key key) {
    return (key.hold & (KEYTABLE_CTRL | KEYTABLE_ALT)) == 0 && (is_visible(key.code) || key.code == KEYTABLE_SPACE);
}

bool keytable_same(keytable_key left, keytable_key right) {
    return left.hold == right.hold && left.code == right.code;
}
