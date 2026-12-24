#include <string.h>

#include "tools/lake/command/kind/src/command_names.h"
#include "tools/lake/command/kind/src/command_rules.h"
#include "tools/lake/command/kind/src/command_scan.h"

static core_str_t word_text(const command_scan *scan, const command_frame *frame) {
    core_str_t text = {scan->text.ptr + frame->word, scan->position - frame->word};
    return text;
}

static bool is_passed(const command_scan *scan, const command_name *name) {
    size_t index;
    for (index = 0; index < scan->pass->count; index++) {
        if (core_str_eq(scan->pass->words[index], command_name_text(name))) return true;
    }
    return false;
}

static void use_rule(command_scan *scan, const command_rule *rule, const command_name *name) {
    static const uint8_t stages[] = {
        [COMMAND_WRAPPER] = COMMAND_PROGRAM,     [COMMAND_SHELL] = COMMAND_SCRIPT,  [COMMAND_INTERPRETER] = COMMAND_SCRIPT,
        [COMMAND_WITH_WORD] = COMMAND_SECOND,    [COMMAND_SILENT] = COMMAND_ARGUMENTS, [COMMAND_LIGHT] = COMMAND_ARGUMENTS,
        [COMMAND_GIVEN] = COMMAND_PROGRAM,
    };
    command_frame *frame = command_top(scan);
    bool sleeps = core_str_eq(command_name_text(name), core_str_from_cstr("sleep"));
    frame->rule = rule;
    frame->operands = rule->operands;
    frame->stage = stages[rule->role];
    frame->program = *name;
    if (rule->role != COMMAND_LIGHT) return;
    if (sleeps && scan->loops > 0) {
        scan->waits = true;
    } else {
        command_pick(&scan->light, name);
    }
}

static void use_name(command_scan *scan, bool is_script) {
    command_frame *frame = command_top(scan);
    const command_rule *rule;
    command_name name;
    command_name_file(&name, word_text(scan, frame));
    if (frame->phrase) command_name_unknown(&name);
    rule = is_passed(scan, &name) ? &command_rule_given : command_rule_find(command_name_text(&name));
    if (rule != NULL && (!is_script || rule->role == COMMAND_GIVEN)) {
        use_rule(scan, rule, &name);
        return;
    }
    command_pick(&scan->heavy, &name);
    frame->stage = COMMAND_ARGUMENTS;
}

static bool keyword_opens(command_scan *scan, core_str_t word) {
    command_frame *frame = command_top(scan);
    if (command_listed("while until for select", word)) scan->loops++;
    if (command_listed("for select", word)) {
        frame->stage = COMMAND_ARGUMENTS;
    } else if (command_listed("case", word)) {
        frame->stage = COMMAND_SUBJECT;
    } else if (command_listed("function", word)) {
        frame->stage = COMMAND_FUNCTION;
    } else if (command_listed("[[", word)) {
        frame->stage = COMMAND_TEST;
    } else {
        return command_listed("if then else elif do while until { ! coproc", word);
    }
    return true;
}

static bool keyword_closes(command_scan *scan, core_str_t word) {
    command_frame *frame = command_top(scan);
    if (!command_listed("done fi } esac [ :", word)) return false;
    if (command_listed("done", word) && scan->loops > 0) scan->loops--;
    if (command_listed("esac", word) && frame->cases > 0) frame->cases--;
    frame->stage = COMMAND_ARGUMENTS;
    return true;
}

static bool is_assignment(core_str_t word, size_t start) {
    size_t index;
    for (index = start; index < word.len; index++) {
        if (word.ptr[index] == '=') return index > 0;
        if (strchr("/({` \t\n", word.ptr[index]) != NULL) return false;
    }
    return false;
}

static bool skip_function(command_scan *scan) {
    size_t offset = 0;
    while (command_byte(scan, offset) == ' ') offset++;
    if (command_byte(scan, offset) != '(') return false;
    offset++;
    while (command_byte(scan, offset) == ' ') offset++;
    if (command_byte(scan, offset) != ')') return false;
    scan->position += offset + 1;
    return true;
}

static uint32_t take_option(command_scan *scan, core_str_t word) {
    command_frame *frame = command_top(scan);
    uint32_t found = command_rule_option(frame->rule, word);
    if ((found & COMMAND_OPTION_VALUE) != 0) frame->skip = true;
    if ((found & COMMAND_OPTION_TEXT) != 0) frame->text_next = true;
    return found;
}

static void read_program(command_scan *scan, core_str_t word) {
    command_frame *frame = command_top(scan);
    if (frame->rule != NULL && word.ptr[0] == '-') {
        if ((take_option(scan, word) & COMMAND_OPTION_STOP) != 0) frame->stage = COMMAND_ARGUMENTS;
        return;
    }
    if (is_assignment(word, frame->index_end - frame->word)) return;
    if (frame->operands > 0) {
        frame->operands--;
        return;
    }
    if (keyword_opens(scan, word) || keyword_closes(scan, word) || skip_function(scan)) return;
    use_name(scan, false);
}

static void pick_program(command_scan *scan) {
    command_frame *frame = command_top(scan);
    command_pick(&scan->heavy, &frame->program);
    frame->stage = COMMAND_ARGUMENTS;
}

static void enter_text(command_scan *scan) {
    command_top(scan)->stage = COMMAND_ARGUMENTS;
    scan->outer_text = scan->text;
    scan->outer_position = scan->position;
    scan->inner_depth = scan->depth;
    scan->heredoc_base = scan->heredoc_count;
    scan->text = core_buf_str(&scan->inner);
    scan->position = 0;
    scan->collect = 0;
    command_push(scan, COMMAND_LIST, 0, 0);
}

static void read_script(command_scan *scan, core_str_t word) {
    command_frame *frame = command_top(scan);
    bool is_option = word.ptr[0] == '-' || word.ptr[0] == '+';
    if (is_option && word.len > 1) {
        if ((take_option(scan, word) & COMMAND_OPTION_STOP) != 0) pick_program(scan);
    } else if (frame->text_next && scan->collect == scan->depth) {
        enter_text(scan);
    } else if (frame->text_next || is_option) {
        pick_program(scan);
    } else {
        use_name(scan, true);
    }
}

static void read_second(command_scan *scan, core_str_t word) {
    command_frame *frame = command_top(scan);
    command_name second;
    if (word.ptr[0] == '+') return;
    if (word.ptr[0] == '-') {
        if ((take_option(scan, word) & COMMAND_OPTION_STOP) != 0) pick_program(scan);
        return;
    }
    command_name_word(&second, word);
    command_name_join(&frame->program, &second);
    pick_program(scan);
}

static void read_shell_word(command_scan *scan, core_str_t word) {
    command_frame *frame = command_top(scan);
    if (frame->stage == COMMAND_FUNCTION) {
        frame->stage = COMMAND_PROGRAM;
        (void)skip_function(scan);
    } else if (frame->stage == COMMAND_TEST && command_listed("]]", word)) {
        frame->stage = COMMAND_ARGUMENTS;
    } else if (frame->stage == COMMAND_SUBJECT && command_listed("in", word)) {
        frame->stage = COMMAND_PATTERN;
        frame->cases++;
    } else if (frame->stage == COMMAND_PATTERN && command_listed("esac", word)) {
        (void)keyword_closes(scan, word);
    }
}

static void read_stage(command_scan *scan, core_str_t word) {
    uint8_t stage = command_top(scan)->stage;
    if (stage == COMMAND_PROGRAM) {
        read_program(scan, word);
    } else if (stage == COMMAND_SCRIPT) {
        read_script(scan, word);
    } else if (stage == COMMAND_SECOND) {
        read_second(scan, word);
    } else {
        read_shell_word(scan, word);
    }
}

static void keep_heredoc(command_scan *scan, core_str_t word, bool tabs) {
    if (scan->heredoc_count == COMMAND_HEREDOCS) {
        scan->lost = true;
        return;
    }
    scan->heredocs[scan->heredoc_count].end = word;
    scan->heredocs[scan->heredoc_count++].tabs = tabs;
}

void command_word_start(command_scan *scan) {
    command_frame *frame = command_top(scan);
    bool is_text = frame->stage == COMMAND_SCRIPT && frame->text_next && !frame->skip && frame->redirect == COMMAND_NO_REDIRECT;
    frame->in_word = true;
    frame->phrase = false;
    frame->word = scan->position;
    frame->index_end = scan->position;
    if (!is_text || scan->collect != 0 || scan->inner_depth != 0) return;
    scan->collect = scan->depth;
    (void)core_buf_init(&scan->inner, scan->inner_text, sizeof scan->inner_text);
}

void command_word_end(command_scan *scan) {
    command_frame *frame = command_top(scan);
    core_str_t word = word_text(scan, frame);
    uint8_t redirect = frame->redirect;
    frame->in_word = false;
    frame->redirect = COMMAND_NO_REDIRECT;
    if (redirect == COMMAND_HEREDOC || redirect == COMMAND_HEREDOC_TABS) {
        keep_heredoc(scan, word, redirect == COMMAND_HEREDOC_TABS);
    } else if (redirect == COMMAND_NO_REDIRECT && frame->skip) {
        frame->skip = false;
    } else if (redirect == COMMAND_NO_REDIRECT) {
        read_stage(scan, word);
    }
    if (scan->collect == scan->depth) scan->collect = 0;
}

void command_end(command_scan *scan) {
    command_frame *frame = command_top(scan);
    frame->redirect = COMMAND_NO_REDIRECT;
    if (frame->stage == COMMAND_SUBJECT || frame->stage == COMMAND_PATTERN || frame->stage == COMMAND_TEST) return;
    if (frame->stage == COMMAND_SCRIPT || frame->stage == COMMAND_SECOND) pick_program(scan);
    frame->stage = COMMAND_PROGRAM;
    frame->rule = NULL;
    frame->operands = 0;
    frame->skip = false;
    frame->text_next = false;
}
