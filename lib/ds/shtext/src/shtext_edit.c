#include <string.h>

#include "lib/ds/shtext/src/shtext_internal.h"

enum { SED_READ = 0, SED_COMMAND, SED_PRINT, SED_APPEND, SED_COUNT, SED_TAIL, SED_REPORT };

static uint64_t count_feeds(core_str_t text) {
    uint64_t count = 0;
    for (size_t index = 0; index < text.len; index++) {
        if (text.ptr[index] == '\n') count++;
    }
    return count;
}

static void put_held(shtext_run *run) {
    if (run->editing.held) {
        shtext_put_word(run, "\n");
        run->editing.held = false;
    }
}

static void put_space(shtext_run *run) {
    put_held(run);
    shtext_put(run, run->editing.space);
    if (run->ended) shtext_put_word(run, "\n");
    else run->editing.held = true;
    run->editing.written += 1u + count_feeds(run->editing.space);
    run->editing.kept = run->editing.kept || core_str_eq(run->editing.space, run->editing.line);
}

static void put_text(shtext_run *run, core_str_t text) {
    put_held(run);
    shtext_put(run, text);
    run->editing.written += count_feeds(text);
}

static void put_number_line(shtext_run *run) {
    put_held(run);
    shtext_put_number(run, run->editing.number, 1);
    shtext_put_word(run, "\n");
    run->editing.written++;
}

static bool is_at(shtext_run *run, const shtext_address *address) {
    if (address->kind == SHTEXT_LINE) return run->editing.number == address->line;
    if (address->kind == SHTEXT_LAST) return run->editing.last;
    if (!shtext_fits(run, address->pattern)) {
        run->not_ours = true;
        return false;
    }
    const shtext_pattern *pattern = &run->call.memory->patterns[address->pattern];
    uint64_t before = run->call.matcher->visited;
    bool found = linematch_find(&pattern->program, (linematch_line){run->editing.space, 0}, run->call.matcher);
    shtext_spend(run, (size_t)((run->call.matcher->visited - before) / SHTEXT_STEP_PRICE));
    return found;
}

static bool is_counted(const shtext_address *second) {
    return second->kind == SHTEXT_LINE || second->kind == SHTEXT_LINES_ON;
}

static bool goes_on(shtext_run *run, shtext_command *command) {
    uint64_t number = run->editing.number;
    command->open = is_counted(&command->second) ? number < command->end : !is_at(run, &command->second);
    command->closed = !command->open;
    return command->second.kind != SHTEXT_LINE || number <= command->end;
}

static bool starts(shtext_run *run, const shtext_command *command) {
    if (command->first.kind != SHTEXT_LINE || command->second.kind == SHTEXT_NO_PLACE) return is_at(run, &command->first);
    return !command->closed && run->editing.number >= command->first.line;
}

static bool begins(shtext_run *run, shtext_command *command) {
    const shtext_address *second = &command->second;
    uint64_t number = run->editing.number;
    if (!starts(run, command)) return false;
    command->end = second->line + (second->kind == SHTEXT_LINES_ON ? number : 0);
    if (is_counted(second)) command->open = number < command->end;
    else command->open = second->kind == SHTEXT_MATCH || (second->kind == SHTEXT_LAST && !run->editing.last);
    command->closed = !command->open;
    return command->first.kind != SHTEXT_LINE || second->kind != SHTEXT_LINE || number <= command->end || number == command->first.line;
}

static bool applies(shtext_run *run, shtext_command *command) {
    if (command->first.kind == SHTEXT_NO_PLACE) return true;
    if (command->second.kind == SHTEXT_NO_PLACE) return is_at(run, &command->first);
    return command->open ? goes_on(run, command) : begins(run, command);
}

static void reset_commands(shtext_run *run) {
    for (size_t index = 0; index < run->editing.command_count; index++) {
        shtext_command *command = &run->call.memory->commands[index];
        command->open = false;
        command->closed = false;
        command->waits = false;
    }
}

static void finish_read(shtext_run *run, core_str_t line, bool inplace) {
    run->editing.number++;
    run->editing.line = line;
    run->editing.space = line;
    run->editing.written = 0;
    run->editing.kept = false;
    run->editing.command = 0;
    run->editing.last = inplace ? run->source.len == 0 : run->rest == 0;
    for (size_t index = 0; index < run->editing.command_count; index++) run->call.memory->commands[index].waits = false;
    run->stage = run->editing.command_count != 0 ? SED_COMMAND : SED_PRINT;
}

static void sed_read_step(shtext_run *run) {
    core_str_t line = {0};
    bool inplace = shtext_has(run, SHTEXT_SED_INPLACE);
    if (!shtext_line(run, &line)) {
        if (inplace) {
            run->file_ready = true;
            run->stage = SED_REPORT;
        } else {
            run->finished = true;
        }
        return;
    }
    finish_read(run, line, inplace);
}

static void run_text_action(shtext_run *run, shtext_command *command) {
    char letter = command->letter;
    if (letter == 'a') {
        command->waits = true;
    } else if (letter == 'i') {
        put_text(run, command->text);
    } else if (letter == 'c') {
        if (command->negated || !command->open) put_text(run, command->text);
        run->editing.command = 0;
        run->stage = SED_APPEND;
    } else if (letter == 'd') {
        run->editing.command = 0;
        run->stage = SED_APPEND;
    } else if (letter == 'q') {
        run->editing.quits = true;
        run->stage = SED_PRINT;
    }
}

static void run_action(shtext_run *run, shtext_command *command) {
    if (command->letter == 's') {
        bool done = shtext_swap(run, command);
        if (!run->not_ours && done && command->print) put_space(run);
    } else if (command->letter == 'p') {
        put_space(run);
    } else if (command->letter == '=') {
        put_number_line(run);
    } else {
        run_text_action(run, command);
    }
}

static void sed_command_step(shtext_run *run) {
    shtext_command *command = &run->call.memory->commands[run->editing.command];
    bool match = applies(run, command);
    if (run->not_ours) return;
    run->editing.command++;
    if (run->editing.command == run->editing.command_count) run->stage = SED_PRINT;
    if (match != command->negated) run_action(run, command);
}

static void sed_print_step(shtext_run *run) {
    if (!shtext_has(run, SHTEXT_SED_QUIET)) put_space(run);
    run->editing.command = 0;
    run->stage = SED_APPEND;
}

static void sed_append_step(shtext_run *run) {
    while (run->editing.command < run->editing.command_count) {
        shtext_command *command = &run->call.memory->commands[run->editing.command];
        run->editing.command++;
        if (command->waits) {
            command->waits = false;
            put_text(run, command->text);
            return;
        }
    }
    run->stage = SED_COUNT;
}

static void sed_count_step(shtext_run *run) {
    if (run->editing.quits && run->editing.held) {
        put_held(run);
        run->editing.kept = false;
    }
    if (run->editing.written == 0) {
        run->counts.deleted++;
    } else {
        run->counts.added += run->editing.written - 1u;
        if (!run->editing.kept) run->counts.replaced++;
    }
    if (!run->editing.quits) {
        run->stage = SED_READ;
    } else if (shtext_has(run, SHTEXT_SED_INPLACE)) {
        run->stage = SED_TAIL;
    } else {
        run->finished = true;
    }
}

static void sed_tail_step(shtext_run *run) {
    core_str_t line = {0};
    if (!shtext_line(run, &line)) {
        run->file_ready = true;
        run->stage = SED_REPORT;
        return;
    }
    run->counts.deleted++;
}

static void next_file(shtext_run *run) {
    if (run->editing.quits || run->file + 1u >= run->file_count) {
        run->finished = true;
        return;
    }
    run->file++;
    run->source = run->call.memory->files[run->file].bytes;
    run->editing.number = 0;
    run->editing.held = false;
    memset(&run->counts, 0, sizeof run->counts);
    reset_commands(run);
    run->stage = SED_READ;
}

static void sed_report_step(shtext_run *run) {
    uint64_t total = run->counts.replaced + run->counts.deleted + run->counts.added;
    run->to_errors = true;
    shtext_put_word(run, "sed: ");
    shtext_put(run, run->call.memory->files[run->file].path);
    shtext_put_word(run, ": ");
    shtext_put_number(run, total, 1);
    shtext_put_word(run, total == 1u ? " line changed (" : " lines changed (");
    shtext_put_number(run, run->counts.replaced, 1);
    shtext_put_word(run, " replaced, ");
    shtext_put_number(run, run->counts.deleted, 1);
    shtext_put_word(run, " deleted, ");
    shtext_put_number(run, run->counts.added, 1);
    shtext_put_word(run, " added)\n");
    next_file(run);
}

void shtext_sed_step(shtext_run *run) {
    if (run->stage == SED_READ) sed_read_step(run);
    else if (run->stage == SED_COMMAND) sed_command_step(run);
    else if (run->stage == SED_PRINT) sed_print_step(run);
    else if (run->stage == SED_APPEND) sed_append_step(run);
    else if (run->stage == SED_COUNT) sed_count_step(run);
    else if (run->stage == SED_TAIL) sed_tail_step(run);
    else sed_report_step(run);
}
