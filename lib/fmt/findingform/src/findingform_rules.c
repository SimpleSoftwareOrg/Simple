#include "lib/fmt/findingform/src/findingform_rules.h"

#include <stddef.h>

#include "lib/base/core/parse.h"
#include "lib/fmt/jutf8/jutf8.h"

enum { FIRST_SHOWN = 0x20, DELETE_SIGN = 0x7F };

const char *const findingform_words[FINDINGFORM_WORDS] = {
    [FINDINGFORM_WORD_BASE] = "base", [FINDINGFORM_WORD_PATCH] = "patch", [FINDINGFORM_WORD_VERDICT] = "verdict",
    [FINDINGFORM_WORD_MUST] = "must", [FINDINGFORM_WORD_NOTE] = "note",   [FINDINGFORM_WORD_END] = "end",
};

const char *const findingform_verdicts[FINDINGFORM_REPAIR + 1] = {
    [FINDINGFORM_NOT_SAID] = "",
    [FINDINGFORM_APPROVE] = "approve",
    [FINDINGFORM_REPAIR] = "repair",
};

bool findingform_is(core_str_t text, const char *wanted) {
    return core_str_eq(text, core_str_from_cstr(wanted));
}

bool findingform_split(core_str_t text, core_str_t *head, core_str_t *tail) {
    return core_str_split_once(text, core_str_from_cstr(" "), head, tail);
}

static bool take_nibble(char sign, uint32_t *nibble) {
    int value = core_parse_hex_nibble(sign);
    if (value < 0 || core_ascii_lower(sign) != sign) return false;
    *nibble = (uint32_t)value;
    return true;
}

bool findingform_take_hex(core_str_t text, uint8_t *bytes, size_t count) {
    uint32_t high = 0;
    uint32_t low = 0;
    if (text.ptr == NULL || text.len != 2u * count) return false;
    for (size_t place = 0; place < count; place++) {
        if (!take_nibble(text.ptr[2u * place], &high) || !take_nibble(text.ptr[2u * place + 1u], &low)) return false;
        bytes[place] = (high << 4u | low) & UINT8_MAX;
    }
    return true;
}

bool findingform_take_place(core_str_t text, uint32_t *place) {
    uint64_t number = 0;
    if (!core_parse_u64(text, &number) || number > UINT32_MAX) return false;
    if (text.len > 1u && text.ptr[0] == '0') return false;
    *place = number & UINT32_MAX;
    return true;
}

bool findingform_nonzero(const uint8_t *bytes, size_t count) {
    uint32_t any = 0;
    for (size_t place = 0; place < count; place++) any |= bytes[place];
    return any != 0u;
}

static bool is_shown(const unsigned char *bytes, size_t length, size_t place, size_t size) {
    if (size == 1u) return bytes[place] >= FIRST_SHOWN && bytes[place] != DELETE_SIGN;
    return size != 0u && (!json_utf8_hidden(bytes + place, size) || json_utf8_in_emoji(bytes, length, place));
}

static bool all_shown(core_str_t text) {
    const unsigned char *bytes = (const unsigned char *)text.ptr;
    size_t place = 0;
    while (place < text.len) {
        size_t size = json_utf8_seq_len(bytes + place, text.len - place);
        if (!is_shown(bytes, text.len, place, size)) return false;
        place += size;
    }
    return true;
}

static bool part_valid(core_str_t part) {
    return part.len != 0u && !findingform_is(part, ".") && !findingform_is(part, "..");
}

bool findingform_is_path(core_str_t path) {
    core_str_t rest = path;
    core_str_t part;
    bool more = true;
    if (path.ptr == NULL || path.len == 0u || path.len > FINDINGFORM_PATH_MAX) return false;
    if (findingform_is(path, "-")) return true;
    if (core_str_find(path, core_str_from_cstr(" ")) != CORE_NPOS || !all_shown(path)) return false;
    while (more) {
        more = core_str_split_once(rest, core_str_from_cstr("/"), &part, &rest);
        if (!part_valid(part)) return false;
    }
    return true;
}

bool findingform_is_why(core_str_t why) {
    if (why.ptr == NULL || why.len == 0u || why.len > FINDINGFORM_WHY_MAX) return false;
    if (why.ptr[0] == ' ' || why.ptr[why.len - 1u] == ' ') return false;
    return all_shown(why);
}

findingform_reason findingform_finding_fits(const findingform_finding *finding) {
    bool weighted = finding->weight == FINDINGFORM_MUST || finding->weight == FINDINGFORM_NOTE;
    if (!weighted || !findingform_is_path(finding->path) || !findingform_is_why(finding->why)) return FINDINGFORM_BAD_LINE;
    if (findingform_is(finding->path, "-") && finding->place != 0u) return FINDINGFORM_BAD_LINE;
    return FINDINGFORM_FINE;
}

bool findingform_contradiction(const findingform *form) {
    bool has_must = false;
    for (uint32_t place = 0; place < form->count; place++) {
        if (form->finding[place].weight == FINDINGFORM_MUST) has_must = true;
    }
    if (form->verdict == FINDINGFORM_APPROVE) return has_must;
    if (form->verdict == FINDINGFORM_REPAIR) return !has_must;
    return true;
}
