#include "tools/lake/command/kind/command_kind.h"

#include "tools/lake/command/kind/src/command_names.h"
#include "tools/lake/command/kind/src/command_scan.h"

static bool in_list(command_scan *scan) {
    return command_top(scan)->mode == COMMAND_LIST || command_top(scan)->mode == COMMAND_SUBSTITUTION;
}

static void close_lists(command_scan *scan, uint32_t depth) {
    while (scan->depth > depth) {
        if (in_list(scan)) command_end(scan);
        scan->depth--;
    }
}

static void leave_text(command_scan *scan) {
    close_lists(scan, scan->inner_depth);
    scan->text = scan->outer_text;
    scan->position = scan->outer_position;
    scan->inner_depth = 0;
    scan->heredoc_count = scan->heredoc_base;
    scan->heredoc_base = 0;
}

static bool step(command_scan *scan) {
    if (scan->lost) return false;
    if (scan->position < scan->text.len) {
        if (in_list(scan)) {
            command_list_step(scan);
        } else {
            command_quoted_step(scan);
        }
        return true;
    }
    scan->position = scan->text.len;
    if (in_list(scan) && command_top(scan)->in_word) {
        command_word_end(scan);
        return true;
    }
    if (scan->inner_depth == 0) return false;
    leave_text(scan);
    return true;
}

static void start(command_scan *scan, const command_words *pass, core_str_t command) {
    scan->pass = pass;
    scan->text = command;
    scan->position = 0;
    scan->depth = 0;
    scan->inner_depth = 0;
    scan->collect = 0;
    scan->loops = 0;
    scan->heredoc_base = 0;
    scan->heredoc_count = 0;
    scan->lost = command.len > COMMAND_TEXT_BYTES;
    scan->waits = false;
    scan->heavy.count = 0;
    scan->light.count = 0;
    command_push(scan, COMMAND_LIST, 0, 0);
}

static bool pass_ok(const command_words *pass) {
    size_t index;
    if (pass->count > COMMAND_PASS_WORDS) return false;
    for (index = 0; index < pass->count; index++) {
        if (!command_word_ok(pass->words[index])) return false;
    }
    return true;
}

bool command_kind(command_scan *scan, const command_words *pass, core_str_t command, core_buf_t *kind) {
    if (!pass_ok(pass)) return false;
    start(scan, pass, command);
    while (step(scan)) {}
    if (!scan->lost) close_lists(scan, 0);
    return command_picks_write(scan, kind);
}
