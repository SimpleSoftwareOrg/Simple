#include <string.h>

#include "lib/base/core/parse.h"
#include "lib/fmt/designform/src/designform_internal.h"

bool designform_refuse(const designform_cursor *cursor, designform_reason reason, size_t place) {
    uint32_t before = place & UINT32_MAX;
    *cursor->why = (designform_refusal){reason, cursor->number, before + 1u};
    return false;
}

static core_str_t rest_of(const designform_cursor *cursor) {
    return (core_str_t){cursor->line.ptr + cursor->at, cursor->line.len - cursor->at};
}

static void pass_by(designform_cursor *cursor, size_t length) {
    size_t end = cursor->at + length;
    cursor->at = end < cursor->line.len ? end + 1u : end;
}

static bool read_token(designform_cursor *cursor, core_str_t *token) {
    core_str_t after;
    size_t start = cursor->at;
    if (start == cursor->line.len) return designform_refuse(cursor, DESIGNFORM_BAD_SHAPE, start);
    (void)core_str_split_once(rest_of(cursor), core_str_from_cstr(" "), token, &after);
    pass_by(cursor, token->len);
    return token->len > 0 || designform_refuse(cursor, DESIGNFORM_BAD_SPACE, start);
}

static bool read_choice(designform_cursor *cursor, uint32_t slot, designform_line *line) {
    core_str_t rest = rest_of(cursor);
    uint8_t *mark = designform_mark(line, slot);
    for (uint8_t value = 1; rest.len > 0 && designform_choice(slot, value) != NULL; value++) {
        core_str_t word = core_str_from_cstr(designform_choice(slot, value));
        if (core_str_starts_with(rest, word) && (rest.len == word.len || rest.ptr[word.len] == ' ')) {
            if (mark != NULL) *mark = value;
            pass_by(cursor, word.len);
            return true;
        }
    }
    return designform_refuse(cursor, mark != NULL && rest.len > 0 ? DESIGNFORM_BAD_VALUE : DESIGNFORM_BAD_SHAPE, cursor->at);
}

static bool read_hash(designform_cursor *cursor, designform_line *line) {
    size_t start = cursor->at;
    core_str_t token;
    if (!read_token(cursor, &token)) return false;
    if (token.len != 2u * sizeof line->hash || designform_check_token(SLOT_ID, token) != DESIGNFORM_OK) {
        return designform_refuse(cursor, DESIGNFORM_BAD_HASH, start);
    }
    for (size_t place = 0; place < sizeof line->hash; place++) {
        int high = core_parse_hex_nibble(token.ptr[2u * place]);
        int low = core_parse_hex_nibble(token.ptr[2u * place + 1u]);
        line->hash[place] = (((uint32_t)high << 4u) | (uint32_t)low) & UINT8_MAX;
    }
    return true;
}

static bool read_bytes(designform_cursor *cursor, designform_line *line) {
    size_t start = cursor->at;
    uint64_t bytes = 0;
    core_str_t token;
    if (!read_token(cursor, &token)) return false;
    if (!core_parse_u64(token, &bytes) || bytes > UINT32_MAX || (token.len > 1u && token.ptr[0] == '0')) {
        return designform_refuse(cursor, DESIGNFORM_BAD_NUMBER, start);
    }
    line->bytes = bytes & UINT32_MAX;
    return true;
}

static bool read_token_span(designform_cursor *cursor, uint32_t slot, designform_line *line) {
    size_t start = cursor->at;
    const char *stand_in = designform_stand_in(slot);
    designform_reason reason = DESIGNFORM_OK;
    core_str_t token;
    if (!read_token(cursor, &token)) return false;
    if (stand_in != NULL && designform_same(token, stand_in)) token.len = 0;
    else reason = designform_check_token(slot, token);
    *designform_span(line, slot) = token;
    return reason == DESIGNFORM_OK || designform_refuse(cursor, reason, start);
}

static bool read_rest(designform_cursor *cursor, uint32_t slot, designform_line *line) {
    size_t fault = 0;
    size_t start = cursor->at;
    core_str_t rest = rest_of(cursor);
    designform_reason reason = designform_check_rest(line, slot, rest, &fault);
    line->text = rest;
    cursor->at = cursor->line.len;
    return reason == DESIGNFORM_OK || designform_refuse(cursor, reason, start + fault);
}

static bool read_slot(designform_cursor *cursor, uint32_t slot, designform_line *line) {
    if (cursor->at < cursor->line.len && cursor->line.ptr[cursor->at] == ' ') {
        return designform_refuse(cursor, DESIGNFORM_BAD_SPACE, cursor->at);
    }
    if (slot == SLOT_HASH) return read_hash(cursor, line);
    if (slot == SLOT_BYTES) return read_bytes(cursor, line);
    if (slot > SLOT_BYTES) return read_choice(cursor, slot, line);
    return slot >= SLOT_TEXT ? read_rest(cursor, slot, line) : read_token_span(cursor, slot, line);
}

static bool find_word(designform_kind kind, core_str_t token, uint8_t *word) {
    for (uint8_t place = 0; place < DESIGNFORM_WORDS; place++) {
        if (designform_fits_kind(&designform_rows[place], kind) && designform_same(token, designform_rows[place].word)) {
            *word = place;
            return true;
        }
    }
    return false;
}

static bool read_line(designform *form, designform_cursor *cursor) {
    core_str_t token;
    if (form->count == DESIGNFORM_LINES) return designform_refuse(cursor, DESIGNFORM_TOO_MANY, 0);
    designform_line *line = &form->lines[form->count];
    *line = (designform_line){.number = cursor->number};
    if (!read_token(cursor, &token)) return false;
    if (!find_word(form->kind, token, &line->word)) return designform_refuse(cursor, DESIGNFORM_UNKNOWN_WORD, 0);
    const uint8_t *slots = designform_rows[line->word].slots;
    for (size_t place = 0; place < DESIGNFORM_SLOTS && slots[place] != SLOT_END; place++) {
        if (!read_slot(cursor, slots[place], line)) return false;
    }
    if (cursor->at != cursor->line.len) return designform_refuse(cursor, DESIGNFORM_BAD_SHAPE, cursor->at);
    if (!designform_admit(form, line, cursor)) return false;
    form->count++;
    return true;
}

static bool read_kind(designform *form, designform_cursor *cursor) {
    static const designform_kind kinds[] = {DESIGNFORM_ANALYSIS, DESIGNFORM_DESIGN, DESIGNFORM_CARD, DESIGNFORM_TREE, DESIGNFORM_SET, DESIGNFORM_RESULT};
    core_str_t token;
    if (!read_token(cursor, &token)) return false;
    if (!designform_same(token, "kind")) return designform_refuse(cursor, DESIGNFORM_UNKNOWN_WORD, 0);
    core_str_t kind = rest_of(cursor);
    for (size_t place = 0; place < sizeof kinds / sizeof kinds[0]; place++) {
        if (designform_same(kind, designform_kind_words[kinds[place]])) {
            form->kind = kinds[place];
            return true;
        }
    }
    return designform_refuse(cursor, DESIGNFORM_BAD_KIND, cursor->at);
}

static bool read_version(designform_cursor *cursor) {
    core_str_t token;
    if (!read_token(cursor, &token)) return false;
    if (!designform_same(token, "form")) return designform_refuse(cursor, DESIGNFORM_UNKNOWN_WORD, 0);
    return designform_same(rest_of(cursor), "1") || designform_refuse(cursor, DESIGNFORM_BAD_VERSION, cursor->at);
}

static bool line_valid(const designform_cursor *cursor) {
    core_str_t line = cursor->line;
    size_t bad = designform_bad_byte(line);
    if (bad < line.len) return designform_refuse(cursor, DESIGNFORM_BAD_BYTE, bad);
    if (line.len == 0) return designform_refuse(cursor, DESIGNFORM_BAD_SPACE, 0);
    return line.ptr[line.len - 1u] != ' ' || designform_refuse(cursor, DESIGNFORM_BAD_SPACE, line.len - 1u);
}

static bool read_lines(core_str_t text, designform *form, designform_cursor *cursor) {
    core_str_t rest = text;
    while (rest.len > 0) {
        bool ended = core_str_split_once(rest, core_str_from_cstr("\n"), &cursor->line, &rest);
        cursor->at = 0;
        cursor->number++;
        if (!line_valid(cursor)) return false;
        if (!ended) return designform_refuse(cursor, DESIGNFORM_CUT, cursor->line.len);
        if (cursor->number == 1) {
            if (!read_version(cursor)) return false;
        } else if (form->kind == DESIGNFORM_NO_KIND) {
            if (!read_kind(form, cursor)) return false;
        } else if (!read_line(form, cursor)) {
            return false;
        }
    }
    cursor->number++;
    return designform_whole(form, cursor);
}

bool designform_read(core_str_t text, designform *form, designform_refusal *why) {
    designform_cursor cursor = {.why = why};
    if (form != NULL) memset(form, 0, sizeof *form);
    if (why == NULL) return false;
    *why = (designform_refusal){0};
    if (form == NULL || (text.ptr == NULL && text.len > 0)) why->reason = DESIGNFORM_BAD_ARGUMENT;
    else if (text.len == 0 || text.len > DESIGNFORM_BYTES) why->reason = DESIGNFORM_BAD_SIZE;
    else if (read_lines(text, form, &cursor)) return true;
    if (form != NULL) memset(form, 0, sizeof *form);
    return false;
}
