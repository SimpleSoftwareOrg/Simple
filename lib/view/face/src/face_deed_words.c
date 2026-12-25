#include "lib/base/core/str.h"
#include "lib/view/face/face_deed.h"

enum { DEED_WORD_BYTES = 12, DEED_SMALL = 0x20 };

typedef struct deed_word {
    size_t length;
    unsigned char letters[DEED_WORD_BYTES];
    uint8_t reserved[4];
} deed_word;

static const char *const deed_words_inside[] = {"agent",  "tool",   "argument",  "mcp",     "screen",
                                                "panel",  "widget", "layout",    "dashboard", "default"};

static unsigned char deed_small(unsigned char letter) {
    return letter >= 'A' && letter <= 'Z' ? (letter | DEED_SMALL) & UINT8_MAX : letter;
}

static bool deed_letter(unsigned char letter) {
    return deed_small(letter) >= 'a' && deed_small(letter) <= 'z';
}

static bool deed_word_is(const deed_word *word, core_str_t inside) {
    if (word->length < inside.len || word->length > inside.len + 1) return false;
    for (size_t index = 0; index < inside.len; index++) {
        if (word->letters[index] != (unsigned char)inside.ptr[index]) return false;
    }
    return word->length == inside.len || word->letters[inside.len] == 's';
}

static bool deed_word_inside(const deed_word *word) {
    for (size_t index = 0; index < sizeof deed_words_inside / sizeof *deed_words_inside; index++) {
        if (deed_word_is(word, core_str_from_cstr(deed_words_inside[index]))) return true;
    }
    return false;
}

bool face_deed_word_for_people(const char *text) {
    deed_word word = {0};
    for (const char *place = text; place != NULL && *place != '\0'; place++) {
        unsigned char letter = (unsigned char)*place;
        if (!deed_letter(letter)) {
            if (deed_word_inside(&word)) return false;
            word.length = 0;
            continue;
        }
        if (word.length < DEED_WORD_BYTES) word.letters[word.length] = deed_small(letter);
        word.length++;
    }
    return !deed_word_inside(&word);
}
