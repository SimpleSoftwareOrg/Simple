#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/base/core/str.h"
#include "lib/fmt/textdiff/src/textdiff_internal.h"
#include "lib/fmt/textdiff/textdiff.h"

uint32_t textdiff_smaller(uint32_t one, uint32_t other) {
    return one < other ? one : other;
}

core_str_t textdiff_line(const textdiff_side *side, uint32_t index) {
    uint32_t start = side->starts[index];
    return (core_str_t){.ptr = side->text.ptr + start, .len = side->starts[index + 1u] - start};
}

static size_t behind_line(core_str_t text, size_t place) {
    const char *newline = memchr(text.ptr + place, '\n', text.len - place);
    return newline == NULL ? text.len : (size_t)(newline - text.ptr) + 1u;
}

bool textdiff_split(textdiff_side *side, core_str_t text) {
    size_t place = 0;
    side->text = text;
    side->count = 0;
    side->kept_count = 0;
    side->starts[0] = 0;
    while (place < text.len) {
        if (side->count == TEXTDIFF_LINES_MOST) return false;
        place = behind_line(text, place);
        side->count++;
        if (!core_narrow_u32(place, &side->starts[side->count])) return false;
    }
    memset(side->changed, 0, side->count * sizeof side->changed[0]);
    return true;
}
