#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/jutf8/jutf8.h"
#include "systems/factory_work/run/patch/src/patch_internal.h"

enum {
    PATCH_SPACE = 0x20,
    PATCH_DELETE = 0x7F,
    PATCH_LAST_CONTROL = 0x9F,
    PATCH_EMBEDDING_FIRST = 0x202A,
    PATCH_OVERRIDE_LAST = 0x202E,
    PATCH_ISOLATE_FIRST = 0x2066,
    PATCH_ISOLATE_LAST = 0x2069
};

static bool in_span(uint32_t sign, uint32_t low, uint32_t high) {
    return sign >= low && sign <= high;
}

static bool turns_reading(uint32_t character) {
    return in_span(character, PATCH_EMBEDDING_FIRST, PATCH_OVERRIDE_LAST) || in_span(character, PATCH_ISOLATE_FIRST, PATCH_ISOLATE_LAST);
}

static size_t letter_step(const unsigned char *text, size_t len) {
    size_t step = json_utf8_seq_len(text, len);
    if (step == 0u) return 0u;
    uint32_t character = json_utf8_character(text, step);
    return character <= PATCH_LAST_CONTROL || turns_reading(character) ? 0u : step;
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
