#include <stddef.h>
#include <string.h>

#include "lib/fmt/checkreport/src/checkreport_take.h"
#include "lib/fmt/sha256/sha256.h"

typedef struct checkreport_cursor {
    core_str_t whole;
    core_str_t line;
    core_str_t rest;
    uint32_t number;
    uint32_t single_at[CHECKREPORT_SINGLES];
} checkreport_cursor;

static checkreport_word word_of(core_str_t text) {
    uint32_t word = 0;
    while (word < CHECKREPORT_WORDS && !checkreport_is(text, checkreport_words[word])) word++;
    return word;
}

static checkreport_reason take_end(checkreport_cursor *cursor, core_str_t said, checkreport *report) {
    uint8_t wanted[SHA256_BYTES] = {0};
    uint8_t hash[SHA256_BYTES] = {0};
    size_t before = (size_t)(cursor->line.ptr - cursor->whole.ptr);
    if (!checkreport_take_hash(said, hash)) return CHECKREPORT_BAD_LINE;
    if (!sha256_of(cursor->whole.ptr, before, wanted)) return CHECKREPORT_BAD_END;
    if (memcmp(hash, wanted, sizeof wanted) != 0) return CHECKREPORT_BAD_END;
    for (uint32_t word = 0; word < CHECKREPORT_SINGLES; word++) {
        if (cursor->single_at[word] == 0) return CHECKREPORT_MISSING;
    }
    checkreport_word wrong = checkreport_contradiction(report);
    if (wrong != CHECKREPORT_WORDS) {
        cursor->number = cursor->single_at[wrong];
        return CHECKREPORT_CONTRADICTION;
    }
    cursor->number++;
    report->whole = cursor->rest.len == 0;
    return report->whole ? CHECKREPORT_FINE : CHECKREPORT_AFTER_END;
}

static checkreport_reason take_line(checkreport_cursor *cursor, checkreport *report) {
    core_str_t name;
    core_str_t rest;
    if (cursor->number == 1) return checkreport_is(cursor->line, "report 1") ? CHECKREPORT_FINE : CHECKREPORT_BAD_VERSION;
    (void)core_str_split_once(cursor->line, core_str_from_cstr(" "), &name, &rest);
    checkreport_word word = word_of(name);
    if (word == CHECKREPORT_WORDS) return CHECKREPORT_UNKNOWN_WORD;
    if (word == CHECKREPORT_WORD_END) return take_end(cursor, rest, report);
    if (word >= CHECKREPORT_SINGLES) return checkreport_take_listed(rest, word, report, cursor->number);
    if (cursor->single_at[word] != 0) return CHECKREPORT_TWICE;
    cursor->single_at[word] = cursor->number;
    return checkreport_take_single(rest, word, report);
}

static checkreport_reason take_lines(checkreport_cursor *cursor, checkreport *report) {
    while (cursor->rest.len > 0) {
        bool ended = core_str_split_once(cursor->rest, core_str_from_cstr("\n"), &cursor->line, &cursor->rest);
        cursor->number++;
        checkreport_reason reason = ended ? take_line(cursor, report) : CHECKREPORT_CUT;
        if (reason != CHECKREPORT_FINE) return reason;
    }
    cursor->number++;
    return report->whole ? CHECKREPORT_FINE : CHECKREPORT_CUT;
}

static checkreport_reason take_text(checkreport_cursor *cursor, checkreport *report) {
    if (cursor->whole.ptr == NULL || cursor->whole.len == 0) return CHECKREPORT_NO_TEXT;
    return cursor->whole.len > CHECKREPORT_BYTES ? CHECKREPORT_TOO_LONG : take_lines(cursor, report);
}

bool checkreport_read(core_str_t text, checkreport *report, checkreport_refusal *refusal) {
    checkreport_cursor cursor = {.whole = text, .rest = text};
    memset(report, 0, sizeof *report);
    *refusal = (checkreport_refusal){.reason = take_text(&cursor, report)};
    if (refusal->reason == CHECKREPORT_FINE) return true;
    refusal->line = cursor.number;
    memset(report, 0, sizeof *report);
    return false;
}
