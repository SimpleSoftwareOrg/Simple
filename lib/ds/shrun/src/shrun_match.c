#include "lib/ds/shrun/src/shrun_internal.h"

bool shrun_is_active(core_str_t part) {
    size_t spot = 0;
    while (spot < part.len) {
        char sign = part.ptr[spot];
        if (sign == '*' || sign == '?' || sign == '[') return true;
        spot += sign == '\\' ? SHRUN_ESCAPED_SIGN : 1u;
    }
    return false;
}

enum { DASH_AND_HIGH = 2 };

static bool class_step(core_str_t pattern, size_t *spot, uint8_t byte) {
    uint8_t low = (uint8_t)pattern.ptr[*spot];
    uint8_t high = low;
    (*spot)++;
    if (*spot + 1u < pattern.len && pattern.ptr[*spot] == '-' && pattern.ptr[*spot + 1u] != ']') {
        high = (uint8_t)pattern.ptr[*spot + 1u];
        *spot += DASH_AND_HIGH;
    }
    return byte >= low && byte <= high;
}

static bool class_has(core_str_t pattern, size_t start, uint8_t byte, size_t *behind) {
    size_t spot = start;
    bool turned = false;
    bool first = true;
    bool hit = false;
    if (spot < pattern.len && (pattern.ptr[spot] == '!' || pattern.ptr[spot] == '^')) {
        turned = true;
        spot++;
    }
    while (spot < pattern.len && (first || pattern.ptr[spot] != ']')) {
        first = false;
        if (class_step(pattern, &spot, byte)) hit = true;
    }
    *behind = spot < pattern.len ? spot + 1u : spot;
    return hit != turned;
}

static bool match_one(core_str_t pattern, size_t spot, uint8_t byte, size_t *behind) {
    char sign = pattern.ptr[spot];
    *behind = spot + 1u;
    if (sign == '?') return true;
    if (sign == '[') return class_has(pattern, spot + 1u, byte, behind);
    if (sign == '\\') {
        *behind = spot + SHRUN_ESCAPED_SIGN;
        return spot + 1u < pattern.len && (uint8_t)pattern.ptr[spot + 1u] == byte;
    }
    return (uint8_t)sign == byte;
}

typedef struct shrun_match_state {
    size_t spot;
    size_t place;
    size_t star;
    size_t back;
} shrun_match_state;

static bool match_step(core_str_t pattern, core_str_t name, shrun_match_state *state) {
    size_t behind = state->spot + 1u;
    if (state->spot < pattern.len && pattern.ptr[state->spot] == '*') {
        state->star = state->spot;
        state->back = state->place;
        state->spot++;
        return true;
    }
    if (state->spot < pattern.len && match_one(pattern, state->spot, (uint8_t)name.ptr[state->place], &behind)) {
        state->spot = behind;
        state->place++;
        return true;
    }
    if (state->star > pattern.len) return false;
    state->back++;
    state->place = state->back;
    state->spot = state->star + 1u;
    return true;
}

bool shrun_match(core_str_t pattern, core_str_t name) {
    shrun_match_state state = {.star = pattern.len + 1u};
    while (state.place < name.len) {
        if (!match_step(pattern, name, &state)) return false;
    }
    while (state.spot < pattern.len && pattern.ptr[state.spot] == '*') state.spot++;
    return state.spot == pattern.len;
}

bool shrun_match_bytes(const char *pattern, size_t plen, const char *name, size_t nlen) {
    return shrun_match((core_str_t){pattern, plen}, (core_str_t){name, nlen});
}
