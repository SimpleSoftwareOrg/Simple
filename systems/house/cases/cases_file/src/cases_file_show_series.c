#include <stdbool.h>
#include <stdint.h>

#include "systems/house/cases/cases_file/cases_file_show.h"

enum { ID_BYTES = CASES_SERIES_BYTES / CASES_SERIES, ID_DIGITS = 2 * ID_BYTES, HEX_BASE = 16, NO_DIGIT = 16 };

static const char hex_lower[] = "0123456789abcdef";
static const char hex_upper[] = "0123456789ABCDEF";

static uint32_t digit_of(char glyph) {
    for (uint32_t value = 0; value < HEX_BASE; value++) {
        if (hex_lower[value] == glyph || hex_upper[value] == glyph) return value;
    }
    return NO_DIGIT;
}

static bool read_id(const char *text, uint8_t *shift) {
    for (uint32_t place = 0; place < ID_BYTES; place++) {
        uint32_t high = digit_of(text[2u * place]);
        uint32_t low = digit_of(text[2u * place + 1u]);
        if (high == NO_DIGIT || low == NO_DIGIT) return false;
        shift[place] = (high * HEX_BASE + low) & UINT8_MAX;
    }
    return true;
}

static bool read_next(core_str_t text, size_t *place, uint8_t *series, uint8_t *count) {
    if (*count >= CASES_SERIES || text.len - *place < ID_DIGITS) return false;
    if (!read_id(text.ptr + *place, series + (size_t)*count * ID_BYTES)) return false;
    *place += ID_DIGITS;
    *count += 1u;
    return *place == text.len || text.ptr[*place] == ' ';
}

bool cases_file_show_series(core_str_t text, uint8_t *series, uint8_t *count) {
    size_t place = 0;
    *count = 0;
    while (place < text.len) {
        if (text.ptr[place] == ' ') {
            place++;
            continue;
        }
        if (!read_next(text, &place, series, count)) return false;
    }
    return *count > 0u;
}
