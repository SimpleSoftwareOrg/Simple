#include <stddef.h>
#include <string.h>

#include "lib/base/core/hex.h"
#include "lib/fmt/findingform/src/findingform_rules.h"

typedef struct findingform_cursor {
    core_str_t whole;
    core_str_t line;
    core_str_t rest;
    uint32_t number;
    uint32_t single_at[FINDINGFORM_SINGLES];
} findingform_cursor;

static findingform_word word_of(core_str_t text) {
    uint32_t word = 0;
    while (word < FINDINGFORM_WORDS && !findingform_is(text, findingform_words[word])) word++;
    return word;
}

static bool take_verdict(core_str_t text, findingform *form) {
    for (findingform_verdict verdict = FINDINGFORM_APPROVE; verdict <= FINDINGFORM_REPAIR; verdict++) {
        if (findingform_is(text, findingform_verdicts[verdict])) form->verdict = verdict;
    }
    return form->verdict != FINDINGFORM_NOT_SAID;
}

static findingform_reason take_single(core_str_t rest, findingform_word word, findingform *form) {
    bool fits = false;
    if (word == FINDINGFORM_WORD_BASE) {
        fits = core_hex_read(form->base, rest, FINDINGFORM_BASE_BYTES) && findingform_nonzero(form->base, FINDINGFORM_BASE_BYTES);
    } else if (word == FINDINGFORM_WORD_PATCH) {
        fits = core_hex_read(form->patch, rest, FINDINGFORM_PATCH_BYTES) && findingform_nonzero(form->patch, FINDINGFORM_PATCH_BYTES);
    } else {
        fits = take_verdict(rest, form);
    }
    return fits ? FINDINGFORM_FINE : FINDINGFORM_BAD_LINE;
}

static findingform_reason take_finding(core_str_t rest, findingform_weight weight, findingform *form, uint32_t line) {
    core_str_t place_text;
    if (form->count == FINDINGFORM_MAX) return FINDINGFORM_TOO_MANY;
    findingform_finding *finding = &form->finding[form->count];
    finding->weight = weight;
    finding->line = line;
    if (!findingform_split(rest, &finding->path, &rest)) return FINDINGFORM_BAD_LINE;
    if (!findingform_split(rest, &place_text, &finding->why)) return FINDINGFORM_BAD_LINE;
    if (!findingform_take_place(place_text, &finding->place)) return FINDINGFORM_BAD_LINE;
    findingform_reason reason = findingform_finding_fits(finding);
    if (reason == FINDINGFORM_FINE) form->count++;
    return reason;
}

static findingform_reason take_end(findingform_cursor *cursor, core_str_t said, findingform *form) {
    uint32_t count = 0;
    if (!findingform_take_place(said, &count)) return FINDINGFORM_BAD_LINE;
    if (count != form->count) return FINDINGFORM_BAD_COUNT;
    for (uint32_t word = 0; word < FINDINGFORM_SINGLES; word++) {
        if (cursor->single_at[word] == 0u) return FINDINGFORM_MISSING;
    }
    if (findingform_contradiction(form)) {
        cursor->number = cursor->single_at[FINDINGFORM_WORD_VERDICT];
        return FINDINGFORM_CONTRADICTION;
    }
    cursor->number++;
    form->whole = cursor->rest.len == 0u;
    return form->whole ? FINDINGFORM_FINE : FINDINGFORM_AFTER_END;
}

static findingform_reason take_line(findingform_cursor *cursor, findingform *form) {
    core_str_t name;
    core_str_t rest;
    if (cursor->number == 1u) return findingform_is(cursor->line, "reading 1") ? FINDINGFORM_FINE : FINDINGFORM_BAD_VERSION;
    core_str_halve(cursor->line, core_str_from_cstr(" "), &name, &rest);
    findingform_word word = word_of(name);
    if (word == FINDINGFORM_WORDS) return FINDINGFORM_UNKNOWN_WORD;
    if (word == FINDINGFORM_WORD_END) return take_end(cursor, rest, form);
    if (word >= FINDINGFORM_SINGLES) {
        return take_finding(rest, word == FINDINGFORM_WORD_MUST ? FINDINGFORM_MUST : FINDINGFORM_NOTE, form, cursor->number);
    }
    if (cursor->single_at[word] != 0u) return FINDINGFORM_TWICE;
    cursor->single_at[word] = cursor->number;
    return take_single(rest, word, form);
}

static findingform_reason take_lines(findingform_cursor *cursor, findingform *form) {
    while (cursor->rest.len > 0u) {
        bool ended = core_str_split_once(cursor->rest, core_str_from_cstr("\n"), &cursor->line, &cursor->rest);
        cursor->number++;
        findingform_reason reason = ended ? take_line(cursor, form) : FINDINGFORM_CUT;
        if (reason != FINDINGFORM_FINE) return reason;
    }
    cursor->number++;
    return form->whole ? FINDINGFORM_FINE : FINDINGFORM_CUT;
}

static findingform_reason take_text(findingform_cursor *cursor, findingform *form) {
    if (cursor->whole.ptr == NULL || cursor->whole.len == 0u) return FINDINGFORM_NO_TEXT;
    return cursor->whole.len > FINDINGFORM_BYTES ? FINDINGFORM_TOO_LONG : take_lines(cursor, form);
}

bool findingform_read(core_str_t text, findingform *form, findingform_refusal *refusal) {
    findingform_cursor cursor = {.whole = text, .rest = text};
    memset(form, 0, sizeof *form);
    *refusal = (findingform_refusal){.reason = take_text(&cursor, form)};
    if (refusal->reason == FINDINGFORM_FINE) return true;
    refusal->line = cursor.number;
    memset(form, 0, sizeof *form);
    return false;
}
