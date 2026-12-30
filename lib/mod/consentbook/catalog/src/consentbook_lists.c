#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "lib/mod/consentbook/catalog/src/consentbook_inner.h"

enum { DIGITS_AT = CONSENTBOOK_LANGUAGE_BYTES + 1, END_AT = DIGITS_AT + 2 * CONSENTBOOK_DIGEST_BYTES, LINE_BYTES = END_AT + 1 };

static bool is_digit(uint8_t sign) {
    return (sign >= '0' && sign <= '9') || (sign >= 'a' && sign <= 'f');
}

static bool is_line(const char *line) {
    uint8_t signs[LINE_BYTES];
    memcpy(signs, line, sizeof signs);
    if (!consentbook_is_language(line) || signs[CONSENTBOOK_LANGUAGE_BYTES] != ' ' || signs[END_AT] != '\n') return false;
    for (uint32_t place = DIGITS_AT; place < END_AT; place++) {
        if (!is_digit(signs[place])) return false;
    }
    return true;
}

static bool is_list(core_str_t list) {
    if (list.len % LINE_BYTES != 0) return false;
    for (size_t place = 0; place < list.len; place += LINE_BYTES) {
        const char *line = list.ptr + place;
        if (!is_line(line)) return false;
        if (place > 0 && memcmp(line - LINE_BYTES, line, CONSENTBOOK_LANGUAGE_BYTES) >= 0) return false;
    }
    return true;
}

static bool is_set(core_str_t list, const uint8_t *text) {
    uint8_t digest[SHA256_BYTES];
    return is_list(list) && sha256_of(list.ptr, list.len, digest) && memcmp(digest, text, sizeof digest) == 0;
}

static const char *line_of(core_str_t list, const char *language) {
    for (size_t place = 0; place < list.len; place += LINE_BYTES) {
        if (memcmp(list.ptr + place, language, CONSENTBOOK_LANGUAGE_BYTES) == 0) return list.ptr + place;
    }
    return NULL;
}

bool consentbook_same_words(const consentbook_answer *given, core_str_t answered, const uint8_t *text, core_str_t in_force) {
    const char *before;
    const char *now;
    if (!is_set(answered, given->text) || !is_set(in_force, text)) return false;
    before = line_of(answered, given->language);
    now = line_of(in_force, given->language);
    return before != NULL && now != NULL && memcmp(before, now, LINE_BYTES) == 0;
}
