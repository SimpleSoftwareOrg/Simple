#include <string.h>

#include "lib/ds/shfind/src/shfind_internal.h"

enum { TEN = 10, DIGITS = 18, ASCII_END = 0x80, REST_END = 0xC0, BLOCK = 128, REST_BEHIND_SECOND = 2 };

typedef struct sign_form {
    uint8_t least;
    uint8_t most;
    uint8_t rests;
    uint8_t second_least;
    uint8_t second_most;
} sign_form;

static const sign_form g_forms[] = {{0xC2, 0xDF, 1, 0x80, 0xBF}, {0xE0, 0xE0, 2, 0xA0, 0xBF}, {0xE1, 0xEC, 2, 0x80, 0xBF},
    {0xED, 0xED, 2, 0x80, 0x9F}, {0xEE, 0xEF, 2, 0x80, 0xBF}, {0xF0, 0xF0, 3, 0x90, 0xBF}, {0xF1, 0xF3, 3, 0x80, 0xBF},
    {0xF4, 0xF4, 3, 0x80, 0x8F}};

bool shfind_is(core_str_t text, const char *word) {
    return core_str_eq(text, core_str_from_cstr(word));
}

bool shfind_one_of(char byte, const char *signs) {
    return byte != '\0' && strchr(signs, byte) != NULL;
}

core_str_t shfind_behind(core_str_t text, size_t bytes) {
    return bytes == 0 ? text : (core_str_t){text.ptr + bytes, text.len - bytes};
}

core_str_t shfind_part(core_str_t text, size_t begin, size_t end) {
    return begin == end ? (core_str_t){0} : (core_str_t){text.ptr + begin, end - begin};
}

uint8_t shfind_byte(core_str_t text, size_t index) {
    return (uint8_t)text.ptr[index];
}

bool shfind_is_rest(core_str_t text, size_t index) {
    return index < text.len && shfind_byte(text, index) >= ASCII_END && shfind_byte(text, index) < REST_END;
}

bool shfind_is_letter(uint8_t byte) {
    return (byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z');
}

bool shfind_is_digit(uint8_t byte) {
    return byte >= '0' && byte <= '9';
}

bool shfind_number(core_str_t text, uint64_t *number) {
    *number = 0;
    if (text.len == 0 || text.len > DIGITS) return false;
    for (size_t index = 0; index < text.len; index++) {
        uint8_t byte = shfind_byte(text, index);
        if (!shfind_is_digit(byte)) return false;
        *number = *number * TEN + byte - '0';
    }
    return true;
}

static bool is_plain_block(core_str_t text, size_t begin, size_t count) {
    unsigned any = 0;
    for (size_t index = 0; index < count; index++) any |= shfind_byte(text, begin + index);
    return any < ASCII_END;
}

static size_t behind_ascii(core_str_t text, size_t place) {
    while (text.len - place >= BLOCK && is_plain_block(text, place, BLOCK)) place += BLOCK;
    while (place < text.len && shfind_byte(text, place) < ASCII_END) place++;
    return place;
}

bool shfind_is_ascii(core_str_t text) {
    return behind_ascii(text, 0) == text.len;
}

size_t shfind_sign_length(core_str_t text, size_t place) {
    uint8_t lead = shfind_byte(text, place);
    const sign_form *form = NULL;
    for (size_t index = 0; index < sizeof g_forms / sizeof g_forms[0]; index++) {
        if (lead >= g_forms[index].least && lead <= g_forms[index].most) form = &g_forms[index];
    }
    if (form == NULL || text.len - place <= form->rests) return 0;
    uint8_t second = shfind_byte(text, place + 1u);
    if (second < form->second_least || second > form->second_most) return 0;
    for (size_t rest = REST_BEHIND_SECOND; rest <= form->rests; rest++) {
        if (!shfind_is_rest(text, place + rest)) return 0;
    }
    return form->rests + 1u;
}

bool shfind_is_sound(core_str_t text) {
    size_t place = behind_ascii(text, 0);
    while (place < text.len) {
        size_t length = shfind_sign_length(text, place);
        if (length == 0) return false;
        place = behind_ascii(text, place + length);
    }
    return true;
}
