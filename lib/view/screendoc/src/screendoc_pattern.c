#include "lib/view/screendoc/src/screendoc_internal.h"

enum { PATTERN_VALUE_LETTERS = 24 };

static size_t pattern_end(core_str_t text) {
    char quote = '\0';
    for (size_t index = 2; index < text.len; index++) {
        char letter = text.ptr[index];
        if (quote != '\0') {
            if (letter == quote) quote = '\0';
        } else if (letter == '\'' || letter == '"') {
            quote = letter;
        } else if (letter == '}') {
            return index;
        }
    }
    return text.len + 1;
}

size_t screendoc_piece_letters(core_str_t expression) {
    size_t longest = 0;
    size_t start = 0;
    char quote = '\0';
    for (size_t index = 0; index < expression.len; index++) {
        char letter = expression.ptr[index];
        if (quote == '\0' && (letter == '\'' || letter == '"')) {
            quote = letter;
            start = index + 1;
        } else if (quote != '\0' && letter == quote) {
            quote = '\0';
            if (index - start > longest) longest = index - start;
        }
    }
    return longest + PATTERN_VALUE_LETTERS;
}

bool screendoc_piece_next(core_str_t *left, screendoc_piece *piece) {
    if (left->len == 0) return false;
    size_t start = core_str_find(*left, core_str_from_cstr("${"));
    if (start > left->len) start = left->len;
    *piece = (screendoc_piece){.words = {.ptr = left->ptr, .len = start}};
    *left = (core_str_t){.ptr = left->ptr + start, .len = left->len - start};
    if (left->len == 0) return true;
    size_t end = pattern_end(*left);
    piece->bound = true;
    piece->open = end > left->len || (start > 0 && piece->words.ptr[start - 1] == '\\');
    if (end > left->len) end = left->len - 1;
    piece->path = (core_str_t){.ptr = left->ptr + 2, .len = end > 2 ? end - 2 : 0};
    piece->open = piece->open || piece->path.len == 0;
    *left = (core_str_t){.ptr = left->ptr + end + 1, .len = left->len - end - 1};
    return true;
}

core_str_t screendoc_pattern(const json_value_t *value) {
    return screendoc_text(screendoc_get(screendoc_get(value, "args"), "value"));
}
