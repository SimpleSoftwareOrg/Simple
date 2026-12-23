#include "lib/view/screendoc/src/screendoc_internal.h"

enum {
    LITERAL_LINES_MAX = 12,
    LITERAL_GAP_MAX = 2,
    JOINER = 0x200D,
    LOOK_MARK = 0xFE0F,
    SKIN_FIRST = 0x1F3FB,
    SKIN_LAST = 0x1F3FF,
    SIGN_FIRST = 0x2190,
    SIGN_LAST = 0x2BFF,
    EMOJI_FIRST = 0x1F000,
    EMOJI_LAST = 0x1FAFF,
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

static bool literal_is_look(uint32_t code) {
    return code == LOOK_MARK || (code >= SKIN_FIRST && code <= SKIN_LAST);
}

static bool literal_is_emoji(uint32_t code) {
    return (code >= SIGN_FIRST && code <= SIGN_LAST) || (code >= EMOJI_FIRST && code <= EMOJI_LAST);
}

static bool literal_is_space(uint32_t code) {
    if (code >= QUAD_FIRST && code <= QUAD_LAST) return true;
    return code == ' ' || code == NO_BREAK_SPACE || code == OGHAM_SPACE || code == NARROW_SPACE || code == MATH_SPACE || code == WIDE_SPACE;
}

size_t screendoc_letters(core_str_t text) {
    size_t count = 0;
    for (size_t place = 0; place < text.len; place += screendoc_letter_at(text, place).bytes) {
        count++;
    }
    return count;
}

static bool literal_is_empty(uint32_t code) {
    if (code >= PLANES_WITHOUT_LETTERS || code == BLANK_DOTS || (code & NO_LETTER_END) == NO_LETTER_END) return true;
    if (code >= ENCLOSING_FIRST && code <= ENCLOSING_LAST) return true;
    return (code >= PRIVATE_FIRST && code <= PRIVATE_LAST) || (code >= NO_LETTER_FIRST && code <= NO_LETTER_LAST);
}

bool screendoc_blank(core_str_t text) {
    for (size_t place = 0; place < text.len;) {
        screendoc_letter letter = screendoc_letter_at(text, place);
        place += letter.bytes;
        if (letter.code != '\n' && !literal_is_space(letter.code)) return false;
    }
    return true;
}

static bool literal_joins(core_str_t text, size_t next, uint32_t before) {
    return literal_is_emoji(before) && next < text.len && literal_is_emoji(screendoc_letter_at(text, next).code);
}

bool screendoc_has_hidden(core_str_t text) {
    uint32_t before = 0;
    uint32_t last = 0;
    for (size_t place = 0; place < text.len;) {
        screendoc_letter letter = screendoc_letter_at(text, place);
        place += letter.bytes;
        if (letter.code == JOINER) {
            if (!literal_joins(text, place, before)) return true;
        } else if (letter.code == LOOK_MARK) {
            if (!literal_is_emoji(last)) return true;
        } else if (letter.hidden || literal_is_empty(letter.code)) {
            return true;
        }
        last = letter.code;
        if (!literal_is_look(letter.code)) before = letter.code;
    }
    return false;
}

bool screendoc_has_gap(core_str_t text) {
    uint32_t lines = 1;
    uint32_t gap = 0;
    bool blank = true;
    for (size_t place = 0; place < text.len;) {
        screendoc_letter letter = screendoc_letter_at(text, place);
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

void screendoc_literal(screendoc_judge *judge, screendoc_where where, core_str_t text) {
    core_str_t folded = screendoc_folded(judge->doc, text);
    judge->words += text.len;
    if (screendoc_has_address(folded)) {
        screendoc_say(judge, where, "holds a web or e-mail address. A screen shows no addresses; a button can start an action instead.");
    }
    if (screendoc_has_telephone(folded)) {
        screendoc_say(judge, where,
                      "holds digits that look like a telephone number. A date is written 2026-12-31; prices go on lines of their own.");
    }
    if (screendoc_has_hidden(text)) screendoc_say(judge, where, "holds hidden marks. Write plain letters.");
    if (screendoc_has_gap(text)) {
        screendoc_say(judge, where,
                      "holds more than two empty lines in a row, or more than 12 lines. Leave them out; a list or a card makes room by itself.");
    }
}
