#include "systems/posting/editorial/short_title/short_title.h"

#include <stddef.h>
#include <string.h>

#include "lib/fmt/jutf8/jutf8.h"

enum { SHORT_MORE_BYTES = 3, SHORT_LETTERS = 60, SHORT_LEAST_BYTES = 30, SHORT_SIGN_MASK = 0xC0, SHORT_SIGN_NEXT = 0x80 };

static size_t short_title_trim(const char *text, size_t place) {
    while (place > 0u && (unsigned char)text[place - 1u] > (unsigned char)' ') place -= 1u;
    while (place > 0u && (unsigned char)text[place - 1u] <= (unsigned char)' ') place -= 1u;
    return place;
}

static size_t short_title_whole_sign(const char *text, size_t place) {
    while (place > 0u && ((unsigned char)text[place] & SHORT_SIGN_MASK) == SHORT_SIGN_NEXT) place -= 1u;
    return place;
}

static size_t short_title_end(core_str_t title, size_t place) {
    const size_t limit = SHORT_TITLE_BYTES - SHORT_MORE_BYTES;
    const size_t most = place < limit ? place : short_title_whole_sign(title.ptr, limit);
    const size_t word = (unsigned char)title.ptr[most] <= (unsigned char)' ' ? most : short_title_trim(title.ptr, most);
    return word >= SHORT_LEAST_BYTES ? word : most;
}

core_str_t short_title(core_str_t title, char room[SHORT_TITLE_BYTES]) {
    static const char mark[] = "\xE2\x80\xA6";
    const unsigned char *bytes = (const unsigned char *)title.ptr;
    size_t place = 0u;
    for (size_t letters = 0u; letters < SHORT_LETTERS && place < title.len; letters++) {
        size_t step = json_utf8_seq_len(bytes + place, title.len - place);
        if (step == 0u) return title;
        place += step;
    }
    if (place >= title.len) return title;
    place = short_title_end(title, place);
    memcpy(room, title.ptr, place);
    memcpy(room + place, mark, SHORT_MORE_BYTES);
    return (core_str_t){room, place + SHORT_MORE_BYTES};
}
