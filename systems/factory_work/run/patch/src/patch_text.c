#include <stdbool.h>
#include <stddef.h>

#include "lib/fmt/jutf8/jutf8.h"
#include "systems/factory_work/run/patch/src/patch_internal.h"

enum { PATCH_SPACE = 0x20, PATCH_DELETE = 0x7F, PATCH_LETTER = 3 };

static bool in_span(unsigned char byte, unsigned char low, unsigned char high) {
    return byte >= low && byte <= high;
}

static bool turns_reading(const unsigned char *text) {
    if (text[0] != 0xE2u) return false;
    return text[1] == 0x80u ? in_span(text[2], 0xAAu, 0xAEu) : text[1] == 0x81u && in_span(text[2], 0xA6u, 0xA9u);
}

static size_t letter_step(const unsigned char *text, size_t len) {
    size_t step = json_utf8_seq_len(text, len);
    if (step == 2u && text[0] == 0xC2u && text[1] < 0xA0u) return 0u;
    return step == PATCH_LETTER && turns_reading(text) ? 0u : step;
}

static size_t text_step(const unsigned char *text, size_t len) {
    if (text[0] > PATCH_DELETE) return letter_step(text, len);
    if (text[0] == '\r') return len == 1u ? 1u : 0u;
    return text[0] == '\t' || in_span(text[0], PATCH_SPACE, PATCH_DELETE - 1) ? 1u : 0u;
}

bool patch_line_is_text(const patch_line *line) {
    size_t place = 0;
    while (place < line->len) {
        size_t step = text_step(line->ptr + place, line->len - place);
        if (step == 0u) return false;
        place += step;
    }
    return true;
}
