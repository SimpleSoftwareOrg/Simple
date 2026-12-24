#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/shline/src/shline_internal.h"

uint8_t shline_next(shline_reader *reader) {
    shline_cursor *cursor = &reader->cursor;
    if (shline_blanks(cursor) == '#') {
        while (cursor->cur < cursor->stop && cursor->bytes[cursor->cur] != '\n') {
            cursor->cur++;
        }
    }
    return shline_look(cursor);
}

static bool shline_lines(shline_reader *reader) {
    while (shline_next(reader) == '\n') {
        if (!shline_line_end(reader)) {
            return false;
        }
    }
    return true;
}

static bool shline_misses(shline_reader *reader) {
    bool ended = shline_look(&reader->cursor) == '\0';
    return shline_break(reader, ended ? SHLINE_END_MISSING : SHLINE_OUT_OF_PLACE, reader->cursor.cur);
}

static shline_sign shline_expects(shline_reader *reader, shline_sign wanted) {
    shline_cursor before = reader->cursor;
    shline_sign sign = shline_keyword(&reader->cursor);
    if (sign != wanted) {
        reader->cursor = before;
    }
    return sign;
}

static bool shline_for_name(shline_reader *reader, uint16_t form) {
    uint8_t byte = shline_blanks(&reader->cursor);
    size_t place = reader->cursor.cur;
    if (byte != '(' && (shline_ends_word(byte) || byte == '#')) {
        return shline_misses(reader);
    }
    if (shline_begins_name(byte)) {
        while (shline_in_name(shline_look(&reader->cursor))) {
            shline_store(reader, form, shline_take(&reader->cursor));
        }
    }
    if (reader->cursor.cur == place || !shline_ends_word(shline_look(&reader->cursor))) {
        return shline_refuse(reader, place);
    }
    return true;
}

static bool shline_for_in(shline_reader *reader) {
    shline_sign sign;
    if (!shline_lines(reader)) {
        return false;
    }
    sign = shline_expects(reader, SHLINE_SIGN_IN);
    if (sign == SHLINE_SIGN_IN) {
        return true;
    }
    if (sign == SHLINE_SIGN_DO || shline_one_of(shline_look(&reader->cursor), ";{")) {
        return shline_refuse(reader, reader->cursor.cur);
    }
    return shline_misses(reader);
}

static bool shline_for_words(shline_reader *reader) {
    uint8_t byte = shline_blanks(&reader->cursor);
    while (!shline_ends_word(byte) && byte != '#') {
        uint16_t node = 0;
        if (!shline_add(reader, SHLINE_WORD, &node) || !shline_word(reader, SHLINE_ARGUMENT)) {
            return false;
        }
        shline_close(reader, node);
        byte = shline_blanks(&reader->cursor);
    }
    return true;
}

static bool shline_for_ends(shline_reader *reader) {
    uint8_t byte = shline_next(reader);
    if (shline_opens_process(reader->cursor)) {
        return shline_refuse(reader, reader->cursor.cur);
    }
    if (!shline_one_of(byte, ";\n")) {
        return shline_misses(reader);
    }
    if (byte == ';') {
        (void)shline_take(&reader->cursor);
    }
    return shline_lines(reader);
}

static bool shline_for_do(shline_reader *reader) {
    shline_sign sign = shline_expects(reader, SHLINE_SIGN_DO);
    if (sign == SHLINE_SIGN_FOREIGN && shline_look(&reader->cursor) == '{') {
        return shline_refuse(reader, reader->cursor.cur);
    }
    return sign == SHLINE_SIGN_DO || shline_misses(reader);
}

bool shline_for_head(shline_reader *reader, uint16_t form) {
    return shline_for_name(reader, form) && shline_for_in(reader) && shline_for_words(reader) && shline_for_ends(reader) && shline_for_do(reader);
}
