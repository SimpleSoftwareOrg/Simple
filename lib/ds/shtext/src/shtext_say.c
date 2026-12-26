#include <string.h>

#include "lib/ds/shtext/src/shtext_internal.h"

bool shtext_is(core_str_t text, const char *word) {
    return core_str_eq(text, core_str_from_cstr(word));
}

bool shtext_has(const shtext_run *run, uint32_t flag) {
    return (run->flags & flag) != 0;
}

bool shtext_is_digit(uint8_t byte) {
    return byte >= '0' && byte <= '9';
}

bool shtext_is_blank(uint8_t byte) {
    return byte == ' ' || byte == '\t';
}

core_str_t shtext_behind(core_str_t text, size_t bytes) {
    return bytes == 0 ? text : (core_str_t){text.ptr + bytes, text.len - bytes};
}

core_str_t shtext_part(core_str_t text, size_t begin, size_t end) {
    return (core_str_t){text.ptr + begin, end - begin};
}

uint8_t shtext_byte(core_str_t text, size_t index) {
    return (uint8_t)text.ptr[index];
}

int32_t shtext_compare_bytes(core_str_t left, core_str_t right) {
    size_t shared = left.len < right.len ? left.len : right.len;
    int32_t order = shared == 0 ? 0 : memcmp(left.ptr, right.ptr, shared);
    if (order != 0) return order < 0 ? -1 : 1;
    return left.len < right.len ? -1 : (left.len > right.len ? 1 : 0);
}

bool shtext_parse_number(core_str_t text, uint64_t *number) {
    *number = 0;
    if (text.len == 0 || text.len > SHTEXT_DIGITS) return false;
    for (size_t index = 0; index < text.len; index++) {
        uint8_t byte = shtext_byte(text, index);
        if (!shtext_is_digit(byte)) return false;
        *number = *number * SHTEXT_TEN + (byte - '0');
    }
    return true;
}

void shtext_spend(shtext_run *run, size_t bytes) {
    run->left -= bytes < run->left ? bytes : run->left;
}

core_str_t shtext_share(shtext_run *run, core_str_t text) {
    if (text.len > run->left) text.len = run->left;
    return text;
}

void shtext_put(shtext_run *run, core_str_t text) {
    if (run->pieces == SHTEXT_PIECES) {
        run->not_ours = true;
        return;
    }
    run->queue[run->pieces] = text;
    run->pieces++;
}

void shtext_put_word(shtext_run *run, const char *text) {
    shtext_put(run, core_str_from_cstr(text));
}

size_t shtext_number_width(uint64_t number) {
    size_t width = 1;
    for (; number >= SHTEXT_TEN; number /= SHTEXT_TEN) width++;
    return width;
}

void shtext_put_number(shtext_run *run, uint64_t number, size_t width) {
    size_t digits = shtext_number_width(number);
    size_t whole = width > digits ? width : digits;
    char *text = run->scratch + run->scratch_used;
    if (whole > sizeof run->scratch - run->scratch_used) {
        run->not_ours = true;
        return;
    }
    memset(text, ' ', whole);
    for (size_t index = whole; index > whole - digits; index--) {
        text[index - 1u] = "0123456789"[number % SHTEXT_TEN];
        number /= SHTEXT_TEN;
    }
    run->scratch_used += whole;
    shtext_put(run, (core_str_t){text, whole});
}
