#include <string.h>

#include "lib/fmt/jutf8/jutf8.h"
#include "lib/fmt/reldecl/src/reldecl_internal.h"

enum { LAST_CONTROL = 0x1F, DELETE_SIGN = 0x7F };

static const char letters[] = "abcdefghijklmnopqrstuvwxyz";
static const char word_signs[] = "abcdefghijklmnopqrstuvwxyz0123456789_";

static const char *const row_words[RELDECL_WORDS] = {
    [RELDECL_CHANGE] = "change", [RELDECL_NEW] = "new",     [RELDECL_UNREAD] = "unread", [RELDECL_TIME] = "time",
    [RELDECL_PERSON] = "person", [RELDECL_PLACE] = "place", [RELDECL_SAYS] = "says",     [RELDECL_FIGURE] = "figure",
};
static const char *const unit_words[RELDECL_UNITS] = {
    [RELDECL_UNIT_COUNT] = "count", [RELDECL_UNIT_SHARE] = "share", [RELDECL_UNIT_MS] = "ms"};
static const char *const worse_words[RELDECL_WORSES] = {[RELDECL_WORSE_UP] = "up", [RELDECL_WORSE_DOWN] = "down"};

const reldecl_choice reldecl_row_words = {row_words, RELDECL_WORDS};
const reldecl_choice reldecl_unit_words = {unit_words, RELDECL_UNITS};
const reldecl_choice reldecl_worse_words = {worse_words, RELDECL_WORSES};

bool reldecl_same(core_str_t text, const char *word) {
    return core_str_eq(text, core_str_from_cstr(word));
}

static bool only(core_str_t text, const char *signs) {
    for (size_t place = 0; place < text.len; place++) {
        if (text.ptr[place] == '\0' || strchr(signs, text.ptr[place]) == NULL) return false;
    }
    return text.len > 0;
}

static bool word_valid(core_str_t text) {
    return only(text, word_signs) && only((core_str_t){text.ptr, 1}, letters);
}

bool reldecl_name_valid(core_str_t text, size_t most) {
    core_str_t rest = text;
    core_str_t word;
    bool more = true;
    if (text.len > most) return false;
    while (more) {
        more = core_str_split_once(rest, core_str_from_cstr("."), &word, &rest);
        if (!word_valid(word)) return false;
    }
    return true;
}

bool reldecl_field_valid(core_str_t text) {
    return text.len <= RELDECL_NAME_BYTES && word_valid(text);
}

static bool bytes_valid(core_str_t text) {
    const unsigned char *bytes = (const unsigned char *)text.ptr;
    size_t step = 0;
    for (size_t place = 0; place < text.len; place += step) {
        step = json_utf8_seq_len(bytes + place, text.len - place);
        if (step == 0 || bytes[place] <= LAST_CONTROL || bytes[place] == DELETE_SIGN) return false;
        if (json_utf8_hidden(bytes + place, step) && !json_utf8_in_emoji(bytes, text.len, place)) return false;
    }
    return true;
}

bool reldecl_refuse(const reldecl_cursor *cursor, reldecl_reason reason, core_str_t word) {
    *cursor->why = (reldecl_refusal){reason, cursor->line, word};
    return false;
}

bool reldecl_line_ok(const reldecl_cursor *cursor) {
    core_str_t line = cursor->rest;
    if (!bytes_valid(line)) return reldecl_refuse(cursor, RELDECL_BAD_BYTE, (core_str_t){0});
    return (line.len > 0 && line.ptr[line.len - 1u] != ' ') || reldecl_refuse(cursor, RELDECL_BAD_SPACE, (core_str_t){0});
}

bool reldecl_next_word(reldecl_cursor *cursor, core_str_t *word) {
    *word = (core_str_t){0};
    if (cursor->rest.len == 0) return reldecl_refuse(cursor, RELDECL_MISSING, *word);
    (void)core_str_split_once(cursor->rest, core_str_from_cstr(" "), word, &cursor->rest);
    return word->len > 0 || reldecl_refuse(cursor, RELDECL_BAD_SPACE, *word);
}

bool reldecl_expect(reldecl_cursor *cursor, const char *wanted) {
    core_str_t word;
    if (!reldecl_next_word(cursor, &word)) return false;
    return reldecl_same(word, wanted) || reldecl_refuse(cursor, RELDECL_UNKNOWN_WORD, word);
}
