#include <stddef.h>

#include "lib/base/core/parse.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "lib/view/screenline/src/screenline_internal.h"

enum { COPY_FIRST = 2, COPY_LAST = 9, COPY_SIGN_BYTES = 2, COUNT_DIGITS = 10 };

static const char *const word_texts[] = {
    [SCREENLINE_MOVE] = "move",
    [SCREENLINE_ADD] = "add",
    [SCREENLINE_CLOSE] = "close",
    [SCREENLINE_SET] = "set",
    [SCREENLINE_SIZE] = "size",
    [SCREENLINE_TITLE] = "title",
    [SCREENLINE_NEW] = "new",
    [SCREENLINE_DROP] = "drop",
    [SCREENLINE_UNDO] = "undo",
    [SCREENLINE_STANDARD] = "standard",
    [SCREENLINE_ADOPT] = "adopt",
    [SCREENLINE_FROM] = "from",
    [SCREENLINE_WITH] = "with",
    [SCREENLINE_COLUMNS] = "columns",
    [SCREENLINE_ROWS] = "rows",
    [SCREENLINE_SORT] = "sort",
    [SCREENLINE_ONLY] = "only",
};

static const char *const later_words[] = {"left", "right", "into", "share"};

bool screenline_word_find(core_str_t word, uint8_t *found) {
    for (uint8_t index = SCREENLINE_MOVE; index <= SCREENLINE_ONLY; index++) {
        if (core_str_eq(word, core_str_from_cstr(word_texts[index]))) {
            *found = index;
            return true;
        }
    }
    return false;
}

core_str_t screenline_word_text(uint8_t word) {
    if (word < SCREENLINE_MOVE || word > SCREENLINE_ONLY) return (core_str_t){NULL, 0};
    return core_str_from_cstr(word_texts[word]);
}

bool screenline_word_later(core_str_t word) {
    for (size_t index = 0; index < sizeof later_words / sizeof later_words[0]; index++) {
        if (core_str_eq(word, core_str_from_cstr(later_words[index]))) return true;
    }
    return false;
}

bool screenline_take_word(core_str_t *rest, core_str_t *word) {
    core_str_t tail = {NULL, 0};
    if (rest->len == 0) return false;
    if (!core_str_split_once(*rest, core_str_from_cstr(" "), word, &tail)) *word = *rest;
    *rest = tail;
    return true;
}

static bool is_name_byte(unsigned char byte) {
    return (byte >= 'a' && byte <= 'z') || (byte >= '0' && byte <= '9') || byte == '_';
}

bool screenline_is_name(core_str_t text) {
    if (text.len == 0 || text.len > SCREENLINE_NAME_MAX) return false;
    unsigned char first = (unsigned char)text.ptr[0];
    if (first < 'a' || first > 'z') return false;
    for (size_t index = 1; index < text.len; index++) {
        if (!is_name_byte((unsigned char)text.ptr[index])) return false;
        if (text.ptr[index] == '_' && text.ptr[index - 1] == '_') return false;
    }
    return true;
}

static bool sline_is_value_byte(unsigned char byte) {
    bool letter = (byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z');
    return letter || (byte >= '0' && byte <= '9') || byte == '.' || byte == '_' || byte == '-';
}

bool screenline_is_value(core_str_t text) {
    if (text.len == 0 || text.len > SCREENLINE_VALUE_MAX) return false;
    for (size_t index = 0; index < text.len; index++) {
        if (!sline_is_value_byte((unsigned char)text.ptr[index])) return false;
    }
    return true;
}

bool screenline_is_source(core_str_t text) {
    core_str_t rest = text;
    core_str_t part = {NULL, 0};
    core_str_t tail = {NULL, 0};
    if (text.len > SCREENLINE_VALUE_MAX) return false;
    while (core_str_split_once(rest, core_str_from_cstr("."), &part, &tail)) {
        if (!screenline_is_name(part)) return false;
        rest = tail;
    }
    return screenline_is_name(rest);
}

bool screenline_is_count(core_str_t text, uint32_t *number) {
    uint64_t value = 0;
    if (text.len == 0 || text.len > COUNT_DIGITS || text.ptr[0] == '0') return false;
    if (!core_parse_u64(text, &value) || value > UINT32_MAX) return false;
    *number = value & UINT32_MAX;
    return true;
}

static bool sign_shows(const unsigned char *bytes, size_t length, size_t place, size_t size) {
    if (!json_utf8_hidden(bytes + place, size)) return true;
    return json_utf8_in_emoji(bytes, length, place);
}

static bool letters_fit(const unsigned char *bytes, size_t length) {
    size_t letters = 0;
    size_t place = 0;
    while (place < length) {
        size_t size = json_utf8_seq_len(bytes + place, length - place);
        if (size == 0 || core_ascii_control(bytes[place]) || !sign_shows(bytes, length, place, size)) return false;
        place += size;
        letters++;
    }
    return letters <= SCREENLINE_TITLE_LETTERS;
}

uint16_t screenline_title(core_str_t words) {
    if (words.len == 0 || words.len > SCREENLINE_TITLE_BYTES) return SCREENREASON_TITLE;
    if (words.ptr[0] == ' ' || words.ptr[words.len - 1] == ' ') return SCREENREASON_TITLE;
    if (core_str_find(words, core_str_from_cstr("  ")) != CORE_NPOS) return SCREENREASON_TITLE;
    unsigned char bytes[SCREENLINE_TITLE_BYTES];
    for (size_t index = 0; index < words.len; index++) bytes[index] = (unsigned char)words.ptr[index];
    return letters_fit(bytes, words.len) ? SCREENREASON_NONE : SCREENREASON_TITLE;
}

uint8_t screenline_copy_of(core_str_t name, core_str_t *block) {
    if (!screenline_is_name(name)) return 0;
    *block = name;
    if (name.len <= COPY_SIGN_BYTES || name.ptr[name.len - COPY_SIGN_BYTES] != '_') return 1;
    unsigned char digit = (unsigned char)name.ptr[name.len - 1];
    if (digit < '0' + COPY_FIRST || digit > '0' + COPY_LAST) return 1;
    block->len -= COPY_SIGN_BYTES;
    return (digit - '0') & UINT8_MAX;
}
