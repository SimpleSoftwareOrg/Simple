#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/base/core/units.h"
#include "lib/ds/shrun/src/shrun_internal.h"

static bool is_meta(char byte) {
    return byte == '*' || byte == '?' || byte == '[' || byte == '\\';
}

bool shrun_text_byte(shrun *run, char byte) {
    if (run->text_length >= SHRUN_TEXT) return shrun_other(run);
    run->text[run->text_length] = byte;
    run->text_length++;
    return true;
}

bool shrun_text_add(shrun *run, core_str_t text) {
    if (text.len > SHRUN_TEXT - run->text_length) return shrun_other(run);
    if (text.len != 0) memcpy(run->text + run->text_length, text.ptr, text.len);
    run->text_length += text.len;
    return true;
}

bool shrun_text_guarded(shrun *run, core_str_t text) {
    for (size_t index = 0; index < text.len; index++) {
        if (is_meta(text.ptr[index]) && !shrun_text_byte(run, '\\')) return false;
        if (!shrun_text_byte(run, text.ptr[index])) return false;
    }
    return true;
}

bool shrun_text_status(shrun *run, uint8_t status) {
    static const char table[] = "0123456789";
    char digits[SHRUN_DIGITS_ROOM];
    size_t count = 0;
    do {
        digits[count] = table[status % CORE_DECIMAL_BASE];
        count++;
        status /= CORE_DECIMAL_BASE;
    } while (status != 0);
    while (count > 0) {
        count--;
        if (!shrun_text_byte(run, digits[count])) return false;
    }
    return true;
}

bool shrun_add_letter(shrun *run, char byte) {
    if (run->letter_count >= SHRUN_LETTERS) return shrun_other(run);
    run->letters[run->letter_count] = byte;
    run->letter_count++;
    return true;
}

bool shrun_add_word(shrun *run, core_str_t text) {
    uint32_t from = run->letter_count;
    if (run->word_count >= SHRUN_WORDS) return shrun_other(run);
    if (text.len > SHRUN_LETTERS - run->letter_count) return shrun_other(run);
    if (text.len != 0) memcpy(run->letters + from, text.ptr, text.len);
    run->letter_count += text.len & UINT32_MAX;
    run->words[run->word_count] = (core_str_t){text.len == 0 ? NULL : run->letters + from, text.len};
    run->word_count++;
    return true;
}

bool shrun_literal_put(shrun *run, core_str_t pattern) {
    uint32_t from = run->letter_count;
    size_t spot = 0;
    if (run->word_count >= SHRUN_WORDS) return shrun_other(run);
    while (spot < pattern.len) {
        if (pattern.ptr[spot] == '\\') spot++;
        if (spot >= pattern.len) break;
        if (!shrun_add_letter(run, pattern.ptr[spot])) return false;
        spot++;
    }
    run->words[run->word_count] = (core_str_t){run->letter_count == from ? NULL : run->letters + from, run->letter_count - from};
    run->word_count++;
    return true;
}

static bool emit_field(shrun *run, uint32_t limit) {
    core_str_t field = {run->text, run->text_length};
    uint32_t before = run->word_count;
    if (run->word_count >= limit) return shrun_other(run);
    shrun_spend(run, field.len);
    if (shrun_is_active(field)) {
        if (!shrun_glob(run, field, limit)) return false;
        if (run->word_count != before) return true;
    }
    return shrun_literal_put(run, field);
}

static bool expand_unquoted_var(shrun *run, core_str_t value, bool *started, uint32_t limit) {
    for (size_t index = 0; index < value.len; index++) {
        char byte = value.ptr[index];
        if (byte == '[' || byte == '\\') return shrun_other(run);
        if (byte != ' ' && byte != '\t' && byte != '\n') {
            if (!shrun_text_byte(run, byte)) return false;
            *started = true;
            continue;
        }
        shrun_spend(run, 1u);
        if (*started) {
            if (!emit_field(run, limit)) return false;
            run->text_length = 0;
            *started = false;
        }
    }
    return true;
}

static bool expand_atom(shrun *run, uint16_t piece) {
    const shline_node *node = &run->call.line->nodes[piece];
    if (node->kind == SHLINE_TEXT) return shrun_text_guarded(run, shline_text(run->call.line, piece));
    if (node->kind == SHLINE_STATUS) return shrun_text_status(run, run->status);
    if (node->kind == SHLINE_STAR) return shrun_text_byte(run, '*');
    if (node->kind == SHLINE_QUESTION) return shrun_text_byte(run, '?');
    if (node->kind == SHLINE_CLASS) {
        return shrun_text_byte(run, '[') && shrun_text_add(run, shline_text(run->call.line, piece)) && shrun_text_byte(run, ']');
    }
    return shrun_other(run);
}

static bool expand_piece(shrun *run, uint16_t piece, bool *started, uint32_t limit) {
    const shline_node *node = &run->call.line->nodes[piece];
    core_str_t value = {0};
    if (node->kind == SHLINE_BRACE) return true;
    if (node->kind == SHLINE_VARIABLE) {
        if (!shrun_value_find(run, shline_text(run->call.line, piece), &value)) return shrun_other(run);
        if (!node->quoted) return expand_unquoted_var(run, value, started, limit);
        *started = true;
        return shrun_text_guarded(run, value);
    }
    *started = true;
    return expand_atom(run, piece);
}

static bool node_piece_text(shrun *run, uint16_t spot) {
    const shline *line = run->call.line;
    shline_kind kind = line->nodes[spot].kind;
    core_str_t value = {0};
    if (kind == SHLINE_TEXT) return shrun_text_add(run, shline_text(line, spot));
    if (kind == SHLINE_STATUS) return shrun_text_status(run, run->status);
    if (kind == SHLINE_VARIABLE) {
        if (!shrun_value_find(run, shline_text(line, spot), &value)) return shrun_other(run);
        return shrun_text_add(run, value);
    }
    return shrun_other(run);
}

bool shrun_node_text(shrun *run, uint16_t node) {
    const shline *line = run->call.line;
    uint16_t spot = 0;
    if (!core_narrow_u16(node + 1u, &spot) || spot > SHLINE_NODES) return shrun_other(run);
    run->text_length = 0;
    while (spot < line->nodes[node].end) {
        if (!node_piece_text(run, spot)) return false;
        spot = line->nodes[spot].end;
    }
    shrun_spend(run, run->text_length);
    return true;
}

static bool expand_choice(shrun *run, uint16_t word, uint32_t limit) {
    shrun_way way = {0};
    uint16_t piece = 0;
    bool started = false;
    run->text_length = 0;
    shrun_way_begin(run, &way, word);
    while (shrun_way_next(run, &way, &piece)) {
        if (!expand_piece(run, piece, &started, limit)) return false;
    }
    return !started || emit_field(run, limit);
}

bool shrun_expand_word(shrun *run, uint16_t word, uint32_t limit) {
    for (uint16_t slot = word; slot < run->call.line->nodes[word].end; slot++) {
        run->chosen[slot] = 0;
    }
    for (size_t choices = 1;; choices++) {
        if (!expand_choice(run, word, limit)) return false;
        if (!shrun_next_choice(run, word)) return true;
        if (choices >= SHRUN_ARGUMENTS) return shrun_other(run);
        shrun_spend(run, SHRUN_STEP);
    }
}
