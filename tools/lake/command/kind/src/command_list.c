#include <string.h>

#include "tools/lake/command/kind/src/command_names.h"
#include "tools/lake/command/kind/src/command_scan.h"

static bool is_end_of_word(char byte) {
    return byte != '\0' && strchr(" \t\r\n;&|<>()", byte) != NULL;
}

static void skip_heredoc(command_scan *scan, const command_heredoc *heredoc) {
    while (scan->position < scan->text.len) {
        const char *start = scan->text.ptr + scan->position;
        size_t left = scan->text.len - scan->position;
        const char *end = memchr(start, '\n', left);
        core_str_t line = {start, end == NULL ? left : (size_t)(end - start)};
        scan->position += line.len + (end == NULL ? 0 : 1);
        while (heredoc->tabs && line.len > 0 && line.ptr[0] == '\t') {
            line.ptr++;
            line.len--;
        }
        if (command_same_plain(heredoc->end, line)) return;
    }
}

static void end_line(command_scan *scan) {
    uint32_t index;
    command_end(scan);
    scan->position++;
    for (index = scan->heredoc_base; index < scan->heredoc_count; index++) skip_heredoc(scan, &scan->heredocs[index]);
    scan->heredoc_count = scan->heredoc_base;
}

static void read_redirect(command_scan *scan) {
    command_frame *frame = command_top(scan);
    bool reads = command_byte(scan, 0) == '<';
    frame->redirect = COMMAND_TARGET;
    if (reads && command_byte(scan, 1) == '<' && command_byte(scan, 2) == '<') {
        scan->position += 3;
    } else if (reads && command_byte(scan, 1) == '<') {
        frame->redirect = command_byte(scan, 2) == '-' ? COMMAND_HEREDOC_TABS : COMMAND_HEREDOC;
        scan->position += command_byte(scan, 2) == '-' ? 3 : 2;
    } else {
        char next = command_byte(scan, 1);
        scan->position += next != '\0' && strchr(">&|", next) != NULL ? 2 : 1;
    }
}

static void read_ampersand(command_scan *scan) {
    scan->position++;
    if (command_byte(scan, 0) == '>') {
        read_redirect(scan);
    } else {
        command_end(scan);
    }
}

static void read_semicolon(command_scan *scan) {
    command_frame *frame = command_top(scan);
    char next = command_byte(scan, 1);
    command_end(scan);
    scan->position++;
    if (frame->cases == 0 || (next != ';' && next != '&')) return;
    frame->stage = COMMAND_PATTERN;
    while (command_byte(scan, 0) == ';' || command_byte(scan, 0) == '&') scan->position++;
}

static void open_paren(command_scan *scan) {
    command_frame *frame = command_top(scan);
    if (frame->stage != COMMAND_PATTERN && command_byte(scan, 1) == '(') {
        command_end(scan);
        frame->stage = COMMAND_ARGUMENTS;
        command_push(scan, COMMAND_PARENS, 2, 2);
        return;
    }
    if (frame->stage != COMMAND_PATTERN) {
        command_end(scan);
        frame->parens++;
    }
    scan->position++;
}

static void close_paren(command_scan *scan) {
    command_frame *frame = command_top(scan);
    scan->position++;
    if (frame->stage == COMMAND_PATTERN) {
        frame->stage = COMMAND_PROGRAM;
        return;
    }
    command_end(scan);
    if (frame->parens > 0) {
        frame->parens--;
        frame->stage = COMMAND_ARGUMENTS;
    } else if (frame->mode == COMMAND_SUBSTITUTION) {
        scan->depth--;
    }
}

static bool is_blank(const command_scan *scan, const command_frame *frame) {
    char byte = command_byte(scan, 0);
    return byte == ' ' || byte == '\t' || byte == '\r' || frame->stage == COMMAND_TEST;
}

static void read_bracket(command_scan *scan) {
    char byte = command_byte(scan, 0);
    if (byte == '(') {
        open_paren(scan);
    } else if (byte == ')') {
        close_paren(scan);
    } else {
        read_redirect(scan);
    }
}

static void read_operator(command_scan *scan) {
    char byte = command_byte(scan, 0);
    if (byte == '\n') {
        end_line(scan);
    } else if (byte == ';') {
        read_semicolon(scan);
    } else if (is_blank(scan, command_top(scan))) {
        scan->position++;
    } else if (byte == '&') {
        read_ampersand(scan);
    } else if (byte == '|') {
        command_end(scan);
        scan->position++;
    } else {
        read_bracket(scan);
    }
}

static bool opens_parens(const command_scan *scan) {
    return command_byte(scan, 0) == '(' && strchr("=?*+@!", scan->text.ptr[scan->position - 1]) != NULL;
}

static bool is_named_descriptor(core_str_t word) {
    core_str_t name = {word.ptr + 1, word.len - 1};
    size_t length;
    if (word.len < 3 || word.ptr[0] != '{' || word.ptr[word.len - 1] != '}') return false;
    length = command_identifier_length(name);
    return length > 0 && (length + 2 == word.len || (name.ptr[length] == '[' && word.ptr[word.len - 2] == ']'));
}

static bool is_descriptor(const command_scan *scan, const command_frame *frame) {
    const core_str_t word = {scan->text.ptr + frame->word, scan->position - frame->word};
    size_t index;
    char byte = command_byte(scan, 0);
    if (byte != '<' && byte != '>') return false;
    if (is_named_descriptor(word)) return true;
    for (index = 0; index < word.len; index++) {
        if (word.ptr[index] < '0' || word.ptr[index] > '9') return false;
    }
    return true;
}

static void leave_word(command_scan *scan) {
    command_frame *frame = command_top(scan);
    if (opens_parens(scan)) {
        command_push(scan, COMMAND_PARENS, 1, 1);
    } else if (is_descriptor(scan, frame)) {
        frame->in_word = false;
    } else {
        command_word_end(scan);
    }
}

static bool opens_process(command_scan *scan) {
    char byte = command_byte(scan, 0);
    return (byte == '<' || byte == '>') && command_byte(scan, 1) == '(' && command_top(scan)->stage != COMMAND_TEST;
}

static void open_process(command_scan *scan) {
    if (!command_top(scan)->in_word) command_word_start(scan);
    command_push(scan, COMMAND_SUBSTITUTION, 2, 0);
}

static bool skip_between_words(command_scan *scan) {
    char byte = command_byte(scan, 0);
    if (byte == '\\' && command_byte(scan, 1) == '\n') {
        scan->position += 2;
        return true;
    }
    if (byte != '#') return false;
    while (scan->position < scan->text.len && command_byte(scan, 0) != '\n') scan->position++;
    return true;
}

static bool opens_index(command_scan *scan) {
    const command_frame *frame = command_top(scan);
    const core_str_t name = {scan->text.ptr + frame->word, scan->position - frame->word};
    if (command_byte(scan, 0) != '[' || frame->stage != COMMAND_PROGRAM || frame->rule != NULL) return false;
    return frame->redirect == COMMAND_NO_REDIRECT && name.len > 0 && command_identifier_length(name) == name.len;
}

void command_list_step(command_scan *scan) {
    const command_frame *frame = command_top(scan);
    if (opens_process(scan)) {
        open_process(scan);
    } else if (is_end_of_word(command_byte(scan, 0)) && frame->in_word) {
        leave_word(scan);
    } else if (is_end_of_word(command_byte(scan, 0))) {
        read_operator(scan);
    } else if (frame->in_word || !skip_between_words(scan)) {
        if (!frame->in_word) command_word_start(scan);
        if (opens_index(scan)) {
            command_push(scan, COMMAND_INDEX, 1, 1);
        } else {
            command_word_step(scan);
        }
    }
}
