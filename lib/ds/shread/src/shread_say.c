#include <string.h>

#include "lib/ds/shread/src/shread_internal.h"

enum { TEN = 10 };

static const char *const g_reasons[] = {
    [SHREAD_FOUND] = "",
    [SHREAD_MISSING] = "No such file or directory",
    [SHREAD_NO_FOLDER] = "Not a directory",
    [SHREAD_IS_FOLDER] = "Is a directory",
    [SHREAD_OUTSIDE] = "",
};

bool shread_is(core_str_t text, const char *word) {
    return core_str_eq(text, core_str_from_cstr(word));
}

bool shread_begins(core_str_t text, char byte) {
    return text.len != 0 && text.ptr[0] == byte;
}

core_str_t shread_behind(core_str_t text, size_t bytes) {
    return bytes == 0 ? text : (core_str_t){text.ptr + bytes, text.len - bytes};
}

bool shread_is_before(core_str_t left, core_str_t right) {
    size_t shared = left.len < right.len ? left.len : right.len;
    int order = shared == 0 ? 0 : memcmp(left.ptr, right.ptr, shared);
    return order < 0 || (order == 0 && left.len < right.len);
}

uint8_t shread_byte(core_str_t text, size_t index) {
    return (uint8_t)text.ptr[index];
}

shread_letter shread_letter_of(uint8_t byte) {
    if (byte >= '0' && byte <= '9') return SHREAD_DIGIT;
    if (byte >= 'a' && byte <= 'z') return SHREAD_SMALL;
    return byte >= 'A' && byte <= 'Z' ? SHREAD_LARGE : SHREAD_NO_LETTER;
}

bool shread_number(core_str_t text, uint64_t *number) {
    *number = 0;
    if (text.len == 0 || text.len > SHREAD_DIGITS) return false;
    for (size_t index = 0; index < text.len; index++) {
        uint8_t byte = shread_byte(text, index);
        if (shread_letter_of(byte) != SHREAD_DIGIT) return false;
        *number = *number * TEN + byte - '0';
    }
    return true;
}

void shread_spend(shread_run *run, size_t bytes) {
    run->left -= bytes < run->left ? bytes : run->left;
}

core_str_t shread_share(shread_run *run, core_str_t text) {
    if (text.len > run->left) text.len = run->left;
    return text;
}

void shread_put(shread_run *run, core_str_t text) {
    if (run->pieces == SHREAD_PIECES) {
        run->not_ours = true;
        return;
    }
    run->queue[run->pieces] = text;
    run->pieces++;
}

void shread_put_word(shread_run *run, const char *text) {
    shread_put(run, core_str_from_cstr(text));
}

size_t shread_width(uint64_t number) {
    size_t width = 1;
    for (; number >= TEN; number /= TEN) width++;
    return width;
}

void shread_put_number(shread_run *run, uint64_t number, size_t width) {
    size_t digits = shread_width(number);
    size_t whole = width > digits ? width : digits;
    char *text = run->scratch + run->scratch_used;
    if (whole > sizeof run->scratch - run->scratch_used) {
        run->not_ours = true;
        return;
    }
    memset(text, ' ', whole);
    for (size_t index = whole; index > whole - digits; index--) {
        text[index - 1u] = "0123456789"[number % TEN];
        number /= TEN;
    }
    run->scratch_used += whole;
    shread_put(run, (core_str_t){text, whole});
}

static bool is_plain(core_str_t name) {
    for (size_t index = 0; index < name.len; index++) {
        uint8_t byte = shread_byte(name, index);
        if (shread_letter_of(byte) == SHREAD_NO_LETTER && (byte == '\0' || strchr("._/,+-", byte) == NULL)) return false;
    }
    return name.len != 0;
}

void shread_say(shread_run *run, const char *before, const char *after, shread_found found) {
    run->exit_code = 1;
    run->to_errors = true;
    if (found == SHREAD_OUTSIDE || !is_plain(run->name)) {
        run->not_ours = true;
        return;
    }
    shread_put_word(run, run->word->name);
    shread_put_word(run, before);
    shread_put(run, run->name);
    shread_put_word(run, after);
    shread_put_word(run, g_reasons[found]);
    shread_put_word(run, "\n");
}
