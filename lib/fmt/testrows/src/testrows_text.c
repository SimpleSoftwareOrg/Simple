#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/parse.h"
#include "lib/fmt/testrows/src/testrows_internal.h"
#include "lib/fmt/jutf8/jutf8.h"

enum { SIGN_BYTES = 4, DECIMAL = 10 };

bool testrows_is(core_str_t text, const char *word) {
    return core_str_eq(text, core_str_from_cstr(word));
}

bool testrows_starts(core_str_t text, const char *word) {
    return core_str_starts_with(text, core_str_from_cstr(word));
}

size_t testrows_store(char *into, size_t room, core_str_t source) {
    size_t length = source.len < room ? source.len : room;
    if (length > 0u) {
        memcpy(into, source.ptr, length);
    }
    return length;
}

size_t testrows_find_last(core_str_t text, const char *sign) {
    core_str_t wanted = core_str_from_cstr(sign);
    for (size_t place = text.len; place > 0u; place--) {
        core_str_t rest = testrows_behind(text, place - 1u);
        if (core_str_starts_with(rest, wanted)) {
            return place - 1u;
        }
    }
    return CORE_NPOS;
}

core_str_t testrows_behind(core_str_t text, size_t place) {
    return place == 0u ? text : (core_str_t){text.ptr + place, text.len - place};
}

core_str_t testrows_first_word(core_str_t text) {
    core_str_t word = text;
    core_str_halve(text, core_str_from_cstr(" "), &word, NULL);
    return word;
}

static bool in_path(char byte) {
    uint8_t lower = (uint8_t)core_ascii_lower(byte);
    return (lower >= 'a' && lower <= 'z') || (lower >= '-' && lower <= '9') || lower == '_';
}

static size_t root_here(const testrows_scan *scan, core_str_t source, size_t place) {
    core_str_t root = {scan->root, scan->root_length};
    core_str_t rest = testrows_behind(source, place);
    if (root.len == 0u || rest.len <= root.len || rest.ptr[root.len] != '/') {
        return 0;
    }
    if (place > 0u && in_path(source.ptr[place - 1u])) {
        return 0;
    }
    return core_str_starts_with(rest, root) ? root.len + 1u : 0u;
}

static bool goes_on(char byte) {
    return (uint8_t)byte >= UTF8_CONTINUATION && (uint8_t)byte <= UTF8_CONTINUATION_LAST;
}

static size_t whole_signs(const char *copy, size_t length, char next) {
    size_t kept = length;
    if (!goes_on(next)) {
        return length;
    }
    while (kept > 0u && length - kept + 1u < SIGN_BYTES && goes_on(copy[kept - 1u])) {
        kept--;
    }
    return kept > 0u ? kept - 1u : 0u;
}

static size_t cut(const testrows_scan *scan, core_str_t source, char *into, size_t room) {
    size_t used = 0;
    size_t place = 0;
    while (place < source.len) {
        size_t skip = root_here(scan, source, place);
        if (skip > 0u) {
            place += skip;
            continue;
        }
        if (used == room) {
            return whole_signs(into, used, source.ptr[place]);
        }
        into[used] = source.ptr[place];
        used++;
        place++;
    }
    return used;
}

void testrows_untell(testrows_told *told) {
    told->text_length = 0;
    told->spot.line = 0;
    told->spot.column = 0;
    told->spot.file_length = 0;
}

void testrows_tell(const testrows_scan *scan, testrows_told *told, const char *gap, core_str_t source) {
    size_t used = told->text_length;
    if (used + SIGN_BYTES >= sizeof told->text) {
        return;
    }
    if (used > 0u) {
        used += testrows_store(told->text + used, sizeof told->text - used, core_str_from_cstr(gap));
    }
    told->text_length = used + cut(scan, source, told->text + used, sizeof told->text - used);
}

static bool small_number(core_str_t text, uint32_t *number) {
    uint32_t value = 0;
    for (size_t place = 0; place < text.len; place++) {
        int digit = core_parse_hex_nibble(text.ptr[place]);
        uint32_t step = digit < 0 ? DECIMAL : (uint32_t)digit;
        if (step >= DECIMAL || value > (UINT32_MAX - step) / DECIMAL) {
            return false;
        }
        value = value * DECIMAL + step;
    }
    *number = value;
    return text.len > 0u;
}

static bool number_at_end(core_str_t *word, uint32_t *number) {
    size_t colon = testrows_find_last(*word, ":");
    if (colon == CORE_NPOS || !small_number(testrows_behind(*word, colon + 1u), number)) {
        return false;
    }
    word->len = colon;
    return true;
}

static core_str_t without_front(const testrows_scan *scan, core_str_t path) {
    path = testrows_behind(path, root_here(scan, path, 0));
    while (testrows_starts(path, "./")) {
        path = testrows_behind(path, sizeof "./" - 1u);
    }
    return path;
}

void testrows_path(const testrows_scan *scan, core_str_t word, testrows_spot *spot) {
    uint32_t behind = 0;
    uint32_t before = 0;
    spot->line = 0;
    spot->column = 0;
    if (number_at_end(&word, &behind)) {
        bool both = number_at_end(&word, &before);
        spot->line = both ? before : behind;
        spot->column = both ? behind : 0u;
    }
    word = without_front(scan, word);
    spot->file_length = word.len > sizeof spot->file ? 0u : cut(scan, word, spot->file, sizeof spot->file);
}

void testrows_spot_at(const testrows_scan *scan, core_str_t word, testrows_spot *spot) {
    testrows_path(scan, word, spot);
    if (spot->line == 0u) {
        spot->column = 0;
        spot->file_length = 0;
    }
}

bool testrows_place(const testrows_scan *scan, core_str_t word, testrows_spot *spot) {
    testrows_spot_at(scan, word, spot);
    return spot->line > 0u;
}
