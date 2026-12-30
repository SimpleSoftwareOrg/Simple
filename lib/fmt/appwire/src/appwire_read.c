#include "lib/fmt/appwire/src/appwire_internal.h"

enum { FIRST_PRINTED = 0x20 };

static bool has_control(core_str_t text) {
    const unsigned char *bytes = (const unsigned char *)text.ptr;
    for (size_t place = 0; place < text.len; place++) {
        if (bytes[place] < FIRST_PRINTED) return true;
    }
    return false;
}

static appwire_kind kind_of(core_str_t word, appwire_side side) {
    appwire_kind first = side == APPWIRE_TO_APP ? APPWIRE_OPEN : APPWIRE_OUT;
    appwire_kind after = side == APPWIRE_TO_APP ? APPWIRE_OUT : APPWIRE_KINDS;
    for (appwire_kind kind = first; kind < after; kind++) {
        if (appwire_same(word, appwire_rows[kind].word)) return kind;
    }
    return APPWIRE_NO_KIND;
}

static appwire_reason read_slots(const appwire_slot *slots, core_str_t rest, bool more, appwire_line *line) {
    for (; *slots != SLOT_NONE; slots++) {
        core_str_t piece = rest;
        if (!more) return *slots == SLOT_STEP ? APPWIRE_FINE : APPWIRE_MISSING;
        more = *slots < SLOT_TEXT && core_str_split_once(rest, core_str_from_cstr(" "), &piece, &rest);
        appwire_reason reason = appwire_take(*slots, piece, line);
        if (reason != APPWIRE_FINE) return reason;
    }
    return more ? APPWIRE_TOO_MANY : APPWIRE_FINE;
}

static appwire_reason read_words(core_str_t text, appwire_side side, appwire_line *line) {
    core_str_t word;
    core_str_t rest;
    bool more = core_str_split_once(text, core_str_from_cstr(" "), &word, &rest);
    if (has_control(text)) return APPWIRE_BAD_BYTE;
    line->kind = kind_of(word, side);
    if (line->kind == APPWIRE_NO_KIND) return APPWIRE_UNKNOWN_WORD;
    return read_slots(appwire_rows[line->kind].slots, rest, more, line);
}

appwire_reason appwire_read(core_str_t text, appwire_side side, appwire_line *line) {
    appwire_reason reason = APPWIRE_NO_LINE_FEED;
    *line = (appwire_line){0};
    if (text.len > 0 && text.ptr[text.len - 1u] == '\n') reason = read_words((core_str_t){text.ptr, text.len - 1u}, side, line);
    if (reason != APPWIRE_FINE) *line = (appwire_line){0};
    return reason;
}
