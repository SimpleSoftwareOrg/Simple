#include "lib/fmt/appwire/src/appwire_internal.h"

const appwire_row appwire_rows[APPWIRE_KINDS] = {
    [APPWIRE_NO_KIND] = {"", {SLOT_NONE}},
    [APPWIRE_OPEN] = {"open", {SLOT_NUMBER}},
    [APPWIRE_LOAD] = {"load", {SLOT_FILE}},
    [APPWIRE_START] = {"start", {SLOT_NONE}},
    [APPWIRE_USER] = {"user", {SLOT_USER}},
    [APPWIRE_LEAVE] = {"leave", {SLOT_USER}},
    [APPWIRE_SAY] = {"say", {SLOT_USER, SLOT_SAY}},
    [APPWIRE_WAIT] = {"wait", {SLOT_TIME}},
    [APPWIRE_OUTSIDE] = {"outside", {SLOT_WORD, SLOT_COUNT, SLOT_TIME}},
    [APPWIRE_AGAIN] = {"again", {SLOT_NONE}},
    [APPWIRE_CRASH] = {"crash", {SLOT_STEP}},
    [APPWIRE_WALL] = {"wall", {SLOT_SECONDS}},
    [APPWIRE_JUDGE] = {"judge", {SLOT_NONE}},
    [APPWIRE_END] = {"end", {SLOT_NONE}},
    [APPWIRE_OUT] = {"out", {SLOT_USER, SLOT_OUT}},
    [APPWIRE_SEEN] = {"seen", {SLOT_WORD, SLOT_NUMBER}},
    [APPWIRE_FOUND] = {"found", {SLOT_WORD, SLOT_PLACE, SLOT_TEXT}},
    [APPWIRE_JUDGED] = {"judged", {SLOT_WORD, SLOT_LOOKS}},
    [APPWIRE_STOPPED] = {"stopped", {SLOT_TEXT}},
    [APPWIRE_DONE] = {"done", {SLOT_NUMBER}},
};

static const char *const reason_texts[APPWIRE_REASONS] = {
    [APPWIRE_FINE] = "",
    [APPWIRE_NO_LINE_FEED] = "the line feed at the end is missing",
    [APPWIRE_BAD_BYTE] = "a control character",
    [APPWIRE_UNKNOWN_WORD] = "an unknown word",
    [APPWIRE_MISSING] = "an argument is missing",
    [APPWIRE_TOO_MANY] = "too many arguments",
    [APPWIRE_BAD_NUMBER] = "not a number",
    [APPWIRE_OUT_OF_RANGE] = "a number out of range",
    [APPWIRE_BAD_WORD] = "not a word of small letters, digits, _ and dots",
    [APPWIRE_TOO_LONG] = "an argument is too long",
};

bool appwire_same(core_str_t text, const char *word) {
    return core_str_eq(text, core_str_from_cstr(word));
}

const char *appwire_reason_text(appwire_reason reason) {
    uint32_t place = reason;
    return place < APPWIRE_REASONS ? reason_texts[place] : "";
}
