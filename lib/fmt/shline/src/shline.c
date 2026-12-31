#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/fmt/shline/src/shline_internal.h"

static bool shline_answers(shline_reader *reader, shline_answer answer, shline_reason reason, size_t place) {
    reader->answer = answer;
    reader->reason = reason;
    reader->place = place;
    return false;
}

bool shline_refuse(shline_reader *reader, size_t place) {
    return shline_answers(reader, SHLINE_NOT_OURS, SHLINE_OTHER_FORM, place);
}

bool shline_limit(shline_reader *reader, size_t place) {
    return shline_answers(reader, SHLINE_NOT_OURS, SHLINE_TOO_LARGE, place);
}

bool shline_break(shline_reader *reader, shline_reason reason, size_t place) {
    return shline_answers(reader, SHLINE_BROKEN, reason, place);
}

bool shline_add(shline_reader *reader, shline_kind kind, uint16_t *node) {
    shline *line = reader->line;
    if (line->count == SHLINE_NODES) {
        return shline_limit(reader, reader->cursor.cur);
    }
    *node = line->count;
    line->count++;
    line->nodes[*node] = (shline_node){.kind = kind, .place = core_at_most_u32(reader->cursor.cur, SHLINE_BYTES), .text = line->used, .end = line->count};
    reader->piece = 0;
    return true;
}

void shline_close(shline_reader *reader, uint16_t node) {
    reader->line->nodes[node].end = reader->line->count;
    reader->piece = 0;
}

void shline_store(shline_reader *reader, uint16_t node, uint8_t byte) {
    shline *line = reader->line;
    line->text[line->used] = (char)byte;
    line->used++;
    line->nodes[node].length++;
}

bool shline_open_text(shline_reader *reader) {
    uint16_t node = 0;
    if (reader->piece != 0u) {
        return true;
    }
    if (!shline_add(reader, SHLINE_TEXT, &node)) {
        return false;
    }
    reader->line->nodes[node].place = core_at_most_u32(reader->begin, SHLINE_BYTES);
    reader->piece = node;
    return true;
}

bool shline_put(shline_reader *reader, uint8_t byte) {
    if (!shline_open_text(reader)) {
        return false;
    }
    shline_store(reader, reader->piece, byte);
    return true;
}

static bool shline_program(shline_reader *reader, core_str_t source) {
    const char *zero;
    uint16_t root = 0;
    if (source.len > SHLINE_BYTES) {
        return shline_limit(reader, SHLINE_BYTES);
    }
    zero = source.len == 0u ? NULL : memchr(source.ptr, '\0', source.len);
    if (zero != NULL) {
        return shline_refuse(reader, (size_t)(zero - source.ptr));
    }
    return shline_add(reader, SHLINE_LIST, &root) && shline_steps(reader) && shline_bodies(reader);
}

shline_answer shline_read(shline *line, core_str_t source) {
    shline_reader reader = {.line = line, .cursor = {source.ptr, 0, source.len}, .bare = SIZE_MAX};
    memset(line, 0, sizeof *line);
    if (!shline_program(&reader, source)) {
        memset(line, 0, sizeof *line);
        line->answer = reader.answer;
        line->reason = reader.reason;
        line->place = core_at_most_u32(reader.place, SHLINE_BYTES);
    }
    return line->answer;
}

core_str_t shline_text(const shline *line, uint16_t node) {
    if (node >= line->count) {
        return (core_str_t){NULL, 0};
    }
    return (core_str_t){line->text + line->nodes[node].text, line->nodes[node].length};
}
