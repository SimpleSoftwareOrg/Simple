#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/narrow.h"
#include "lib/fmt/shline/src/shline_internal.h"

static shline_frame *shline_top(shline_reader *reader) {
    return &reader->frames[reader->depth];
}

static bool shline_ended(const shline_frame *frame) {
    return frame->state == SHLINE_SAID || frame->state == SHLINE_CLOSED;
}

static bool shline_stray(shline_reader *reader, size_t place) {
    const shline_frame *frame = shline_top(reader);
    bool complete = shline_ended(frame) || frame->state == SHLINE_NEXT;
    return shline_break(reader, complete ? SHLINE_OUT_OF_PLACE : SHLINE_COMMAND_MISSING, place);
}

static void shline_pipe_ends(shline_reader *reader, shline_state state) {
    shline_frame *frame = shline_top(reader);
    shline_close(reader, frame->pipe);
    frame->state = state;
}

static bool shline_list_opens(shline_reader *reader, shline_part part) {
    shline_frame *frame = shline_top(reader);
    frame->part = part;
    frame->state = SHLINE_OPENED;
    frame->join = SHLINE_ALWAYS;
    return shline_add(reader, SHLINE_LIST, &frame->list);
}

static void shline_form_ends(shline_reader *reader) {
    uint16_t form = shline_top(reader)->form;
    shline_close(reader, shline_top(reader)->list);
    shline_close(reader, form);
    reader->depth--;
    shline_top(reader)->last = form;
    shline_pipe_ends(reader, SHLINE_CLOSED);
}

static bool shline_form_opens(shline_reader *reader, shline_sign sign, size_t place) {
    static const shline_kind kinds[] = {[SHLINE_SIGN_GROUP] = SHLINE_GROUP, [SHLINE_SIGN_FOR] = SHLINE_FOR, [SHLINE_SIGN_IF] = SHLINE_IF};
    static const shline_part parts[] = {[SHLINE_SIGN_GROUP] = SHLINE_INSIDE, [SHLINE_SIGN_FOR] = SHLINE_TURN, [SHLINE_SIGN_IF] = SHLINE_CONDITION};
    uint16_t form = 0;
    if (reader->depth == SHLINE_DEPTH) {
        return shline_limit(reader, place);
    }
    if (!shline_add(reader, kinds[sign], &form)) {
        return false;
    }
    reader->line->nodes[form].place = core_at_most_u32(place, SHLINE_BYTES);
    if (sign == SHLINE_SIGN_FOR && !shline_for_head(reader, form)) {
        return false;
    }
    reader->depth++;
    shline_top(reader)->form = form;
    return shline_list_opens(reader, parts[sign]);
}

static bool shline_pipe_opens(shline_reader *reader, size_t place) {
    shline_frame *frame = shline_top(reader);
    if (frame->state == SHLINE_PIPED || frame->state == SHLINE_NEGATED) {
        return true;
    }
    if (!shline_add(reader, SHLINE_PIPE, &frame->pipe)) {
        return false;
    }
    reader->line->nodes[frame->pipe].place = core_at_most_u32(place, SHLINE_BYTES);
    reader->line->nodes[frame->pipe].join = frame->join;
    frame->join = SHLINE_ALWAYS;
    return true;
}

static bool shline_negate(shline_reader *reader, size_t place) {
    shline_frame *frame = shline_top(reader);
    uint8_t byte = shline_look(&reader->cursor);
    if (frame->state == SHLINE_PIPED) {
        return shline_break(reader, SHLINE_OUT_OF_PLACE, place);
    }
    if (frame->state == SHLINE_NEGATED || byte == '(') {
        return shline_refuse(reader, place);
    }
    byte = shline_blanks(&reader->cursor);
    if (byte == '\0' || shline_one_of(byte, "\n;#")) {
        return shline_refuse(reader, place);
    }
    if (!shline_pipe_opens(reader, place)) {
        return false;
    }
    reader->line->nodes[frame->pipe].negated = true;
    frame->state = SHLINE_NEGATED;
    return true;
}

static bool shline_part_turns(shline_reader *reader, shline_sign sign) {
    shline_part part = shline_top(reader)->part;
    if (part == SHLINE_CONDITION && sign == SHLINE_SIGN_THEN) {
        shline_close(reader, shline_top(reader)->list);
        return shline_list_opens(reader, SHLINE_THEN_PART);
    }
    if (part == SHLINE_THEN_PART && sign == SHLINE_SIGN_ELSE) {
        shline_close(reader, shline_top(reader)->list);
        return shline_list_opens(reader, SHLINE_ELSE_PART);
    }
    shline_form_ends(reader);
    return true;
}

static bool shline_fits(shline_part part, shline_sign sign) {
    if (sign == SHLINE_SIGN_DONE) {
        return part == SHLINE_TURN;
    }
    if (sign == SHLINE_SIGN_THEN) {
        return part == SHLINE_CONDITION;
    }
    if (sign == SHLINE_SIGN_FI) {
        return part == SHLINE_THEN_PART || part == SHLINE_ELSE_PART;
    }
    return part == SHLINE_THEN_PART && (sign == SHLINE_SIGN_ELSE || sign == SHLINE_SIGN_ELSE_IF);
}

static bool shline_turns(shline_reader *reader, shline_sign sign, size_t place) {
    const shline_frame *frame = shline_top(reader);
    if (!shline_fits(frame->part, sign)) {
        return shline_break(reader, SHLINE_OUT_OF_PLACE, place);
    }
    if (frame->state != SHLINE_NEXT && frame->state != SHLINE_CLOSED) {
        return shline_stray(reader, place);
    }
    return sign == SHLINE_SIGN_ELSE_IF ? shline_refuse(reader, place) : shline_part_turns(reader, sign);
}

static bool shline_begins(shline_reader *reader, shline_sign sign, size_t place) {
    if (sign == SHLINE_SIGN_FOREIGN) {
        return shline_refuse(reader, place);
    }
    if (sign == SHLINE_SIGN_NOT) {
        return shline_negate(reader, place);
    }
    if (!shline_pipe_opens(reader, place)) {
        return false;
    }
    if (sign != SHLINE_SIGN_NONE) {
        return shline_form_opens(reader, sign, place);
    }
    if (!shline_command(reader)) {
        return false;
    }
    shline_pipe_ends(reader, SHLINE_SAID);
    return true;
}

static bool shline_form_flow(shline_reader *reader) {
    if (!shline_redirect(reader)) {
        return false;
    }
    shline_close(reader, shline_top(reader)->last);
    shline_pipe_ends(reader, SHLINE_SAID);
    return true;
}

static shline_sign shline_sign_at(shline_reader *reader, uint8_t byte) {
    if (byte != '(') {
        return shline_keyword(&reader->cursor);
    }
    shline_pass(&reader->cursor);
    return shline_look(&reader->cursor) == '(' ? SHLINE_SIGN_FOREIGN : SHLINE_SIGN_GROUP;
}

static bool shline_starts(shline_reader *reader, uint8_t byte) {
    size_t place = reader->cursor.cur;
    shline_sign sign;
    if (shline_opens_process(reader->cursor)) {
        return shline_refuse(reader, place);
    }
    if (shline_ended(shline_top(reader)) && shline_is_flow(reader->cursor)) {
        return shline_form_flow(reader);
    }
    sign = shline_sign_at(reader, byte);
    if (sign >= SHLINE_SIGN_DO && sign != SHLINE_SIGN_IF) {
        return shline_turns(reader, sign, place);
    }
    if (shline_ended(shline_top(reader)) || sign == SHLINE_SIGN_STRAY || sign == SHLINE_SIGN_IN) {
        return shline_break(reader, SHLINE_OUT_OF_PLACE, place);
    }
    return shline_begins(reader, sign, place);
}

static bool shline_joins(shline_reader *reader, shline_join join, size_t place) {
    shline_frame *frame = shline_top(reader);
    shline_pass(&reader->cursor);
    if (!shline_ended(frame)) {
        return shline_stray(reader, place);
    }
    frame->state = SHLINE_JOINED;
    frame->join = join;
    return true;
}

static bool shline_ampersand(shline_reader *reader) {
    size_t place = reader->cursor.cur;
    uint8_t byte;
    shline_pass(&reader->cursor);
    byte = shline_look(&reader->cursor);
    if (byte == '&') {
        return shline_joins(reader, SHLINE_AND, place);
    }
    if (byte == '>' || shline_ended(shline_top(reader)) || shline_top(reader)->state == SHLINE_NEGATED) {
        return shline_refuse(reader, place);
    }
    return shline_stray(reader, place);
}

static bool shline_bar(shline_reader *reader) {
    size_t place = reader->cursor.cur;
    uint8_t byte;
    shline_pass(&reader->cursor);
    byte = shline_look(&reader->cursor);
    if (byte == '|') {
        return shline_joins(reader, SHLINE_OR, place);
    }
    if (!shline_ended(shline_top(reader))) {
        return shline_stray(reader, place);
    }
    if (byte == '&') {
        return shline_refuse(reader, place);
    }
    shline_top(reader)->state = SHLINE_PIPED;
    return true;
}

static bool shline_semicolon(shline_reader *reader) {
    size_t place = reader->cursor.cur;
    shline_pass(&reader->cursor);
    if (!shline_ended(shline_top(reader)) || shline_one_of(shline_look(&reader->cursor), ";&")) {
        return shline_stray(reader, place);
    }
    shline_top(reader)->state = SHLINE_NEXT;
    return true;
}

static bool shline_paren_ends(shline_reader *reader) {
    const shline_frame *frame = shline_top(reader);
    if (frame->part != SHLINE_INSIDE || !(shline_ended(frame) || frame->state == SHLINE_NEXT)) {
        return shline_stray(reader, reader->cursor.cur);
    }
    shline_pass(&reader->cursor);
    shline_form_ends(reader);
    return true;
}

static bool shline_newline(shline_reader *reader) {
    if (shline_ended(shline_top(reader))) {
        shline_top(reader)->state = SHLINE_NEXT;
    }
    return shline_line_end(reader);
}

static bool shline_step(shline_reader *reader, uint8_t byte) {
    switch (byte) {
    case '\n':
        return shline_newline(reader);
    case ';':
        return shline_semicolon(reader);
    case '&':
        return shline_ampersand(reader);
    case '|':
        return shline_bar(reader);
    case ')':
        return shline_paren_ends(reader);
    default:
        return shline_starts(reader, byte);
    }
}

static bool shline_finish(shline_reader *reader) {
    const shline_frame *frame = shline_top(reader);
    const shline *line = reader->line;
    if (frame->state == SHLINE_JOINED || frame->state == SHLINE_PIPED) {
        return shline_break(reader, SHLINE_COMMAND_MISSING, reader->cursor.cur);
    }
    if (reader->depth > 0u) {
        return shline_break(reader, SHLINE_END_MISSING, line->nodes[frame->form].place);
    }
    for (; reader->here < line->count; reader->here++) {
        if (line->nodes[reader->here].flow == SHLINE_HERE) {
            return shline_refuse(reader, line->nodes[reader->here].place);
        }
    }
    shline_close(reader, 0);
    return true;
}

bool shline_steps(shline_reader *reader) {
    uint8_t byte;
    for (byte = shline_next(reader); byte != '\0'; byte = shline_next(reader)) {
        if (!shline_step(reader, byte)) {
            return false;
        }
    }
    return shline_finish(reader);
}
