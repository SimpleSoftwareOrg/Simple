#include <string.h>

#include "lib/ds/shfind/src/shfind_internal.h"

enum { NAME_END = sizeof ":]" - 1 };

static size_t behind_member(core_str_t text, size_t index) {
    core_str_t rest = shfind_behind(text, index);
    if (!core_str_starts_with(rest, core_str_from_cstr("[:"))) return index + 1u;
    size_t name = core_str_find(rest, core_str_from_cstr(":]"));
    return name == CORE_NPOS ? index + 1u : index + name + NAME_END;
}

static size_t bracket_end(core_str_t text, size_t place) {
    size_t index = place + 1u;
    if (index < text.len && text.ptr[index] == '^') index++;
    if (index < text.len && text.ptr[index] == ']') index++;
    while (index < text.len && text.ptr[index] != ']') index = behind_member(text, index);
    return index < text.len ? index + 1u : text.len;
}

static size_t count_end(core_str_t text, size_t place, bool extended) {
    core_str_t end = core_str_from_cstr(extended ? "}" : "\\}");
    size_t index = place;
    while (index < text.len && (shfind_is_digit(shfind_byte(text, index)) || text.ptr[index] == ',')) index++;
    return index != place && core_str_starts_with(shfind_behind(text, index), end) ? index + end.len : place;
}

static shfind_sign_kind operator_kind(uint8_t byte) {
    switch (byte) {
    case '(':
        return SHFIND_SIGN_OPEN;
    case ')':
        return SHFIND_SIGN_CLOSE;
    case '|':
        return SHFIND_SIGN_BAR;
    case '{':
        return SHFIND_SIGN_BRACE;
    default:
        return SHFIND_SIGN_REPEAT;
    }
}

static shfind_sign take_operator(core_str_t text, bool extended, size_t *place) {
    size_t begin = *place;
    shfind_sign sign = {.kind = operator_kind(shfind_byte(text, begin))};
    ++*place;
    if (sign.kind == SHFIND_SIGN_BRACE) {
        size_t end = count_end(text, *place, extended);
        if (end != *place) sign.kind = SHFIND_SIGN_REPEAT;
        *place = end;
    }
    sign.text = shfind_part(text, begin, *place);
    return sign;
}

static uint32_t uses_of(char letter) {
    uint32_t rest = shfind_one_of(letter, "WSD") ? SHFIND_USES_REST : 0;
    if (shfind_one_of(letter, "sS")) return rest | SHFIND_USES_SPACES;
    return rest | (shfind_one_of(letter, "dD") ? SHFIND_USES_DIGITS : SHFIND_USES_WORDS);
}

static shfind_sign take_letter(core_str_t text, size_t *place) {
    char letter = text.ptr[*place];
    ++*place;
    return (shfind_sign){.kind = shfind_one_of(letter, "bB<>") ? SHFIND_SIGN_EDGE : SHFIND_SIGN_SET, .uses = uses_of(letter)};
}

static uint32_t names_used(core_str_t whole) {
    uint32_t uses = 0;
    core_str_t name = {0};
    while (core_str_split_once(whole, core_str_from_cstr("[:"), NULL, &whole)) {
        core_str_halve(whole, core_str_from_cstr(":]"), &name, NULL);
        if (shfind_is(name, "digit") || shfind_is(name, "xdigit")) continue;
        uses |= shfind_is(name, "space") ? SHFIND_USES_SPACES : SHFIND_USES_NAMES;
    }
    return uses;
}

static shfind_sign take_bracket(core_str_t text, size_t *place) {
    size_t begin = *place;
    *place = bracket_end(text, begin);
    core_str_t whole = shfind_part(text, begin, *place);
    uint32_t rest = core_str_starts_with(whole, core_str_from_cstr("[^")) ? SHFIND_USES_REST : 0;
    return (shfind_sign){SHFIND_SIGN_SET, names_used(whole) | rest, whole};
}

static shfind_sign take_plain(core_str_t text, size_t *place) {
    size_t begin = *place;
    ++*place;
    while (shfind_is_rest(text, *place)) ++*place;
    return (shfind_sign){.kind = SHFIND_SIGN_PLAIN, .text = shfind_part(text, begin, *place)};
}

static shfind_sign take_bare(core_str_t text, size_t *place) {
    char byte = text.ptr[*place];
    if (byte == '[') return take_bracket(text, place);
    if (!shfind_one_of(byte, ".^$\n")) return take_plain(text, place);
    ++*place;
    if (byte == '\n') return (shfind_sign){.kind = SHFIND_SIGN_BAR};
    if (byte == '.') return (shfind_sign){.kind = SHFIND_SIGN_SET, .uses = SHFIND_USES_REST};
    return (shfind_sign){.kind = SHFIND_SIGN_EDGE};
}

shfind_sign shfind_next_sign(core_str_t text, bool extended, size_t *place) {
    bool escaped = text.ptr[*place] == '\\' && *place + 1u < text.len;
    if (escaped) ++*place;
    char byte = text.ptr[*place];
    bool operates = byte == '*' ? !escaped : shfind_one_of(byte, "(){|+?") && escaped != extended;
    if (operates) return take_operator(text, extended, place);
    if (!escaped) return take_bare(text, place);
    if (shfind_one_of(byte, "<>") || shfind_is_letter(shfind_byte(text, *place))) return take_letter(text, place);
    return take_plain(text, place);
}

static bool bracket_ok(core_str_t whole) {
    static const char *const doubled[] = {"&&", "--", "~~"};
    if (whole.len == 0 || whole.ptr[0] != '[') return true;
    for (size_t index = 0; index < sizeof doubled / sizeof doubled[0]; index++) {
        if (core_str_find(whole, core_str_from_cstr(doubled[index])) != CORE_NPOS) return false;
    }
    for (size_t index = 1; index < whole.len; index++) {
        if (whole.ptr[index] == '[' && whole.ptr[index + 1u] != ':') return false;
    }
    return true;
}

static bool repeat_ok(core_str_t text, shfind_sign sign, size_t place, bool atom) {
    if (!atom || sign.kind == SHFIND_SIGN_BRACE) return false;
    if (sign.text.len > 1 && sign.text.ptr[1] == ',') return false;
    return place == text.len || text.ptr[place] != '?';
}

static bool repeats(shfind_sign_kind kind) {
    return kind == SHFIND_SIGN_REPEAT || kind == SHFIND_SIGN_BRACE;
}

static bool ripgrep_ok(core_str_t text, shfind_sign sign, size_t place, bool atom) {
    if (repeats(sign.kind)) return repeat_ok(text, sign, place, atom);
    return sign.kind != SHFIND_SIGN_SET || bracket_ok(sign.text);
}

static bool moves_depth(size_t *depth, shfind_sign_kind kind) {
    if (kind == SHFIND_SIGN_CLOSE) {
        if (*depth == 0) return false;
        --*depth;
    }
    if (kind == SHFIND_SIGN_OPEN) ++*depth;
    return true;
}

static bool is_atom(shfind_sign_kind kind) {
    return kind != SHFIND_SIGN_EDGE && kind != SHFIND_SIGN_OPEN && kind != SHFIND_SIGN_BAR;
}

bool shfind_syntax_ok(core_str_t text, bool extended, bool ripgrep) {
    size_t place = 0;
    size_t depth = 0;
    bool atom = false;
    while (place < text.len) {
        shfind_sign sign = shfind_next_sign(text, extended, &place);
        if (ripgrep && !ripgrep_ok(text, sign, place, atom)) return false;
        if (extended && !atom && repeats(sign.kind)) return false;
        if (!moves_depth(&depth, sign.kind)) return false;
        atom = is_atom(sign.kind);
    }
    return depth == 0;
}
