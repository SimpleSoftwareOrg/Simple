#include <string.h>

#include "lib/ds/shfind/src/shfind_internal.h"

enum { FIRST_BYTES = 65536, MARK_LEAST = 2, EXIT_OF_A_FAULT = 2 };

bool shfind_shows_names(const shfind_run *run) {
    if (shfind_has(run, SHFIND_NAMES | SHFIND_NO_NAMES)) return shfind_has(run, SHFIND_NAMES);
    return run->options.operands > 1 || run->walk.active;
}

void shfind_go_on(shfind_run *run) {
    run->stage = run->walk.active ? SHFIND_WALK : SHFIND_OPERAND;
}

void shfind_open_text(shfind_run *run, core_str_t text, bool explicit_name) {
    run->file = (shfind_file){.source = text, .explicit_name = explicit_name, .number = 1};
    for (size_t index = 0; index < run->pattern.key_count; index++) {
        run->pattern.keys[index].next = 0;
        run->pattern.keys[index].hit = false;
    }
    run->searched = true;
    run->stage = SHFIND_CHECK;
}

static void put_name(shfind_run *run) {
    shfind_put(run, run->name);
    shfind_put_word(run, "\n");
}

static void put_file(shfind_run *run) {
    put_name(run);
    run->matched = true;
    shfind_go_on(run);
}

void shfind_open_row(shfind_run *run, const treerows_row *row, bool explicit_name) {
    const treerows_port *tree = run->call.tree;
    core_str_t text = {0};
    if (!explicit_name) run->name = (core_str_t){run->shown, run->shown_length};
    if (shfind_has(run, SHFIND_FILES)) {
        put_file(run);
        return;
    }
    if (!tree->bytes(tree->context, row, &text)) {
        run->not_ours = true;
        return;
    }
    shfind_open_text(run, text, explicit_name);
}

static bool next_operand(shfind_run *run) {
    shfind_token token = shfind_read(run, &run->reader);
    while (token.kind != SHFIND_END && token.kind != SHFIND_WORD_GIVEN) token = shfind_read(run, &run->reader);
    run->name = token.text;
    return token.kind == SHFIND_WORD_GIVEN;
}

static void say_nothing_searched(shfind_run *run) {
    run->failed = true;
    run->to_errors = true;
    shfind_put_word(run, "rg: No files were searched, which means ripgrep probably applied a filter you didn't expect.\n"
                         "Running with --debug will show why files are being skipped.\n");
}

static void finish(shfind_run *run) {
    if (run->ripgrep && run->bare && !run->searched && !shfind_has(run, SHFIND_FILES)) say_nothing_searched(run);
    run->finished = true;
    run->exit_code = run->matched ? 0 : 1;
    if (run->failed && !(run->matched && shfind_has(run, SHFIND_QUIET))) run->exit_code = EXIT_OF_A_FAULT;
}

static void open_input(shfind_run *run) {
    run->name = core_str_from_cstr(run->ripgrep ? "<stdin>" : "(standard input)");
    if (shfind_has(run, SHFIND_FILES)) {
        put_file(run);
        return;
    }
    if (run->input_read) {
        run->not_ours = true;
        return;
    }
    run->input_read = true;
    shfind_open_text(run, run->call.input, true);
}

static void open_bare(shfind_run *run) {
    bool reads_input = run->ripgrep ? run->call.has_input && !shfind_has(run, SHFIND_FILES) : !shfind_has(run, SHFIND_RECURSIVE);
    if (reads_input) {
        open_input(run);
        return;
    }
    run->walk.spot = (shfind_spot){0};
    shfind_walk_begin(run, (core_str_t){0});
}

static void open_named(shfind_run *run) {
    shfind_found found = shfind_resolve(run, run->name, &run->walk.spot);
    const treerows_row *row = run->walk.spot.row;
    bool folder = found == SHFIND_FOUND && shfind_is_folder(row);
    if (found != SHFIND_FOUND) {
        shfind_complain(run, found);
    } else if (!shfind_wanted_named(run, run->name, folder)) {
        return;
    } else if (!folder) {
        shfind_open_row(run, row, true);
    } else if (shfind_has(run, SHFIND_RECURSIVE)) {
        shfind_walk_begin(run, run->name);
    } else {
        shfind_complain(run, SHFIND_IS_FOLDER);
        shfind_open_text(run, (core_str_t){0}, true);
    }
}

void shfind_operand_step(shfind_run *run) {
    if (run->options.operands == 0 && !run->bare) {
        run->bare = true;
        open_bare(run);
    } else if (!next_operand(run)) {
        finish(run);
    } else if (shfind_is(run->name, "-")) {
        open_input(run);
    } else {
        open_named(run);
    }
}

static bool has_mark(core_str_t text) {
    static const char *const marks[] = {"\xEF\xBB\xBF", "\xFE\xFF", "\xFF\xFE"};
    for (size_t index = 0; text.len >= MARK_LEAST && index < sizeof marks / sizeof marks[0]; index++) {
        if (core_str_starts_with(text, core_str_from_cstr(marks[index]))) return true;
    }
    return false;
}

static void judge_binary(shfind_run *run, size_t zero) {
    shfind_file *file = &run->file;
    file->binary = true;
    run->stage = SHFIND_SEARCH;
    if (zero >= FIRST_BYTES) {
        run->not_ours = true;
    } else if (run->ripgrep && !file->explicit_name) {
        shfind_go_on(run);
    } else if (run->ripgrep) {
        run->not_ours = run->not_ours || shfind_has(run, SHFIND_COUNTS) || !run->pattern.certain;
    }
}

void shfind_check_step(shfind_run *run) {
    shfind_file *file = &run->file;
    core_str_t rest = shfind_behind(file->source, file->checked);
    if (run->ripgrep && file->checked == 0 && has_mark(rest)) run->not_ours = true;
    if (rest.len > run->left) rest.len = run->left;
    const char *zero = rest.len == 0 ? NULL : memchr(rest.ptr, '\0', rest.len);
    if (zero != NULL) rest.len = (size_t)(zero - rest.ptr);
    file->checked += rest.len;
    shfind_spend(run, rest.len);
    if (zero != NULL) {
        judge_binary(run, file->checked);
    } else if (file->checked == file->source.len) {
        run->stage = SHFIND_SEARCH;
    }
}

static void close_count(shfind_run *run) {
    if (run->ripgrep && run->file.selected == 0) return;
    if (shfind_shows_names(run)) {
        shfind_put(run, run->name);
        shfind_put_word(run, ":");
    }
    shfind_put_number(run, run->file.selected);
    shfind_put_word(run, "\n");
}

static void close_binary(shfind_run *run) {
    if (!run->ripgrep) {
        run->to_errors = true;
        shfind_put_word(run, "grep: ");
        shfind_put(run, run->name);
        shfind_put_word(run, ": binary file matches\n");
        return;
    }
    if (shfind_shows_names(run)) {
        shfind_put(run, run->name);
        shfind_put_word(run, ": ");
    }
    shfind_put_word(run, "binary file matches (found \"\\0\" byte around offset ");
    shfind_put_number(run, run->file.checked);
    shfind_put_word(run, ")\n");
}

static void close_list(shfind_run *run) {
    bool selected = run->file.selected != 0;
    if (selected == shfind_has(run, SHFIND_WITH)) put_name(run);
    if (selected && run->file.binary && run->options.most != shfind_not_given) run->not_ours = true;
}

void shfind_close_step(shfind_run *run) {
    const shfind_file *file = &run->file;
    run->matched = run->matched || file->selected != 0;
    shfind_go_on(run);
    if (shfind_has(run, SHFIND_QUIET)) {
        if (run->matched) finish(run);
    } else if (shfind_has(run, SHFIND_WITH | SHFIND_WITHOUT)) {
        close_list(run);
    } else if (shfind_has(run, SHFIND_COUNTS)) {
        close_count(run);
    } else if (file->garbled || (file->binary && file->selected != 0)) {
        close_binary(run);
    }
}
