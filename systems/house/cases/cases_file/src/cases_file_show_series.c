#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/hex.h"
#include "lib/base/core/narrow.h"
#include "lib/base/core/parse.h"
#include "systems/house/cases/cases_file/cases_file_show.h"

enum { ID_BYTES = CASES_SERIES_BYTES / CASES_SERIES, ID_DIGITS = CORE_HEX_SIGNS_OF_BYTE * ID_BYTES, HEX_BASE = 16 };

static bool read_id(const char *text, uint8_t *shift) {
    for (uint32_t place = 0; place < ID_BYTES; place++) {
        const char *pair = text + (size_t)place * CORE_HEX_SIGNS_OF_BYTE;
        int32_t high = core_parse_hex_nibble(pair[0]);
        int32_t low = core_parse_hex_nibble(pair[1]);
        if (high < 0 || low < 0) return false;
        shift[place] = core_at_most_u8((uint32_t)(high * HEX_BASE + low), UINT8_MAX);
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
