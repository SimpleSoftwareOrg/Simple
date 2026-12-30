#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/parse.h"
#include "lib/base/core/str.h"
#include "lib/view/diffrows/diffrows.h"
#include "lib/view/diffrows/src/diffrows_internal.h"

static const char no_newline[] = "\\ No newline at end of file";

core_str_t diffrows_text_at(core_str_t patch, size_t place) {
    size_t left = patch.len - place;
    const char *start = left == 0 ? NULL : patch.ptr + place;
    const char *end = left == 0 ? NULL : memchr(start, '\n', left);
    return (core_str_t){.ptr = start, .len = end == NULL ? left : (size_t)(end - start)};
}

size_t diffrows_after(core_str_t patch, size_t place) {
    size_t after = place + diffrows_text_at(patch, place).len + 1u;
    return after < patch.len ? after : patch.len;
}

bool diffrows_digit(char letter, uint32_t base, uint32_t *digit) {
    int value = core_parse_hex_nibble(letter);
    if (value < 0) return false;
    *digit = (uint32_t)value;
    return *digit < base;
}

bool diffrows_take_word(core_str_t *rest, const char *word) {
    core_str_t wanted = core_str_from_cstr(word);
    if (!core_str_starts_with(*rest, wanted)) return false;
    rest->ptr += wanted.len;
    rest->len -= wanted.len;
    return true;
}

static diffrows_kind kind_of(core_str_t text) {
    if (text.len != 0 && text.ptr[0] == '+') return DIFFROWS_ADDED;
    return text.len != 0 && text.ptr[0] == '-' ? DIFFROWS_REMOVED : DIFFROWS_SAME;
}

diffrows_step diffrows_next(core_str_t patch, diffrows_cursor cursor) {
    core_str_t text = diffrows_text_at(patch, cursor.place);
    diffrows_step step = {.kind = kind_of(text)};
    if (text.len != 0) step.text = (core_str_t){.ptr = text.ptr + 1, .len = text.len - 1u};
    if (step.kind != DIFFROWS_ADDED) {
        step.old_number = cursor.old_number;
        cursor.old_number++;
    }
    if (step.kind != DIFFROWS_REMOVED) {
        step.new_number = cursor.new_number;
        cursor.new_number++;
    }
    cursor.place = diffrows_after(patch, cursor.place);
    step.without_newline = core_str_eq(diffrows_text_at(patch, cursor.place), core_str_from_cstr(no_newline));
    if (step.without_newline) cursor.place = diffrows_after(patch, cursor.place);
    step.after = cursor;
    return step;
}
