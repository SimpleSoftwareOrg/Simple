#include <string.h>

#include "lib/fmt/designform/src/designform_internal.h"
#include "lib/fmt/jutf8/jutf8.h"

enum { NUMBER_DIGITS = 4, SHORT_ID = 40, LONG_ID = 64, LAST_CONTROL = 0x1F, DELETE_SIGN = 0x7F };

static const char letters[] = "abcdefghijklmnopqrstuvwxyz";
static const char word_signs[] = "abcdefghijklmnopqrstuvwxyz0123456789_";
static const char path_signs[] = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._-";
static const char digits[] = "0123456789";
static const char hex_signs[] = "0123456789abcdef";

static bool only(core_str_t text, const char *signs) {
    for (size_t place = 0; place < text.len; place++) {
        if (text.ptr[place] == '\0' || strchr(signs, text.ptr[place]) == NULL) return false;
    }
    return text.len > 0;
}

static bool word_valid(core_str_t text) {
    return only(text, word_signs) && only((core_str_t){text.ptr, 1}, letters);
}

size_t designform_bad_byte(core_str_t text) {
    size_t place = 0;
    while (place < text.len) {
        const unsigned char *here = (const unsigned char *)text.ptr + place;
        size_t step = json_utf8_seq_len(here, text.len - place);
        if (step == 0 || *here <= LAST_CONTROL || *here == DELETE_SIGN) return place;
        if (json_utf8_hidden(here, step) && !json_utf8_in_emoji((const unsigned char *)text.ptr, text.len, place)) return place;
        place += step;
    }
    return place;
}

static bool name_valid(core_str_t text) {
    core_str_t rest = text;
    core_str_t word;
    bool more = true;
    if (text.len > DESIGNFORM_NAME_BYTES || designform_same(text, "none") || designform_same(text, "record")) return false;
    while (more) {
        more = core_str_split_once(rest, core_str_from_cstr("."), &word, &rest);
        if (!word_valid(word)) return false;
    }
    return true;
}

static bool number_valid(core_str_t text, char letter) {
    core_str_t number = {text.ptr + 1, text.len - 1u};
    return text.ptr[0] == letter && number.len <= NUMBER_DIGITS && only(number, digits) && number.ptr[0] != '0';
}

static bool thing_valid(core_str_t text) {
    static const char *const things[] = {"event", "screen", "rights", "money", "data"};
    for (size_t place = 0; place < sizeof things / sizeof things[0]; place++) {
        if (designform_same(text, things[place])) return true;
    }
    return false;
}

static bool path_valid(core_str_t text, size_t most) {
    core_str_t rest = text;
    core_str_t part;
    bool more = true;
    if (text.len > most) return false;
    while (more) {
        more = core_str_split_once(rest, core_str_from_cstr("/"), &part, &rest);
        if (!only(part, path_signs) || designform_same(part, ".") || designform_same(part, "..")) return false;
    }
    return true;
}

static bool test_valid(core_str_t rule, core_str_t test) {
    size_t head = rule.len;
    return test.len > head + 1u && only(test, word_signs) && test.ptr[0] == 'r' && test.ptr[head] == '_' &&
           memcmp(test.ptr + 1, rule.ptr + 1, head - 1u) == 0;
}

static bool has_field(core_str_t before, core_str_t wanted) {
    core_str_t name;
    core_str_t value;
    while (designform_field(&before, &name, &value)) {
        if (core_str_eq(name, wanted)) return true;
    }
    return false;
}

static designform_reason check_fields(core_str_t text, char mark, size_t *fault) {
    core_str_t rest = text;
    core_str_t name;
    core_str_t value;
    uint32_t count = 0;
    do {
        *fault = text.len - rest.len;
        if (count == DESIGNFORM_FIELDS) return DESIGNFORM_TOO_MANY;
        if (!designform_field(&rest, &name, &value) || !word_valid(name) || name.len > DESIGNFORM_NAME_BYTES) return DESIGNFORM_BAD_FIELD;
        if (name.ptr[name.len] != mark || value.len == 0) return DESIGNFORM_BAD_FIELD;
        if (*fault > 0 && has_field((core_str_t){text.ptr, *fault - 1u}, name)) return DESIGNFORM_TWICE;
        count++;
    } while (rest.len > 0);
    return DESIGNFORM_OK;
}

static designform_reason check_list(core_str_t text, size_t *fault) {
    core_str_t rest = text;
    core_str_t event;
    do {
        *fault = text.len - rest.len;
        if (!designform_listed(&rest, &event) || !name_valid(event)) return DESIGNFORM_BAD_NAME;
    } while (rest.len > 0);
    return DESIGNFORM_OK;
}

static designform_reason check_text(const designform_line *line, uint32_t slot, core_str_t text) {
    if (slot == SLOT_REASON && text.len == 0 && line->answer == DESIGNFORM_YES) return DESIGNFORM_OK;
    if (text.len == 0) return DESIGNFORM_NO_TEXT;
    if (text.ptr[0] == ' ' || text.ptr[text.len - 1u] == ' ') return DESIGNFORM_BAD_SPACE;
    return slot != SLOT_PROOF || line->answer != DESIGNFORM_YES || test_valid(line->name, text) ? DESIGNFORM_OK : DESIGNFORM_BAD_TEST;
}

designform_reason designform_check_rest(const designform_line *line, uint32_t slot, core_str_t text, size_t *fault) {
    *fault = 0;
    if (slot == SLOT_TYPES) return check_fields(text, ':', fault);
    if (slot == SLOT_SOME_VALUES && text.len == 0) return DESIGNFORM_OK;
    if (slot == SLOT_VALUES || slot == SLOT_SOME_VALUES) return check_fields(text, '=', fault);
    return slot == SLOT_LIST ? check_list(text, fault) : check_text(line, slot, text);
}

static bool id_valid(core_str_t text) {
    return only(text, hex_signs) && (text.len == SHORT_ID || text.len == LONG_ID);
}

static const designform_reason token_reasons[SLOT_TEXT] = {
    [SLOT_NAME] = DESIGNFORM_BAD_NAME,
    [SLOT_APP] = DESIGNFORM_BAD_NAME,
    [SLOT_RULE] = DESIGNFORM_BAD_NUMBER,
    [SLOT_EXAMPLE] = DESIGNFORM_BAD_NUMBER,
    [SLOT_THING] = DESIGNFORM_BAD_VALUE,
    [SLOT_PATH] = DESIGNFORM_BAD_PATH,
    [SLOT_FOLDER] = DESIGNFORM_BAD_PATH,
    [SLOT_ID] = DESIGNFORM_BAD_HASH,
    [SLOT_OTHER] = DESIGNFORM_BAD_NAME,
    [SLOT_PARTNER] = DESIGNFORM_BAD_NAME,
    [SLOT_PARENT] = DESIGNFORM_BAD_NAME,
    [SLOT_OF_RULE] = DESIGNFORM_BAD_NUMBER,
};

static bool token_valid(uint32_t slot, core_str_t text) {
    switch (token_reasons[slot]) {
    case DESIGNFORM_BAD_NUMBER: return number_valid(text, slot == SLOT_EXAMPLE ? 'X' : 'R');
    case DESIGNFORM_BAD_VALUE: return thing_valid(text);
    case DESIGNFORM_BAD_PATH: return path_valid(text, slot == SLOT_PATH ? DESIGNFORM_PATH_BYTES : DESIGNFORM_FOLDER_BYTES);
    case DESIGNFORM_BAD_HASH: return id_valid(text);
    default: return name_valid(text);
    }
}

designform_reason designform_check_token(uint32_t slot, core_str_t text) {
    return text.len > 0 && token_valid(slot, text) ? DESIGNFORM_OK : token_reasons[slot];
}
