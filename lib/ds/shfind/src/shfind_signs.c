#include "lib/ds/shfind/src/shfind_internal.h"

enum { ASCII_END = 0x80, REST_BITS = 6, REST_MASK = 0x3F, LEAD_BITS = 7 };

typedef struct sign_range {
    uint32_t first;
    uint32_t last;
} sign_range;

static const sign_range g_not_spaces[] = {{0xA1, 0x167F}, {0x2010, 0x2027}, {0x2030, 0x205E}, {0x2070, 0x2FFF}, {0x3001, 0xD7FF},
    {0x1F000, 0x1FAFF}};
static const sign_range g_not_digits[] = {{0x80, 0x65F}, {0x2000, 0xA4CF}, {0x1F000, 0x1FAFF}};
static const sign_range g_letters[] = {{0xC0, 0xD6}, {0xD8, 0xF6}, {0xF8, 0x17F}, {0x391, 0x3A1}, {0x3A3, 0x3C9}, {0x400, 0x481}};

static uint32_t number_of(core_str_t text, size_t place, size_t length) {
    uint32_t number = shfind_byte(text, place) & ((1u << (LEAD_BITS - length)) - 1u);
    for (size_t rest = 1; rest < length; rest++) number = number << REST_BITS | (shfind_byte(text, place + rest) & REST_MASK);
    return number;
}

static bool is_among(uint32_t number, const sign_range *ranges, size_t count) {
    for (size_t index = 0; index < count; index++) {
        if (number >= ranges[index].first && number <= ranges[index].last) return true;
    }
    return false;
}

static bool is_agreed(uint32_t uses, uint32_t number) {
    if ((uses & SHFIND_USES_NAMES) != 0) return false;
    if ((uses & SHFIND_USES_SPACES) != 0 && !is_among(number, g_not_spaces, sizeof g_not_spaces / sizeof g_not_spaces[0])) return false;
    if ((uses & SHFIND_USES_DIGITS) != 0 && !is_among(number, g_not_digits, sizeof g_not_digits / sizeof g_not_digits[0])) return false;
    return (uses & SHFIND_USES_WORDS) == 0 || is_among(number, g_letters, sizeof g_letters / sizeof g_letters[0]);
}

static bool is_sign_agreed(uint32_t uses, core_str_t line, size_t place) {
    size_t length = shfind_sign_length(line, place);
    if (length == 0) return (uses & (SHFIND_USES_WORDS | SHFIND_USES_NAMES)) == 0;
    return is_agreed(uses, number_of(line, place, length));
}

static bool are_agreed(uint32_t uses, core_str_t line) {
    for (size_t place = 0; place < line.len; place++) {
        if (shfind_byte(line, place) < ASCII_END) continue;
        if (!is_sign_agreed(uses, line, place)) return false;
        while (shfind_is_rest(line, place + 1u)) place++;
    }
    return true;
}

static bool is_unclear_at(core_str_t line, size_t place) {
    if (place >= line.len || shfind_byte(line, place) < ASCII_END) return false;
    while (place != 0 && shfind_is_rest(line, place)) place--;
    return !is_sign_agreed(SHFIND_USES_WORDS, line, place);
}

static bool touches(const shfind_key *key, bool fold, core_str_t line) {
    size_t from = 0;
    size_t place = 0;
    while (shfind_scan(key, fold, shfind_behind(line, from), &place)) {
        size_t begin = from + place;
        if ((begin != 0 && is_unclear_at(line, begin - 1u)) || is_unclear_at(line, begin + key->length)) return true;
        from = begin + 1u;
    }
    return false;
}

static bool touches_any(const shfind_run *run, core_str_t line) {
    for (size_t index = 0; index < run->pattern.key_count; index++) {
        if (touches(&run->pattern.keys[index], shfind_has(run, SHFIND_FOLD), line)) return true;
    }
    return false;
}

bool shfind_is_clear(const shfind_run *run, core_str_t line) {
    const shfind_pattern *pattern = &run->pattern;
    uint32_t named = pattern->uses & ~(uint32_t)SHFIND_USES_REST;
    if (pattern->uses == 0 || shfind_is_ascii(line)) return true;
    if (pattern->edged) return !touches_any(run, line);
    if ((pattern->uses & SHFIND_USES_REST) != 0 && !shfind_is_sound(line)) return false;
    return named == 0 || are_agreed(named, line);
}
