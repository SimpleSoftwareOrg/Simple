#include <string.h>

#include "lib/fmt/jutf8/jutf8.h"
#include "systems/posting/editorial/text_signs/src/text_signs_internal.h"

enum {
    SIGN_BYTES = 4,
    LOOK_BYTES = 3,
    CAP_BYTES = 3,
    FLAG_SIGNS = 7,
    FLAG_BYTES = FLAG_SIGNS * SIGN_BYTES,
    LETTER_FIRST = 0xA6,
    LETTER_LAST = 0xBF
};

static const char LOOK[] = "\xef\xb8\x8f";
static const char CAP[] = "\xe2\x83\xa3";
static const char FLAG_LETTER[] = "\xf0\x9f\x87";

static const char *const TAG_FLAGS[] = {
    "\xf0\x9f\x8f\xb4\xf3\xa0\x81\xa7\xf3\xa0\x81\xa2\xf3\xa0\x81\xa5\xf3\xa0\x81\xae\xf3\xa0\x81\xa7\xf3\xa0\x81\xbf",
    "\xf0\x9f\x8f\xb4\xf3\xa0\x81\xa7\xf3\xa0\x81\xa2\xf3\xa0\x81\xb3\xf3\xa0\x81\xa3\xf3\xa0\x81\xb4\xf3\xa0\x81\xbf",
    "\xf0\x9f\x8f\xb4\xf3\xa0\x81\xa7\xf3\xa0\x81\xa2\xf3\xa0\x81\xb7\xf3\xa0\x81\xac\xf3\xa0\x81\xb3\xf3\xa0\x81\xbf"};

static bool is_tag_flag(core_str_t text, size_t start) {
    if (start > text.len || text.len - start < FLAG_BYTES) return false;
    for (size_t flag = 0; flag < sizeof TAG_FLAGS / sizeof TAG_FLAGS[0]; flag++) {
        if (memcmp(text.ptr + start, TAG_FLAGS[flag], FLAG_BYTES) == 0) return true;
    }
    return false;
}

static bool in_tag_flag(core_str_t text, size_t place) {
    for (size_t sign = 1; sign < FLAG_SIGNS; sign++) {
        if (place >= sign * SIGN_BYTES && is_tag_flag(text, place - sign * SIGN_BYTES)) return true;
    }
    return false;
}

static bool after_picture(core_str_t text, size_t place) {
    const unsigned char *bytes = (const unsigned char *)text.ptr;
    for (size_t size = 1; size <= SIGN_BYTES && size <= place; size++) {
        if (json_utf8_seq_len(bytes + place - size, size) == size) return json_utf8_picture(bytes + place - size, size);
    }
    return false;
}

static bool is_flag_letter(core_str_t text, size_t start) {
    const uint8_t last = (uint8_t)text.ptr[start + SIGN_BYTES - 1u];
    return memcmp(text.ptr + start, FLAG_LETTER, sizeof FLAG_LETTER - 1u) == 0 && last >= LETTER_FIRST && last <= LETTER_LAST;
}

static bool after_letter_flag(core_str_t text, size_t place) {
    size_t letters = 0;
    while (place >= (letters + 1u) * SIGN_BYTES && is_flag_letter(text, place - (letters + 1u) * SIGN_BYTES)) letters++;
    return letters > 0u && letters % 2u == 0u;
}

static bool after_key_cap(core_str_t text, size_t place) {
    size_t key = 0;
    if (place < CAP_BYTES + 1u || memcmp(text.ptr + place - CAP_BYTES, CAP, CAP_BYTES) != 0) return false;
    key = place - CAP_BYTES;
    if (key > LOOK_BYTES && memcmp(text.ptr + key - LOOK_BYTES, LOOK, LOOK_BYTES) == 0) key -= LOOK_BYTES;
    return strchr("0123456789#*", text.ptr[key - 1u]) != NULL && text.ptr[key - 1u] != '\0';
}

bool text_signs_is_typed(core_str_t text, size_t place) {
    if (in_tag_flag(text, place)) return true;
    if (text.len - place < LOOK_BYTES || memcmp(text.ptr + place, LOOK, LOOK_BYTES) != 0) return false;
    return after_picture(text, place) || after_letter_flag(text, place) || after_key_cap(text, place) ||
           (place >= FLAG_BYTES && is_tag_flag(text, place - FLAG_BYTES));
}
