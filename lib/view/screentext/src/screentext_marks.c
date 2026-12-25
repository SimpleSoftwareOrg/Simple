#include "lib/fmt/jutf8/jutf8.h"
#include "lib/view/screentext/screentext.h"

enum {
    LITERAL_LINES_MAX = 12,
    LITERAL_GAP_MAX = 2,
    ENCLOSING_FIRST = 0x20DD,
    ENCLOSING_LAST = 0x20E4,
    BLANK_DOTS = 0x2800,
    PRIVATE_FIRST = 0xE000,
    PRIVATE_LAST = 0xF8FF,
    NO_LETTER_FIRST = 0xFDD0,
    NO_LETTER_LAST = 0xFDEF,
    NO_LETTER_END = 0xFFFE,
    PLANES_WITHOUT_LETTERS = 0xE0000,
    NO_BREAK_SPACE = 0xA0,
    OGHAM_SPACE = 0x1680,
    QUAD_FIRST = 0x2000,
    QUAD_LAST = 0x200A,
    NARROW_SPACE = 0x202F,
    MATH_SPACE = 0x205F,
    WIDE_SPACE = 0x3000
};

static bool literal_is_space(uint32_t code) {
    if (code >= QUAD_FIRST && code <= QUAD_LAST) return true;
    return code == ' ' || code == NO_BREAK_SPACE || code == OGHAM_SPACE || code == NARROW_SPACE || code == MATH_SPACE || code == WIDE_SPACE;
}

size_t screentext_letters(core_str_t text) {
    size_t count = 0;
    for (size_t place = 0; place < text.len; place += screentext_letter_at(text, place).bytes) {
        count++;
    }
    return count;
}

static bool literal_is_empty(uint32_t code) {
    if (code >= PLANES_WITHOUT_LETTERS || code == BLANK_DOTS || (code & NO_LETTER_END) == NO_LETTER_END) return true;
    if (code >= ENCLOSING_FIRST && code <= ENCLOSING_LAST) return true;
    return (code >= PRIVATE_FIRST && code <= PRIVATE_LAST) || (code >= NO_LETTER_FIRST && code <= NO_LETTER_LAST);
}

bool screentext_blank(core_str_t text) {
    for (size_t place = 0; place < text.len;) {
        screentext_letter letter = screentext_letter_at(text, place);
        place += letter.bytes;
        if (letter.code != '\n' && !literal_is_space(letter.code)) return false;
    }
    return true;
}

bool screentext_has_hidden(core_str_t text) {
    for (size_t place = 0; place < text.len;) {
        screentext_letter letter = screentext_letter_at(text, place);
        bool stands = letter.hidden && json_utf8_in_emoji((const unsigned char *)text.ptr, text.len, place);
        if ((letter.hidden && !stands) || literal_is_empty(letter.code)) return true;
        place += letter.bytes;
    }
    return false;
}

bool screentext_has_gap(core_str_t text) {
    uint32_t lines = 1;
    uint32_t gap = 0;
    bool blank = true;
    for (size_t place = 0; place < text.len;) {
        screentext_letter letter = screentext_letter_at(text, place);
        place += letter.bytes;
        if (letter.code == '\n') {
            lines++;
            gap = blank ? gap + 1 : 0;
            blank = true;
            if (gap > LITERAL_GAP_MAX) return true;
        } else if (!literal_is_space(letter.code)) {
            blank = false;
        }
    }
    return lines > LITERAL_LINES_MAX;
}
