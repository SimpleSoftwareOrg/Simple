#include "lib/view/screendoc/src/screendoc_internal.h"

static bool pattern_path_byte(unsigned char letter) {
    return (letter >= 'a' && letter <= 'z') || (letter >= '0' && letter <= '9') || letter == '_' || letter == '/';
}

static bool pattern_path_sound(core_str_t path) {
    for (size_t index = 0; index < path.len; index++) {
        if (!pattern_path_byte((unsigned char)path.ptr[index])) return false;
    }
    return path.len > 0;
}

bool screendoc_piece_next(core_str_t *left, screendoc_piece *piece) {
    if (left->len == 0) return false;
    size_t start = core_str_find(*left, core_str_from_cstr("${"));
    if (start > left->len) start = left->len;
    *piece = (screendoc_piece){.words = {.ptr = left->ptr, .len = start}};
    *left = (core_str_t){.ptr = left->ptr + start, .len = left->len - start};
    if (left->len == 0) return true;
    size_t end = core_str_find(*left, core_str_from_cstr("}"));
    piece->bound = true;
    piece->open = end > left->len || (start > 0 && piece->words.ptr[start - 1] == '\\');
    if (end > left->len) end = left->len - 1;
    piece->path = (core_str_t){.ptr = left->ptr + 2, .len = end > 2 ? end - 2 : 0};
    piece->open = piece->open || !pattern_path_sound(piece->path);
    *left = (core_str_t){.ptr = left->ptr + end + 1, .len = left->len - end - 1};
    return true;
}

core_str_t screendoc_pattern(const json_value_t *value) {
    return screendoc_text(screendoc_get(screendoc_get(value, "args"), "value"));
}
