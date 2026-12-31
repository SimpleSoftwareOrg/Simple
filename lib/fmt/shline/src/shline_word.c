#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/fmt/shline/src/shline_internal.h"

static bool shline_name(shline_reader *reader, uint16_t node) {
    while (shline_in_name(shline_look(&reader->cursor))) {
        shline_store(reader, node, shline_take(&reader->cursor));
    }
    if (core_str_eq(shline_text(reader->line, node), core_str_from_cstr("_"))) {
        return shline_refuse(reader, reader->line->nodes[node].place);
    }
    return true;
}

static bool shline_braced(shline_reader *reader, uint16_t node, size_t place) {
    uint8_t byte;
    shline_pass(&reader->cursor);
    if (shline_begins_name(shline_look(&reader->cursor)) && !shline_name(reader, node)) {
        return false;
    }
    byte = shline_look(&reader->cursor);
    if (byte == '\0' && !reader->behind) {
        return shline_break(reader, SHLINE_NAME_OPEN, place);
    }
    if (byte != '}' || reader->line->nodes[node].length == 0u) {
        return shline_refuse(reader, place);
    }
    shline_pass(&reader->cursor);
    return true;
}

static bool shline_variable(shline_reader *reader, bool quoted, size_t place) {
    uint16_t node = 0;
    if (!shline_add(reader, SHLINE_VARIABLE, &node)) {
        return false;
    }
    reader->line->nodes[node].place = core_at_most_u32(place, SHLINE_BYTES);
    reader->line->nodes[node].quoted = quoted;
    if (shline_look(&reader->cursor) == '{') {
        return shline_braced(reader, node, place);
    }
    if (!shline_name(reader, node)) {
        return false;
    }
    if (!quoted) {
        reader->bare = reader->cursor.cur;
    }
    return true;
}

static bool shline_status(shline_reader *reader, bool quoted, size_t place) {
    uint16_t node = 0;
    if (!shline_add(reader, SHLINE_STATUS, &node)) {
        return false;
    }
    reader->line->nodes[node].place = core_at_most_u32(place, SHLINE_BYTES);
    reader->line->nodes[node].quoted = quoted;
    shline_pass(&reader->cursor);
    return true;
}

bool shline_dollar(shline_reader *reader, bool quoted) {
    size_t place = reader->cursor.cur;
    uint8_t byte;
    shline_pass(&reader->cursor);
    byte = shline_look(&reader->cursor);
    if (byte == '?') {
        return shline_status(reader, quoted, place);
    }
    if (byte == '{' || shline_begins_name(byte)) {
        return shline_variable(reader, quoted, place);
    }
    if (!quoted || shline_one_of(byte, "([@*#-$!0123456789")) {
        return shline_refuse(reader, place);
    }
    return shline_put(reader, '$');
}

static bool shline_soft_escape(shline_reader *reader, const char *escapes) {
    shline_cursor *cursor = &reader->cursor;
    cursor->cur++;
    if (cursor->cur < cursor->stop && shline_one_of((uint8_t)cursor->bytes[cursor->cur], escapes)) {
        cursor->cur++;
        return shline_put(reader, (uint8_t)cursor->bytes[cursor->cur - 1u]);
    }
    return shline_put(reader, '\\');
}

bool shline_soft(shline_reader *reader, const char *escapes) {
    uint8_t byte = shline_look(&reader->cursor);
    reader->begin = reader->cursor.cur;
    if (byte == '\\') {
        return shline_soft_escape(reader, escapes);
    }
    if (byte == '$') {
        return shline_dollar(reader, true);
    }
    if (byte == '`') {
        return shline_refuse(reader, reader->cursor.cur);
    }
    return shline_put(reader, shline_take(&reader->cursor));
}

static bool shline_double(shline_reader *reader) {
    size_t place = reader->cursor.cur;
    uint16_t before = reader->line->count;
    uint8_t byte;
    shline_pass(&reader->cursor);
    for (byte = shline_look(&reader->cursor); byte != '"'; byte = shline_look(&reader->cursor)) {
        if (byte == '\0') {
            return shline_break(reader, SHLINE_QUOTE_OPEN, place);
        }
        if (!shline_soft(reader, "$`\"\\")) {
            return false;
        }
    }
    shline_pass(&reader->cursor);
    return reader->line->count != before || shline_open_text(reader);
}

static bool shline_single(shline_reader *reader) {
    shline_cursor *cursor = &reader->cursor;
    size_t place = cursor->cur;
    cursor->cur++;
    if (!shline_open_text(reader)) {
        return false;
    }
    while (cursor->cur < cursor->stop) {
        uint8_t byte = (uint8_t)cursor->bytes[cursor->cur];
        cursor->cur++;
        if (byte == '\'') {
            return true;
        }
        shline_store(reader, reader->piece, byte);
    }
    return shline_break(reader, SHLINE_QUOTE_OPEN, place);
}

static bool shline_escape(shline_reader *reader) {
    shline_cursor *cursor = &reader->cursor;
    cursor->cur++;
    if (cursor->cur == cursor->stop) {
        return shline_refuse(reader, cursor->cur - 1u);
    }
    cursor->cur++;
    return shline_put(reader, (uint8_t)cursor->bytes[cursor->cur - 1u]);
}

static bool shline_tilde(shline_reader *reader) {
    if (reader->cursor.cur == reader->word || shline_one_of(shline_before(&reader->cursor), "=:,{}")) {
        return shline_refuse(reader, reader->cursor.cur);
    }
    return shline_put(reader, shline_take(&reader->cursor));
}

static bool shline_plain(shline_reader *reader, shline_mode mode) {
    if (mode == SHLINE_VALUE || mode == SHLINE_MARK) {
        return shline_put(reader, shline_take(&reader->cursor));
    }
    return shline_pattern(reader, mode);
}

static bool shline_piece(shline_reader *reader, shline_mode mode) {
    uint8_t byte = shline_look(&reader->cursor);
    reader->begin = reader->cursor.cur;
    switch (byte) {
    case '\'':
        return shline_single(reader);
    case '"':
        return shline_double(reader);
    case '\\':
        return shline_escape(reader);
    case '$':
        return shline_dollar(reader, false);
    case '`':
        return shline_refuse(reader, reader->cursor.cur);
    case '~':
        return shline_tilde(reader);
    default:
        return shline_plain(reader, mode);
    }
}

static bool shline_word_tail(shline_reader *reader) {
    uint8_t byte = shline_look(&reader->cursor);
    uint8_t before = shline_before(&reader->cursor);
    if (byte == '(' && shline_one_of(before, "?*+@!=")) {
        return shline_refuse(reader, reader->cursor.cur);
    }
    if (shline_one_of(byte, "<>") && before == '}' && reader->cursor.bytes[reader->word] == '{') {
        return shline_refuse(reader, reader->word);
    }
    return true;
}

bool shline_word(shline_reader *reader, shline_mode mode) {
    uint8_t byte = shline_look(&reader->cursor);
    reader->word = reader->cursor.cur;
    while (!shline_ends_word(byte)) {
        if (!shline_piece(reader, mode)) {
            return false;
        }
        byte = shline_look(&reader->cursor);
    }
    return shline_word_tail(reader);
}
