#include "systems/posting/editorial/text_signs/text_signs.h"

#include <string.h>

#include "lib/fmt/jutf8/jutf8.h"
#include "systems/posting/editorial/text_signs/src/text_signs_internal.h"

static bool is_empty_braille(const unsigned char *bytes, size_t width) {
    static const unsigned char braille[] = {0xE2u, 0xA0u, 0x80u};
    return width == sizeof braille && memcmp(bytes, braille, sizeof braille) == 0;
}

bool text_signs_nobody_sees(const unsigned char *bytes, size_t width) {
    if (width == 1u) return bytes[0] < 0x20u || bytes[0] == 0x7Fu;
    return json_utf8_hidden(bytes, width) || is_empty_braille(bytes, width);
}

text_signs_step text_signs_at(core_str_t text, size_t place) {
    const unsigned char *bytes = (const unsigned char *)text.ptr;
    text_signs_step step = {.width = json_utf8_seq_len(bytes + place, text.len - place), .kind = TEXT_SIGNS_SEEN};
    if (step.width == 0u) {
        step.width = 1u;
        return step;
    }
    if (bytes[place] == '\n') return step;
    if (bytes[place] == '\t') {
        step.kind = TEXT_SIGNS_TAB;
    } else if (bytes[place] == '\r' && place + 1u < text.len && bytes[place + 1u] == '\n') {
        step.kind = TEXT_SIGNS_BREAK;
    } else if (text_signs_nobody_sees(bytes + place, step.width) && !json_utf8_in_emoji(bytes, text.len, place) &&
               !text_signs_is_typed(text, place)) {
        step.kind = TEXT_SIGNS_REFUSED;
    }
    return step;
}

static void count_step(text_signs_found *found, uint8_t kind, size_t place) {
    if (found->tabs + found->breaks + found->refused == 0u) found->first_at = place;
    if (kind == TEXT_SIGNS_TAB) found->tabs += 1u;
    if (kind == TEXT_SIGNS_BREAK) found->breaks += 1u;
    if (kind != TEXT_SIGNS_REFUSED) return;
    if (found->refused == 0u) found->refused_at = place;
    found->refused += 1u;
}

text_signs_found text_signs_look(core_str_t text) {
    text_signs_found found = {0};
    size_t place = 0u;
    while (place < text.len) {
        const text_signs_step step = text_signs_at(text, place);
        if (step.kind != TEXT_SIGNS_SEEN) count_step(&found, step.kind, place);
        place += step.width;
    }
    return found;
}

bool text_signs_clean(core_str_t *text, char *room, size_t room_bytes) {
    size_t used = 0u;
    size_t place = 0u;
    if (text->len > room_bytes) return false;
    while (place < text->len) {
        const text_signs_step step = text_signs_at(*text, place);
        if (step.kind == TEXT_SIGNS_REFUSED) return false;
        if (step.kind == TEXT_SIGNS_TAB) {
            room[used] = ' ';
            used += 1u;
        } else if (step.kind == TEXT_SIGNS_SEEN) {
            memcpy(room + used, text->ptr + place, step.width);
            used += step.width;
        }
        place += step.width;
    }
    *text = (core_str_t){.ptr = room, .len = used};
    return true;
}
