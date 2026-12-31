#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/fmt/shline/src/shline_internal.h"

static uint8_t shline_line_byte(shline_cursor *cursor, bool plain) {
    if (plain) {
        return shline_look(cursor);
    }
    return cursor->cur < cursor->stop ? (uint8_t)cursor->bytes[cursor->cur] : 0u;
}

static bool shline_is_mark(shline_cursor *scan, core_str_t mark, bool plain) {
    for (size_t index = 0; index < mark.len; index++) {
        if (shline_line_byte(scan, plain) != (uint8_t)mark.ptr[index]) {
            return false;
        }
        scan->cur++;
    }
    return shline_one_of(shline_line_byte(scan, plain), "\n") || scan->cur == scan->stop;
}

static void shline_line_skip(shline_cursor *cursor, bool plain) {
    uint8_t byte = shline_line_byte(cursor, plain);
    while (byte != '\n' && byte != '\0') {
        cursor->cur += plain && byte == '\\' && cursor->stop - cursor->cur >= SHLINE_ESCAPED_BYTES ? SHLINE_ESCAPED_BYTES : 1u;
        byte = shline_line_byte(cursor, plain);
    }
    cursor->cur += byte == '\n' ? 1u : 0u;
}

static bool shline_body_find(shline_reader *reader, shline_node *node) {
    core_str_t mark = {reader->line->text + node->text, node->length};
    size_t begin = reader->cursor.cur;
    while (reader->cursor.cur < reader->cursor.stop) {
        size_t start = reader->cursor.cur;
        shline_cursor scan = reader->cursor;
        if (shline_is_mark(&scan, mark, !node->quoted)) {
            reader->cursor.cur = scan.cur + (scan.cur < scan.stop ? 1u : 0u);
            node->text = core_at_most_u32(begin, SHLINE_BYTES);
            node->length = core_at_most_u32(start - begin, SHLINE_BYTES);
            return true;
        }
        shline_line_skip(&reader->cursor, !node->quoted);
    }
    return shline_refuse(reader, node->place);
}

bool shline_line_end(shline_reader *reader) {
    shline *line = reader->line;
    shline_pass(&reader->cursor);
    for (; reader->here < line->count; reader->here++) {
        shline_node *node = &line->nodes[reader->here];
        if (node->flow == SHLINE_HERE && !shline_body_find(reader, node)) {
            return false;
        }
    }
    return true;
}

static bool shline_body_read(shline_reader *reader, bool quoted) {
    shline_cursor *cursor = &reader->cursor;
    reader->begin = cursor->cur;
    while (shline_line_byte(cursor, !quoted) != '\0') {
        if (quoted) {
            if (!shline_put(reader, (uint8_t)cursor->bytes[cursor->cur])) {
                return false;
            }
            cursor->cur++;
        } else if (!shline_soft(reader, "$`\\")) {
            return false;
        }
    }
    return true;
}

static bool shline_body(shline_reader *reader, uint16_t node) {
    shline_node *here = &reader->line->nodes[node];
    reader->cursor.cur = here->text;
    reader->cursor.stop = here->text + here->length;
    if (!shline_add(reader, SHLINE_BODY, &here->body) || !shline_body_read(reader, here->quoted)) {
        return false;
    }
    shline_close(reader, here->body);
    here->text = 0;
    here->length = 0;
    here->quoted = false;
    return true;
}

bool shline_bodies(shline_reader *reader) {
    uint16_t count = reader->line->count;
    reader->behind = true;
    for (uint16_t node = 0; node < count; node++) {
        if (reader->line->nodes[node].flow == SHLINE_HERE && !shline_body(reader, node)) {
            return false;
        }
    }
    return true;
}
