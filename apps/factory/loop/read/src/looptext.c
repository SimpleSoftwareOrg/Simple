#include "apps/factory/loop/read/looptext.h"

#include <string.h>

#include "lib/base/core/parse.h"
#include "lib/fmt/jutf8/jutf8.h"

enum { LOOPTEXT_DIGITS = 18, LOOPTEXT_NAME = 40 };

core_str_t looptext_rest(core_str_t text, size_t from) {
    if (from >= text.len) return (core_str_t){NULL, 0};
    return (core_str_t){text.ptr + from, text.len - from};
}

core_str_t looptext_head(core_str_t text, size_t bytes) {
    return (core_str_t){text.ptr, bytes < text.len ? bytes : text.len};
}

bool looptext_line(core_str_t *text, core_str_t *line) {
    const core_str_t whole = *text;
    if (whole.len == 0) return false;
    core_str_halve(whole, core_str_from_cstr("\n"), line, text);
    if (line->len > 0 && line->ptr[line->len - 1u] == '\r') line->len--;
    return true;
}

bool looptext_has(core_str_t text, const char *word) {
    return core_str_find(text, core_str_from_cstr(word)) != CORE_NPOS;
}

bool looptext_has_any(core_str_t text, const char *const *words, size_t count) {
    for (size_t index = 0; index < count; index++) {
        if (looptext_has(text, words[index])) return true;
    }
    return false;
}

bool looptext_is(core_str_t text, const char *word) {
    return core_str_eq(text, core_str_from_cstr(word));
}

bool looptext_begins(core_str_t text, const char *word) {
    return core_str_starts_with(text, core_str_from_cstr(word));
}

bool looptext_take(core_str_t *text, const char *word) {
    if (!looptext_begins(*text, word)) return false;
    *text = looptext_rest(*text, strlen(word));
    return true;
}

bool looptext_between(char byte, char first, char last) {
    const uint8_t place = (uint8_t)byte;
    return place >= (uint8_t)first && place <= (uint8_t)last;
}

static size_t looptext_digits(core_str_t text) {
    size_t count = 0;
    while (count < text.len && looptext_between(text.ptr[count], '0', '9')) count++;
    return count;
}

bool looptext_take_number(core_str_t *text, uint64_t *number) {
    const size_t digits = looptext_digits(*text);
    if (digits == 0 || digits > LOOPTEXT_DIGITS || !core_parse_u64(looptext_head(*text, digits), number)) return false;
    *text = looptext_rest(*text, digits);
    return true;
}

bool looptext_number_before(core_str_t text, size_t end, uint64_t *number) {
    size_t start = end;
    while (start > 0 && looptext_between(text.ptr[start - 1u], '0', '9')) start--;
    if (end - start > LOOPTEXT_DIGITS) return false;
    return core_parse_u64((core_str_t){text.ptr + start, end - start}, number);
}

bool looptext_letter(char byte) {
    const char small = core_ascii_lower(byte);
    return looptext_between(small, 'a', 'z') || looptext_between(byte, '0', '9') || byte == '_';
}

bool looptext_same_blind(core_str_t text, core_str_t small) {
    if (text.len != small.len) return false;
    for (size_t index = 0; index < text.len; index++) {
        if (core_ascii_lower(text.ptr[index]) != small.ptr[index]) return false;
    }
    return true;
}

static size_t looptext_step(core_str_t text, size_t place) {
    return json_utf8_seq_len((const unsigned char *)text.ptr + place, text.len - place);
}

bool looptext_whole(core_str_t text) {
    size_t place = 0;
    while (place < text.len) {
        const size_t step = looptext_step(text, place);
        if (step == 0) return false;
        place += step;
    }
    return true;
}

core_str_t looptext_cut(core_str_t text, size_t characters) {
    size_t place = 0;
    for (size_t count = 0; count < characters && place < text.len; count++) {
        const size_t step = looptext_step(text, place);
        if (step == 0) break;
        place += step;
    }
    return looptext_head(text, place);
}

void looptext_put(core_buf_t *into, const char *words) {
    core_buf_put_str(into, core_str_from_cstr(words));
}

bool looptext_copy(char *into, size_t capacity, core_str_t text) {
    if (text.len >= capacity) return false;
    if (text.len > 0) memmove(into, text.ptr, text.len);
    into[text.len] = '\0';
    return true;
}

core_str_t looptext_cut_bytes(core_str_t text, size_t bytes) {
    size_t place = 0;
    while (place < text.len) {
        const size_t step = looptext_step(text, place);
        if (step == 0 || place + step > bytes) break;
        place += step;
    }
    return looptext_head(text, place);
}

void looptext_fit(char *into, size_t capacity, core_str_t text) {
    const core_str_t fitting = looptext_cut_bytes(text, capacity - 1u);
    if (fitting.len > 0) memmove(into, fitting.ptr, fitting.len);
    into[fitting.len] = '\0';
}

static bool looptext_in_name(char letter) {
    return looptext_between(letter, 'a', 'z') || looptext_between(letter, '0', '9');
}

bool looptext_is_name(core_str_t text) {
    if (text.len == 0 || text.len > LOOPTEXT_NAME || !looptext_in_name(text.ptr[0])) return false;
    for (size_t index = 1; index < text.len; index++) {
        const char letter = text.ptr[index];
        if (!looptext_in_name(letter) && letter != '.' && letter != '-') return false;
    }
    return true;
}
