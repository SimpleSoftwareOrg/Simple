#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/includes/src/includes_internal.h"

size_t includes_line_end(const includes_cursor *cursor, size_t place) {
    if (place >= cursor->stop) return 0;
    if (cursor->bytes[place] == '\n') return 1;
    if (cursor->bytes[place] != '\r') return 0;
    return place + 1u < cursor->stop && cursor->bytes[place + 1u] == '\n' ? sizeof "\r\n" - 1u : 1u;
}

static size_t joint(const includes_cursor *cursor) {
    size_t place = cursor->cur;
    size_t end;
    if (place >= cursor->stop || cursor->bytes[place] != '\\') return 0;
    place++;
    while (place < cursor->stop && includes_is_blank((uint8_t)cursor->bytes[place])) place++;
    end = includes_line_end(cursor, place);
    return end == 0 ? 0 : place + end - cursor->cur;
}

uint8_t includes_look(includes_cursor *cursor) {
    for (size_t length = joint(cursor); length != 0; length = joint(cursor)) {
        cursor->cur += length;
        cursor->line++;
    }
    if (includes_line_end(cursor, cursor->cur) != 0) return '\n';
    return cursor->cur < cursor->stop ? (uint8_t)cursor->bytes[cursor->cur] : 0u;
}

void includes_step(includes_cursor *cursor) {
    uint8_t byte = includes_look(cursor);
    if (byte == '\n') {
        cursor->cur += includes_line_end(cursor, cursor->cur);
        cursor->line++;
    } else if (byte != 0) {
        cursor->cur++;
    }
}

uint8_t includes_take(includes_cursor *cursor) {
    uint8_t byte = includes_look(cursor);
    includes_step(cursor);
    return byte;
}

bool includes_is_blank(uint8_t byte) {
    return byte == ' ' || byte == '\t' || byte == '\v' || byte == '\f';
}

bool includes_in_word(uint8_t byte) {
    bool letter = (byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z');
    return letter || (byte >= '0' && byte <= '9') || byte == '_';
}

bool includes_opens(includes_cursor cursor, char first, char second) {
    return includes_take(&cursor) == (uint8_t)first && includes_look(&cursor) == (uint8_t)second;
}

static void skip_block(includes_cursor *cursor) {
    uint8_t last = 0;
    includes_step(cursor);
    includes_step(cursor);
    while (includes_look(cursor) != 0) {
        uint8_t byte = includes_take(cursor);
        if (last == '*' && byte == '/') return;
        last = byte;
    }
}

bool includes_comment(includes_cursor *cursor) {
    if (includes_opens(*cursor, '/', '*')) {
        skip_block(cursor);
        return true;
    }
    if (!includes_opens(*cursor, '/', '/')) return false;
    while (includes_look(cursor) != 0 && includes_look(cursor) != '\n') includes_step(cursor);
    return true;
}

void includes_blanks(includes_cursor *cursor) {
    bool more = true;
    while (more) {
        more = includes_is_blank(includes_look(cursor));
        if (more) {
            includes_step(cursor);
        } else {
            more = includes_comment(cursor);
        }
    }
}

core_str_t includes_word(includes_cursor *cursor, char letters[INCLUDES_LETTERS + 1]) {
    uint8_t byte = includes_look(cursor);
    size_t start = cursor->cur;
    size_t stop = start;
    size_t count = 0;
    while (includes_in_word(byte)) {
        includes_step(cursor);
        stop = cursor->cur;
        if (count < INCLUDES_LETTERS) {
            letters[count] = (char)byte;
            count++;
        }
        byte = includes_look(cursor);
    }
    letters[count] = '\0';
    return stop == start ? (core_str_t){NULL, 0} : (core_str_t){cursor->bytes + start, stop - start};
}
