#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/shline/src/shline_internal.h"

typedef enum shline_found { SHLINE_FOUND_NONE = 0, SHLINE_FOUND_PLAIN, SHLINE_FOUND_WHOLE, SHLINE_FOUND_FOREIGN } shline_found;

static bool shline_may_look(shline_reader *reader, shline_cursor scan) {
    reader->looks += scan.cur - reader->cursor.cur;
    return reader->looks <= SHLINE_LOOKS || shline_limit(reader, reader->cursor.cur);
}

static bool shline_leaf(shline_reader *reader, shline_kind kind, shline_mode mode) {
    uint16_t node = 0;
    if (mode == SHLINE_TARGET) {
        return shline_refuse(reader, reader->cursor.cur);
    }
    if (!shline_add(reader, kind, &node)) {
        return false;
    }
    (void)shline_take(&reader->cursor);
    return true;
}

static void shline_class_head(shline_cursor *scan) {
    (void)shline_take(scan);
    if (shline_one_of(shline_look(scan), "!^")) {
        (void)shline_take(scan);
    }
    if (shline_look(scan) == ']') {
        (void)shline_take(scan);
    }
}

static shline_found shline_class_scan(shline_cursor *scan, bool inside) {
    bool strange = false;
    bool changing = inside;
    uint8_t byte;
    shline_class_head(scan);
    for (byte = shline_look(scan); byte != ']'; byte = shline_look(scan)) {
        if (shline_ends_word(byte)) {
            return changing ? SHLINE_FOUND_FOREIGN : SHLINE_FOUND_NONE;
        }
        strange = strange || shline_one_of(byte, "'\"\\/{[$`");
        changing = changing || shline_one_of(byte, "$`");
        shline_skip(scan);
    }
    return strange || inside ? SHLINE_FOUND_FOREIGN : SHLINE_FOUND_WHOLE;
}

static bool shline_class_read(shline_reader *reader, shline_cursor scan, shline_mode mode) {
    uint16_t node = reader->line->count;
    if (!shline_leaf(reader, SHLINE_CLASS, mode)) {
        return false;
    }
    while (shline_look(&reader->cursor) != '\0' && reader->cursor.cur < scan.cur) {
        shline_store(reader, node, shline_take(&reader->cursor));
    }
    (void)shline_take(&reader->cursor);
    return true;
}

static bool shline_class(shline_reader *reader, shline_mode mode) {
    shline_cursor scan = reader->cursor;
    shline_found found = shline_class_scan(&scan, reader->braces > 0u);
    if (!shline_may_look(reader, scan)) {
        return false;
    }
    if (found == SHLINE_FOUND_FOREIGN) {
        return shline_refuse(reader, reader->cursor.cur);
    }
    return found == SHLINE_FOUND_WHOLE ? shline_class_read(reader, scan, mode) : shline_put(reader, shline_take(&reader->cursor));
}

static bool shline_two_dots(shline_cursor scan) {
    return shline_take(&scan) == '.' && shline_look(&scan) == '.';
}

static shline_found shline_brace_end(bool comma, bool dots) {
    if (comma) {
        return SHLINE_FOUND_WHOLE;
    }
    return dots ? SHLINE_FOUND_FOREIGN : SHLINE_FOUND_PLAIN;
}

static shline_found shline_brace_part(shline_cursor *scan, size_t level) {
    bool comma = false;
    bool dots = false;
    uint8_t byte;
    for (byte = shline_look(scan); !shline_ends_word(byte); byte = shline_look(scan)) {
        level += byte == '{' ? 1u : 0u;
        level -= byte == '}' ? 1u : 0u;
        if (level == 0u) {
            return shline_brace_end(comma, dots);
        }
        comma = comma || (level == 1u && byte == ',');
        dots = dots || (level == 1u && shline_two_dots(*scan));
        shline_skip(scan);
    }
    return SHLINE_FOUND_NONE;
}

static shline_found shline_brace_beyond(shline_cursor *scan) {
    shline_found found = SHLINE_FOUND_PLAIN;
    while (found == SHLINE_FOUND_PLAIN) {
        (void)shline_take(scan);
        found = shline_brace_part(scan, 1u);
    }
    return found == SHLINE_FOUND_NONE ? SHLINE_FOUND_PLAIN : SHLINE_FOUND_FOREIGN;
}

static bool shline_empty_start(const shline_reader *reader) {
    shline_cursor scan = reader->cursor;
    return scan.cur == reader->word && shline_take(&scan) == '{' && shline_look(&scan) == '}';
}

static shline_found shline_brace_scan(const shline_reader *reader, shline_cursor *scan) {
    shline_found found = shline_brace_part(scan, 0u);
    if (found != SHLINE_FOUND_PLAIN || reader->braces > 0u || shline_empty_start(reader)) {
        return found;
    }
    return shline_brace_beyond(scan);
}

static bool shline_choice_open(shline_reader *reader, shline_mode mode) {
    shline_choice *choice = &reader->choices[reader->braces];
    choice->brace = reader->line->count;
    if (reader->bare == reader->cursor.cur) {
        return shline_refuse(reader, reader->cursor.cur);
    }
    if (!shline_leaf(reader, SHLINE_BRACE, mode) || !shline_add(reader, SHLINE_CHOICE, &choice->choice)) {
        return false;
    }
    reader->braces++;
    return true;
}

static bool shline_plain_open(shline_reader *reader) {
    reader->choices[reader->braces] = (shline_choice){0, 0};
    reader->braces++;
    return shline_put(reader, shline_take(&reader->cursor));
}

static bool shline_brace(shline_reader *reader, shline_mode mode) {
    shline_cursor scan = reader->cursor;
    shline_found found = shline_brace_scan(reader, &scan);
    if (!shline_may_look(reader, scan)) {
        return false;
    }
    if (found == SHLINE_FOUND_FOREIGN) {
        return shline_refuse(reader, reader->cursor.cur);
    }
    if (found == SHLINE_FOUND_NONE) {
        return shline_put(reader, shline_take(&reader->cursor));
    }
    if (reader->depth + reader->braces == SHLINE_DEPTH) {
        return shline_limit(reader, reader->cursor.cur);
    }
    return found == SHLINE_FOUND_WHOLE ? shline_choice_open(reader, mode) : shline_plain_open(reader);
}

static bool shline_brace_next(shline_reader *reader, shline_choice *choice) {
    shline_close(reader, choice->choice);
    (void)shline_take(&reader->cursor);
    return shline_add(reader, SHLINE_CHOICE, &choice->choice);
}

static bool shline_brace_close(shline_reader *reader, const shline_choice *choice) {
    shline_close(reader, choice->choice);
    shline_close(reader, choice->brace);
    (void)shline_take(&reader->cursor);
    reader->braces--;
    return true;
}

static bool shline_brace_turn(shline_reader *reader, uint8_t byte) {
    shline_choice *choice = reader->braces > 0u ? &reader->choices[reader->braces - 1u] : NULL;
    if (choice != NULL && choice->brace != 0u) {
        if (reader->bare == reader->cursor.cur) {
            return shline_refuse(reader, reader->cursor.cur);
        }
        return byte == ',' ? shline_brace_next(reader, choice) : shline_brace_close(reader, choice);
    }
    if (choice != NULL && byte == '}') {
        reader->braces--;
    }
    return shline_put(reader, shline_take(&reader->cursor));
}

bool shline_pattern(shline_reader *reader, shline_mode mode) {
    uint8_t byte = shline_look(&reader->cursor);
    switch (byte) {
    case '*':
        return shline_leaf(reader, SHLINE_STAR, mode);
    case '?':
        return shline_leaf(reader, SHLINE_QUESTION, mode);
    case '[':
        return shline_class(reader, mode);
    case '{':
        return shline_brace(reader, mode);
    case ',':
    case '}':
        return shline_brace_turn(reader, byte);
    default:
        return shline_put(reader, shline_take(&reader->cursor));
    }
}
