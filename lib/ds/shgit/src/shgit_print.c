#include "lib/ds/shgit/src/shgit_internal.h"

static const char *mode_number(uint8_t mode) {
    if (mode == TREEROWS_EXECUTABLE) return "100755\n";
    if (mode == TREEROWS_LINK) return "120000\n";
    return "100644\n";
}

static bool is_typechange(const shgit_file *file) {
    if (file->before == NULL || file->after == NULL) return false;
    return (file->before->mode == TREEROWS_LINK) != (file->after->mode == TREEROWS_LINK);
}

static void advance_file(shgit_run *run, bool split) {
    if (split && !run->second) {
        run->second = true;
        return;
    }
    run->second = false;
    run->at++;
}

static void put_modes(shgit_run *run, const treerows_row *old_row, const treerows_row *new_row) {
    if (old_row == NULL) {
        shgit_put_word(run, "new file mode ");
        shgit_put_word(run, mode_number(new_row->mode));
        return;
    }
    if (new_row == NULL) {
        shgit_put_word(run, "deleted file mode ");
        shgit_put_word(run, mode_number(old_row->mode));
        return;
    }
    if (old_row->mode != new_row->mode) {
        shgit_put_word(run, "old mode ");
        shgit_put_word(run, mode_number(old_row->mode));
        shgit_put_word(run, "new mode ");
        shgit_put_word(run, mode_number(new_row->mode));
    }
}

static void put_binary(shgit_run *run, const treerows_row *old_row, const treerows_row *new_row, core_str_t names[2]) {
    core_str_t old_plain = old_row != NULL ? shgit_no_tab(names[0]) : core_str_from_cstr("/dev/null");
    core_str_t new_plain = new_row != NULL ? shgit_no_tab(names[1]) : core_str_from_cstr("/dev/null");
    shgit_put_word(run, "Binary files ");
    shgit_put(run, old_plain);
    shgit_put_word(run, " and ");
    shgit_put(run, new_plain);
    shgit_put_word(run, " differ\n");
}

static bool load_side(const treerows_port *port, const treerows_row *row, core_str_t *bytes) {
    *bytes = (core_str_t){"", 0};
    if (row == NULL) return true;
    return port->bytes(port->context, row, bytes);
}

static void emit_too_large(shgit_run *run) {
    const shgit_file *file = shgit_file_at(run, run->at);
    run->too_large = false;
    run->to_errors = true;
    shgit_put_word(run, "git diff: ");
    shgit_put(run, (core_str_t){file->path, file->length});
    shgit_put_word(run, ": too large to show; at most 16 MiB and 65536 lines\n");
    advance_file(run, is_typechange(file));
}

static void emit_body(shgit_run *run) {
    core_str_t piece;
    if (textdiff_next(&run->call.memory->diff, &piece)) {
        shgit_put(run, piece);
        return;
    }
    run->in_body = false;
    advance_file(run, is_typechange(shgit_file_at(run, run->at)));
}

static void finish_diff_answer(shgit_run *run, textdiff_answer answer, const treerows_row *sides[2], core_str_t names[2]) {
    bool split = is_typechange(shgit_file_at(run, run->at));
    if (answer == TEXTDIFF_CHANGED) {
        run->in_body = true;
        return;
    }
    if (answer == TEXTDIFF_BAD_NAME) {
        run->not_ours = true;
        return;
    }
    if (answer == TEXTDIFF_SAME) {
        advance_file(run, split);
        return;
    }
    put_binary(run, sides[0], sides[1], names);
    if (answer == TEXTDIFF_TOO_LONG || answer == TEXTDIFF_TOO_MANY_LINES) run->too_large = true;
    else advance_file(run, split);
}

static void put_header(shgit_run *run, const treerows_row *sides[2], core_str_t names[2]) {
    shgit_put_word(run, "diff --git ");
    shgit_put(run, shgit_no_tab(names[0]));
    shgit_put_word(run, " ");
    shgit_put(run, shgit_no_tab(names[1]));
    shgit_put_word(run, "\n");
    put_modes(run, sides[0], sides[1]);
}

static void emit_head(shgit_run *run, const shgit_file *file) {
    bool split = is_typechange(file);
    const treerows_row *sides[2] = {split && run->second ? NULL : file->before, split && !run->second ? NULL : file->after};
    core_str_t texts[2];
    core_str_t names[2];
    if (!load_side(run->ask.base, sides[0], &texts[0]) || !load_side(run->call.work, sides[1], &texts[1])) {
        run->not_ours = true;
        return;
    }
    names[0] = shgit_shown_tab(run, 0, core_str_from_cstr("a/"), (core_str_t){file->path, file->length});
    names[1] = shgit_shown_tab(run, 1, core_str_from_cstr("b/"), (core_str_t){file->path, file->length});
    put_header(run, sides, names);
    if (core_str_eq(texts[0], texts[1])) {
        advance_file(run, split);
        return;
    }
    textdiff_ask ask = {sides[0] != NULL ? names[0] : core_str_from_cstr("/dev/null"),
                        sides[1] != NULL ? names[1] : core_str_from_cstr("/dev/null"), texts[0], texts[1], TEXTDIFF_AROUND};
    finish_diff_answer(run, textdiff_begin(&run->call.memory->diff, &ask), sides, names);
}

static bool is_repo_file(const shgit_file *file) {
    if (file->before != NULL && file->before->mode == TREEROWS_REPOSITORY) return true;
    return file->after != NULL && file->after->mode == TREEROWS_REPOSITORY;
}

static void emit_active_step(shgit_run *run) {
    if (run->too_large) emit_too_large(run);
    else emit_body(run);
}

void shgit_print_step(shgit_run *run) {
    const shgit_file *file;
    if (run->too_large || run->in_body) {
        emit_active_step(run);
        return;
    }
    if (run->at >= run->call.memory->count) {
        run->stage = SHGIT_END;
        return;
    }
    file = shgit_file_at(run, run->at);
    if (is_repo_file(file)) {
        run->not_ours = true;
        return;
    }
    emit_head(run, file);
}
