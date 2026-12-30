#include "systems/money/pos/catalog/pos_reasons.h"
#include "systems/money/pos/items/src/items_part.h"

enum { SAID_TWO_FIRST = 0xC0, SAID_THREE_FIRST = 0xE0, SAID_FOUR_FIRST = 0xF0 };

enum { SAID_ONE = 1, SAID_TWO = 2, SAID_THREE = 3, SAID_FOUR = 4 };

static const char *const said_own[] = {POS_REASON_UNKNOWN_VALUE,  POS_REASON_TAKEN,     POS_REASON_EXTRAS,    POS_REASON_NAME_CUT,
                                       POS_REASON_MADE_A_NEW_ONE, POS_REASON_NO_ANSWER, POS_REASON_NOT_THERE, POS_REASON_CUT_LIST};

static bool said_is_own(core_str_t reason) {
    for (size_t index = 0; index < sizeof said_own / sizeof said_own[0]; index++) {
        if (core_str_eq(reason, core_str_from_cstr(said_own[index]))) return true;
    }
    return false;
}

static size_t said_letter(unsigned char lead) {
    if (lead >= SAID_FOUR_FIRST) return SAID_FOUR;
    if (lead >= SAID_THREE_FIRST) return SAID_THREE;
    return lead >= SAID_TWO_FIRST ? SAID_TWO : SAID_ONE;
}

static bool said_is_cut(core_str_t reason) {
    size_t widest = 1;
    for (size_t index = 0; index < reason.len; index++) {
        size_t letter = said_letter((unsigned char)reason.ptr[index]);
        if (letter > widest) widest = letter;
    }
    return reason.len + widest > POS_REASON_BYTES;
}

static core_str_t said_without_end_spaces(core_str_t text) {
    while (text.len > 0 && text.ptr[text.len - 1u] == ' ') text.len--;
    return text;
}

items_said items_said_of(uint8_t state, core_str_t reason) {
    items_said said = {.till = items_empty_text(), .own = items_empty_text()};
    if (reason.len == 0) return said;
    if (state != POS_STATE_FAILED || said_is_own(reason)) {
        said.own = reason;
        return said;
    }
    said.till = said_without_end_spaces(reason);
    said.cut = said_is_cut(reason);
    return said;
}
