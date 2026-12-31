#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/fmt/shline/src/shline_internal.h"

enum { SHLINE_NODES_WITH_MARK = 2, SHLINE_STANDARD_OUTPUT = 1, SHLINE_STANDARD_ERROR = 2 };

static bool shline_at_word(shline_reader *reader) {
    uint8_t byte = shline_blanks(&reader->cursor);
    if (shline_opens_process(reader->cursor)) {
        return shline_refuse(reader, reader->cursor.cur);
    }
    if (shline_ends_word(byte) || byte == '#') {
        return shline_break(reader, SHLINE_WORD_MISSING, reader->cursor.cur);
    }
    return true;
}

static bool shline_file(shline_reader *reader, shline_mode mode) {
    if (!shline_at_word(reader)) {
        return false;
    }
    if (shline_is_flow(reader->cursor)) {
        return shline_break(reader, SHLINE_WORD_MISSING, reader->cursor.cur);
    }
    return shline_word(reader, mode);
}

static bool shline_target(shline_reader *reader, uint16_t node, shline_flow flow) {
    reader->line->nodes[node].flow = flow;
    if (!shline_file(reader, SHLINE_TARGET)) {
        return false;
    }
    shline_close(reader, node);
    return true;
}

static bool shline_mark_is_plain(const shline_reader *reader) {
    shline_cursor scan = reader->cursor;
    scan.stop = scan.cur;
    scan.cur = reader->word;
    while (scan.cur < scan.stop) {
        if (shline_one_of(shline_take(&scan), "'\"\\")) {
            return false;
        }
    }
    return true;
}

static bool shline_mark_ok(const shline *line, uint16_t node) {
    uint16_t next = 0;
    core_str_t mark;
    if (line->count != node + SHLINE_NODES_WITH_MARK || !core_narrow_u16(node + 1u, &next) || next >= SHLINE_NODES) {
        return false;
    }
    if (line->nodes[next].kind != SHLINE_TEXT) {
        return false;
    }
    mark = shline_text(line, next);
    return mark.len == 0u || memchr(mark.ptr, '\n', mark.len) == NULL;
}

static bool shline_mark(shline_reader *reader, uint16_t node) {
    shline *line = reader->line;
    shline_node *here = &line->nodes[node];
    if (!shline_file(reader, SHLINE_MARK)) {
        return false;
    }
    if (!shline_mark_ok(line, node)) {
        return shline_refuse(reader, reader->word);
    }
    here->flow = SHLINE_HERE;
    here->quoted = !shline_mark_is_plain(reader);
    here->length = here[1].length;
    line->count--;
    shline_close(reader, node);
    return true;
}

static bool shline_copy(shline_reader *reader, uint16_t node) {
    uint8_t byte;
    shline_pass(&reader->cursor);
    if (!shline_at_word(reader)) {
        return false;
    }
    byte = shline_take(&reader->cursor);
    if (!shline_one_of(byte, "12") || !shline_ends_word(shline_look(&reader->cursor))) {
        return shline_refuse(reader, reader->line->nodes[node].place);
    }
    reader->line->nodes[node].flow = SHLINE_COPY;
    reader->line->nodes[node].source = byte == '1' ? SHLINE_STANDARD_OUTPUT : SHLINE_STANDARD_ERROR;
    return true;
}

static bool shline_output(shline_reader *reader, uint16_t node) {
    uint8_t byte = shline_look(&reader->cursor);
    if (byte == '&') {
        return shline_copy(reader, node);
    }
    if (shline_one_of(byte, "|(")) {
        return shline_refuse(reader, reader->line->nodes[node].place);
    }
    if (byte == '>') {
        shline_pass(&reader->cursor);
        return shline_target(reader, node, SHLINE_APPEND);
    }
    return shline_target(reader, node, SHLINE_OUTPUT);
}

static bool shline_input(shline_reader *reader, uint16_t node) {
    uint8_t byte = shline_look(&reader->cursor);
    if (shline_one_of(byte, "&>(")) {
        return shline_refuse(reader, reader->line->nodes[node].place);
    }
    if (byte != '<') {
        return shline_target(reader, node, SHLINE_INPUT);
    }
    shline_pass(&reader->cursor);
    if (shline_one_of(shline_look(&reader->cursor), "<-")) {
        return shline_refuse(reader, reader->line->nodes[node].place);
    }
    return shline_mark(reader, node);
}

static uint8_t shline_flow_sign(shline_reader *reader, uint8_t number) {
    uint8_t sign;
    if (shline_one_of(number, "<>")) {
        return number;
    }
    sign = shline_take(&reader->cursor);
    return shline_one_of(number, "12") && sign == '>' ? sign : 0u;
}

bool shline_redirect(shline_reader *reader) {
    uint16_t node = 0;
    size_t place = reader->cursor.cur;
    uint8_t number = shline_take(&reader->cursor);
    uint8_t sign = shline_flow_sign(reader, number);
    if (sign == 0u) {
        return shline_refuse(reader, place);
    }
    if (!shline_add(reader, SHLINE_REDIRECT, &node)) {
        return false;
    }
    reader->line->nodes[node].place = core_at_most_u32(place, SHLINE_BYTES);
    if (sign == '<') {
        return shline_input(reader, node);
    }
    reader->line->nodes[node].channel = number == '2' ? SHLINE_STANDARD_ERROR : SHLINE_STANDARD_OUTPUT;
    return shline_output(reader, node);
}

static bool shline_is_assignment(shline_cursor scan) {
    if (!shline_begins_name(shline_look(&scan))) {
        return false;
    }
    while (shline_in_name(shline_look(&scan))) {
        shline_pass(&scan);
    }
    if (shline_look(&scan) == '+') {
        shline_pass(&scan);
        return shline_look(&scan) == '=';
    }
    return shline_one_of(shline_look(&scan), "=[");
}

static bool shline_assign(shline_reader *reader) {
    uint16_t node = 0;
    size_t place = reader->cursor.cur;
    if (!shline_add(reader, SHLINE_ASSIGN, &node)) {
        return false;
    }
    while (shline_in_name(shline_look(&reader->cursor))) {
        shline_store(reader, node, shline_take(&reader->cursor));
    }
    if (shline_take(&reader->cursor) != '=') {
        return shline_refuse(reader, place);
    }
    if (!shline_word(reader, SHLINE_VALUE)) {
        return false;
    }
    shline_close(reader, node);
    return true;
}

static bool shline_say(shline_reader *reader) {
    uint16_t node = 0;
    if (!shline_add(reader, SHLINE_WORD, &node) || !shline_word(reader, SHLINE_ARGUMENT)) {
        return false;
    }
    shline_close(reader, node);
    return true;
}

static bool shline_paren(shline_reader *reader, uint16_t node) {
    const shline *line = reader->line;
    shline_cursor scan = reader->cursor;
    bool alone = line->nodes[node + 1u].kind == SHLINE_WORD && line->nodes[node + 1u].end == line->count;
    shline_pass(&scan);
    if (alone && shline_blanks(&scan) == ')') {
        return shline_refuse(reader, reader->cursor.cur);
    }
    return shline_break(reader, SHLINE_OUT_OF_PLACE, reader->cursor.cur);
}

static bool shline_member(shline_reader *reader, bool *named) {
    if (shline_opens_process(reader->cursor)) {
        return shline_refuse(reader, reader->cursor.cur);
    }
    if (shline_is_flow(reader->cursor)) {
        return shline_redirect(reader);
    }
    if (!*named && shline_is_assignment(reader->cursor)) {
        return shline_assign(reader);
    }
    *named = true;
    return shline_say(reader);
}

static bool shline_goes_on(shline_reader *reader) {
    uint8_t byte = shline_blanks(&reader->cursor);
    return shline_one_of(byte, "<>") || (byte != '#' && !shline_ends_word(byte));
}

bool shline_command(shline_reader *reader) {
    uint16_t node = 0;
    bool named = false;
    if (!shline_add(reader, SHLINE_COMMAND, &node)) {
        return false;
    }
    while (shline_goes_on(reader)) {
        if (!shline_member(reader, &named)) {
            return false;
        }
    }
    if (shline_look(&reader->cursor) == '(') {
        return shline_paren(reader, node);
    }
    shline_close(reader, node);
    return true;
}
