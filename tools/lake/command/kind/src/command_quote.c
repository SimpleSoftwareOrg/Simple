#include <string.h>

#include "tools/lake/command/kind/src/command_scan.h"

command_frame *command_top(command_scan *scan) {
    return &scan->frames[scan->depth - 1];
}

char command_byte(const command_scan *scan, size_t offset) {
    return offset < scan->text.len - scan->position ? scan->text.ptr[scan->position + offset] : '\0';
}

static bool in_list(const command_frame *frame) {
    return frame->mode == COMMAND_LIST || frame->mode == COMMAND_SUBSTITUTION;
}

static bool is_kept(command_scan *scan) {
    if (scan->collect == 0) return false;
    return scan->depth == scan->collect || (scan->depth == scan->collect + 1 && command_top(scan)->mode == COMMAND_DOUBLE);
}

static void note_phrase(command_scan *scan, char byte) {
    command_frame *frame = command_top(scan);
    if (frame->mode == COMMAND_DOUBLE) frame--;
    if (byte != '\0' && strchr(" \t\r\n;|&<>()", byte) != NULL) frame->phrase = true;
}

static void take_literal(command_scan *scan, char byte) {
    note_phrase(scan, byte);
    if (is_kept(scan)) core_buf_put_char(&scan->inner, byte);
    scan->position++;
}

static void take_plain(command_scan *scan) {
    if (is_kept(scan)) core_buf_put_char(&scan->inner, command_byte(scan, 0));
    scan->position++;
}

void command_push(command_scan *scan, command_mode mode, size_t bytes, uint32_t parens) {
    command_frame *frame;
    if (scan->depth == COMMAND_DEPTH) {
        scan->lost = true;
        return;
    }
    if (is_kept(scan) && mode != COMMAND_DOUBLE) core_buf_put_char(&scan->inner, '$');
    scan->position += bytes;
    frame = &scan->frames[scan->depth++];
    memset(frame, 0, sizeof *frame);
    frame->mode = (uint8_t)mode;
    frame->parens = parens;
}

static void pop(command_scan *scan) {
    scan->depth--;
    scan->position++;
}

static void drop_word(command_scan *scan) {
    command_frame *frame = command_top(scan);
    scan->position = scan->text.len;
    if (in_list(frame)) frame->in_word = false;
}

static void take_escape(command_scan *scan) {
    char next = command_byte(scan, 1);
    bool kept = command_top(scan)->mode == COMMAND_DOUBLE && (next == '\0' || strchr("$`\"\\", next) == NULL);
    if (scan->text.len - scan->position < 2) {
        scan->position = scan->text.len;
    } else if (next == '\n') {
        scan->position += 2;
    } else if (kept) {
        take_plain(scan);
    } else {
        scan->position++;
        take_literal(scan, next);
    }
}

static void take_single(command_scan *scan) {
    scan->position++;
    while (scan->position < scan->text.len && command_byte(scan, 0) != '\'') take_literal(scan, command_byte(scan, 0));
    if (scan->position == scan->text.len) {
        drop_word(scan);
    } else {
        scan->position++;
    }
}

static void take_ansi(command_scan *scan) {
    char byte;
    scan->position += 2;
    while (scan->position < scan->text.len && command_byte(scan, 0) != '\'') {
        byte = command_byte(scan, 0);
        if (byte == '\\') {
            scan->position++;
            byte = command_byte(scan, 0);
            if (byte == 'n') byte = '\n';
            if (byte == 't') byte = '\t';
        }
        if (scan->position < scan->text.len) take_literal(scan, byte);
    }
    if (scan->position == scan->text.len) {
        drop_word(scan);
    } else {
        scan->position++;
    }
}

static void take_backtick(command_scan *scan) {
    if (is_kept(scan)) core_buf_put_char(&scan->inner, '$');
    scan->position++;
    while (scan->position < scan->text.len && command_byte(scan, 0) != '`') scan->position += command_byte(scan, 0) == '\\' ? 2 : 1;
    if (scan->position >= scan->text.len) {
        drop_word(scan);
    } else {
        scan->position++;
    }
}

static void take_dollar(command_scan *scan) {
    char next = command_byte(scan, 1);
    bool in_double = command_top(scan)->mode == COMMAND_DOUBLE;
    if (next == '(' && command_byte(scan, 2) == '(') {
        command_push(scan, COMMAND_PARENS, 3, 2);
    } else if (next == '(') {
        command_push(scan, COMMAND_SUBSTITUTION, 2, 0);
    } else if (next == '{') {
        command_push(scan, COMMAND_BRACE, 2, 0);
    } else if (next == '\'' && !in_double) {
        take_ansi(scan);
    } else if (next == '"' && !in_double) {
        scan->position++;
    } else {
        take_plain(scan);
    }
}

static void index_step(command_scan *scan) {
    command_frame *frame = command_top(scan);
    char byte = command_byte(scan, 0);
    scan->position++;
    if (byte == '[') frame->parens++;
    if (byte != ']' || --frame->parens > 0) return;
    scan->depth--;
    command_top(scan)->index_end = scan->position;
}

static void bracket_step(command_scan *scan) {
    command_frame *frame = command_top(scan);
    char byte = command_byte(scan, 0);
    if (frame->mode == COMMAND_BRACE && byte == '}') {
        pop(scan);
        return;
    }
    if (frame->mode == COMMAND_PARENS && byte == '(') frame->parens++;
    if (frame->mode == COMMAND_PARENS && byte == ')' && --frame->parens == 0) {
        pop(scan);
        return;
    }
    scan->position++;
}

static bool quotes_single(command_scan *scan) {
    const command_frame *frame = command_top(scan);
    return frame->mode != COMMAND_BRACE || scan->depth < 2 || (frame - 1)->mode != COMMAND_DOUBLE;
}

static bool take_common(command_scan *scan) {
    char byte = command_byte(scan, 0);
    if (byte == '\\') {
        take_escape(scan);
    } else if (byte == '`') {
        take_backtick(scan);
    } else if (byte == '$') {
        take_dollar(scan);
    } else {
        return false;
    }
    return true;
}

void command_quoted_step(command_scan *scan) {
    char byte = command_byte(scan, 0);
    bool in_double = command_top(scan)->mode == COMMAND_DOUBLE;
    if (take_common(scan)) return;
    if (byte == '"' && in_double) {
        pop(scan);
    } else if (byte == '"') {
        command_push(scan, COMMAND_DOUBLE, 1, 0);
    } else if (in_double) {
        take_literal(scan, byte);
    } else if (byte == '\'' && quotes_single(scan)) {
        take_single(scan);
    } else if (command_top(scan)->mode == COMMAND_INDEX) {
        index_step(scan);
    } else {
        bracket_step(scan);
    }
}

void command_word_step(command_scan *scan) {
    char byte = command_byte(scan, 0);
    if (take_common(scan)) return;
    if (byte == '\'') {
        take_single(scan);
    } else if (byte == '"') {
        command_push(scan, COMMAND_DOUBLE, 1, 0);
    } else {
        take_plain(scan);
    }
}
