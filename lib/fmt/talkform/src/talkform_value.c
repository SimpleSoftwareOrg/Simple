#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/base/core/parse.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "lib/fmt/talkform/src/talkform_internal.h"

enum { LAST_CONTROL = 0x1F, DELETE_SIGN = 0x7F };

static const char path_signs[] = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._-";

static bool is_control(unsigned char sign) {
    return (sign <= LAST_CONTROL && sign != '\n') || sign == DELETE_SIGN;
}

size_t talkform_bad_byte(core_str_t text) {
    size_t place = 0;
    while (place < text.len) {
        const unsigned char *here = (const unsigned char *)text.ptr + place;
        size_t step = json_utf8_seq_len(here, text.len - place);
        if (step == 0 || is_control(*here)) return place;
        if (json_utf8_hidden(here, step) && !json_utf8_in_emoji((const unsigned char *)text.ptr, text.len, place)) return place;
        place += step;
    }
    return place;
}

static bool part_valid(core_str_t part) {
    for (size_t place = 0; place < part.len; place++) {
        if (part.ptr[place] == '\0' || strchr(path_signs, part.ptr[place]) == NULL) return false;
    }
    return part.len > 0 && !talkform_same(part, ".") && !talkform_same(part, "..");
}

static bool path_valid(core_str_t text) {
    core_str_t rest = text;
    core_str_t part;
    bool more = true;
    while (more) {
        more = core_str_split_once(rest, core_str_from_cstr("/"), &part, &rest);
        if (!part_valid(part)) return false;
    }
    return true;
}

static uint32_t choice_of(const talkform *form, core_str_t value) {
    for (uint32_t place = 0; place < form->choice_count; place++) {
        if (core_str_eq(form->choices[place], value)) return place + 1u;
    }
    return 0;
}

static bool number_of(core_str_t value, uint64_t least, uint64_t most, uint64_t *number) {
    return value.ptr[0] != '0' && core_parse_u64(value, number) && *number >= least && *number <= most;
}

static talkform_reason keep_kind(talkform *form, core_str_t value) {
    static const talkform_kind kinds[] = {TALKFORM_INTERFACE, TALKFORM_FINDING, TALKFORM_QUESTION, TALKFORM_ANSWER, TALKFORM_HANDOVER};
    for (size_t place = 0; place < sizeof kinds / sizeof kinds[0]; place++) {
        if (!talkform_same(value, talkform_kind_words[kinds[place]])) continue;
        form->kind = kinds[place];
        return TALKFORM_OK;
    }
    return TALKFORM_BAD_KIND;
}

static talkform_reason keep_choice(talkform *form, core_str_t value) {
    if (choice_of(form, value) > 0) return TALKFORM_SAME_CHOICE;
    form->choices[form->choice_count] = value;
    form->choice_count++;
    return TALKFORM_OK;
}

static talkform_reason keep_default(talkform *form, core_str_t value) {
    form->default_choice = choice_of(form, value);
    return form->default_choice > 0 ? TALKFORM_OK : TALKFORM_NO_SUCH_CHOICE;
}

static talkform_reason keep_minutes(talkform *form, core_str_t value) {
    uint64_t number = 0;
    if (!number_of(value, TALKFORM_MINUTES_LEAST, TALKFORM_MINUTES_MOST, &number) || !core_narrow_u32(number, &form->minutes)) {
        return TALKFORM_BAD_NUMBER;
    }
    return TALKFORM_OK;
}

static talkform_reason keep_undo(talkform *form, core_str_t value) {
    form->undo = talkform_same(value, "yes") ? TALKFORM_UNDO_YES : TALKFORM_UNDO_NO;
    if (form->undo == TALKFORM_UNDO_YES) return TALKFORM_OK;
    if (!talkform_same(value, "no")) return TALKFORM_BAD_VALUE;
    if (!talkform_same(form->choices[form->default_choice - 1u], "no")) return TALKFORM_DEFAULT_NOT_NO;
    return TALKFORM_OK;
}

static talkform_reason keep_word(talkform *form, talkform_field field, core_str_t value) {
    if (field == TALKFORM_WHERE && !path_valid(value)) return TALKFORM_BAD_PATH;
    form->values[field] = value;
    return TALKFORM_OK;
}

static bool has_outer_space(core_str_t value) {
    return value.ptr[0] == ' ' || value.ptr[value.len - 1u] == ' ';
}

talkform_reason talkform_keep(talkform *form, talkform_field field, core_str_t value) {
    if (value.len == 0) return TALKFORM_EMPTY;
    if (has_outer_space(value)) return TALKFORM_BAD_SPACE;
    switch (field) {
    case TALKFORM_KIND: return keep_kind(form, value);
    case TALKFORM_CHOICE: return keep_choice(form, value);
    case TALKFORM_DEFAULT: return keep_default(form, value);
    case TALKFORM_MINUTES: return keep_minutes(form, value);
    case TALKFORM_UNDO: return keep_undo(form, value);
    case TALKFORM_ASKED: return number_of(value, 1, INT64_MAX, &form->question) ? TALKFORM_OK : TALKFORM_BAD_NUMBER;
    default: return keep_word(form, field, value);
    }
}
