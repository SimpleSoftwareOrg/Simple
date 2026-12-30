#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/base/core/parse.h"
#include "lib/fmt/appwire/src/appwire_internal.h"

enum { DELETE_SIGN = 0x7F };

typedef struct appwire_range {
    uint64_t least;
    uint64_t most;
} appwire_range;

static const char letters[] = "abcdefghijklmnopqrstuvwxyz";
static const char word_signs[] = "abcdefghijklmnopqrstuvwxyz0123456789_.";
static const char digits[] = "0123456789";

static const appwire_range ranges[SLOT_KINDS] = {
    [SLOT_NUMBER] = {0, 9007199254740991u},
    [SLOT_SECONDS] = {0, 253402300799u},
    [SLOT_TIME] = {0, APPWIRE_WAIT_MOST_MS},
    [SLOT_STEP] = {1, 9007199254740991u},
    [SLOT_LOOKS] = {0, 9007199254740991u},
    [SLOT_USER] = {1, APPWIRE_USERS},
    [SLOT_COUNT] = {1, APPWIRE_EXCHANGES},
    [SLOT_WORD] = {1, APPWIRE_WORD_BYTES},
    [SLOT_PLACE] = {1, APPWIRE_WORD_BYTES},
    [SLOT_FILE] = {1, APPWIRE_TEXT_BYTES},
    [SLOT_TEXT] = {1, APPWIRE_TEXT_BYTES},
    [SLOT_SAY] = {1, APPWIRE_SAY_BYTES},
    [SLOT_OUT] = {1, APPWIRE_OUT_BYTES},
};

static bool only(core_str_t text, const char *signs) {
    for (size_t place = 0; place < text.len; place++) {
        if (text.ptr[place] == '\0' || strchr(signs, text.ptr[place]) == NULL) return false;
    }
    return text.len > 0;
}

static bool word_fits(core_str_t text) {
    return only(text, word_signs) && only((core_str_t){text.ptr, 1}, letters);
}

static appwire_reason number_of(appwire_slot slot, core_str_t piece, uint64_t *number) {
    if (!only(piece, digits) || (piece.len > 1u && piece.ptr[0] == '0')) return APPWIRE_BAD_NUMBER;
    bool fits = core_parse_u64(piece, number) && *number >= ranges[slot].least && *number <= ranges[slot].most;
    return fits ? APPWIRE_FINE : APPWIRE_OUT_OF_RANGE;
}

static appwire_reason take_text(appwire_slot slot, core_str_t piece, appwire_line *line) {
    core_str_t *target = slot == SLOT_WORD ? &line->word : &line->text;
    if (slot == SLOT_PLACE) target = &line->place;
    if (piece.len > ranges[slot].most) return APPWIRE_TOO_LONG;
    if (slot <= SLOT_PLACE && !word_fits(piece)) return APPWIRE_BAD_WORD;
    if (slot <= SLOT_TEXT && memchr(piece.ptr, DELETE_SIGN, piece.len) != NULL) return APPWIRE_BAD_BYTE;
    *target = piece;
    return APPWIRE_FINE;
}

appwire_reason appwire_take(appwire_slot slot, core_str_t piece, appwire_line *line) {
    uint64_t number = 0;
    if (piece.len == 0) return APPWIRE_MISSING;
    if (slot >= SLOT_WORD) return take_text(slot, piece, line);
    line->unchecked = slot == SLOT_LOOKS && appwire_same(piece, "unchecked");
    if (line->unchecked) return APPWIRE_FINE;
    appwire_reason reason = number_of(slot, piece, &number);
    if (slot == SLOT_USER && !core_narrow_u32(number, &line->user)) return APPWIRE_OUT_OF_RANGE;
    if (slot == SLOT_COUNT && !core_narrow_u32(number, &line->count)) return APPWIRE_OUT_OF_RANGE;
    if (slot < SLOT_USER) line->number = number;
    return reason;
}
