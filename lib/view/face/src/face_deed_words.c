#include <string.h>

#include "lib/view/face/face_deed.h"

enum { DEED_WORD_BYTES = 12 };

static const char *const deed_words_inside[] = {"agent",  "tool",   "argument",  "mcp",     "screen",
                                                "panel",  "widget", "layout",    "dashboard", "default"};

static char deed_small(char letter) {
    return letter >= 'A' && letter <= 'Z' ? (char)(letter - 'A' + 'a') : letter;
}

static bool deed_letter(char letter) {
    return deed_small(letter) >= 'a' && deed_small(letter) <= 'z';
}

static bool deed_word_inside(const char *word, size_t length) {
    for (size_t index = 0; index < sizeof deed_words_inside / sizeof *deed_words_inside; index++) {
        const char *inside = deed_words_inside[index];
        size_t bytes = strlen(inside);
        if (length != bytes && (length != bytes + 1 || word[bytes] != 's')) continue;
        if (strncmp(word, inside, bytes) == 0) return true;
    }
    return false;
}

bool face_deed_word_for_people(const char *text) {
    char word[DEED_WORD_BYTES] = {0};
    size_t length = 0;
    if (text == NULL) return true;
    for (const char *letter = text; *letter != '\0'; letter++) {
        if (deed_letter(*letter)) {
            if (length < DEED_WORD_BYTES) word[length] = deed_small(*letter);
            length++;
            continue;
        }
        if (deed_word_inside(word, length)) return false;
        length = 0;
    }
    return !deed_word_inside(word, length);
}
