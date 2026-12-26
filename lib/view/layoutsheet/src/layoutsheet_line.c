#include <string.h>

#include "lib/view/layoutsheet/src/layoutsheet_internal.h"

enum { FIRST_PRINTABLE = 0x20, DELETE_SIGN = 0x7f, LETTERS = 26 };

static const char name_signs[] = "abcdefghijklmnopqrstuvwxyz_0123456789";
static const char value_signs[] = "abcdefghijklmnopqrstuvwxyz_0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ.-";

layoutsheet_fault layoutsheet_refuse(layoutsheet_reason reason) {
    return (layoutsheet_fault){.reason = reason};
}

layoutsheet_fault layoutsheet_within(size_t length, uint32_t most, layoutsheet_reason reason) {
    if (length <= most) return layoutsheet_refuse(LAYOUTSHEET_OK);
    return (layoutsheet_fault){.reason = reason, .over = length - most};
}

bool layoutsheet_next(core_str_t *rest, core_str_t *line) {
    if (rest->ptr == NULL) return false;
    if (!core_str_split_once(*rest, core_str_from_cstr("\n"), line, rest)) *rest = (core_str_t){NULL, 0};
    return true;
}

static bool next_word(core_str_t *rest, core_str_t *word) {
    return core_str_split_once(*rest, core_str_from_cstr(" "), word, rest);
}

bool layoutsheet_begins(core_str_t line, const char *word) {
    core_str_t first;
    next_word(&line, &first);
    return core_str_eq(first, core_str_from_cstr(word));
}

bool layoutsheet_is_plain(core_str_t line) {
    for (size_t index = 0; index < line.len; index++) {
        unsigned char sign = (unsigned char)line.ptr[index];
        if (sign < FIRST_PRINTABLE || sign == DELETE_SIGN) return false;
    }
    return line.len > 0;
}

static bool consists_of(core_str_t word, const char *signs, size_t most) {
    if (word.len == 0 || word.len > most) return false;
    for (size_t index = 0; index < word.len; index++) {
        if (memchr(signs, word.ptr[index], strlen(signs)) == NULL) return false;
    }
    return true;
}

static bool is_name(core_str_t word) {
    return consists_of(word, name_signs, LAYOUT_NAME_MAX) && memchr(name_signs, word.ptr[0], LETTERS) != NULL;
}

bool layoutsheet_parse(core_str_t line, layoutsheet_setting *setting) {
    core_str_t first;
    *setting = (layoutsheet_setting){0};
    if (!next_word(&line, &first) || !next_word(&line, &setting->panel) || !next_word(&line, &setting->name)) return false;
    setting->value = line;
    return is_name(setting->panel) && is_name(setting->name) && consists_of(line, value_signs, LAYOUTSHEET_VALUE_MAX);
}

bool layoutsheet_parse_drop(core_str_t line, layoutsheet_setting *setting) {
    core_str_t first;
    *setting = (layoutsheet_setting){0};
    next_word(&line, &first);
    next_word(&line, &setting->panel);
    setting->name = line;
    return is_name(setting->panel) && is_name(setting->name);
}

static int32_t compare_words(core_str_t left, core_str_t right) {
    int32_t difference = memcmp(left.ptr, right.ptr, left.len < right.len ? left.len : right.len);
    if (difference != 0 || left.len == right.len) return difference;
    return left.len < right.len ? -1 : 1;
}

int32_t layoutsheet_compare(const layoutsheet_setting *left, const layoutsheet_setting *right) {
    int32_t difference = compare_words(left->panel, right->panel);
    return difference != 0 ? difference : compare_words(left->name, right->name);
}
