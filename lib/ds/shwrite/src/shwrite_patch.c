#include <string.h>

#include "lib/ds/shwrite/src/shwrite_internal.h"

enum { MIDPOINT_HALVES = 2 };

enum {
    KIND_NONE = 0,
    KIND_NEW = 1,
    KIND_GONE = 2,
    KIND_RENAME = 3,
    KIND_COPY = 4
};

static const char binary_files[] = "Binary files ";
static const char only_in[] = "Only in ";
static const char git_header[] = "diff --git ";

enum { NAME_LINES = 2, NAME_MARK = sizeof "--- " - 1, SHORTEST_PAIR = sizeof "a b" - 1 };

typedef struct meta_rule {
    const char *prefix;
    uint8_t kind;
    bool is_mode;
    bool is_old_mode;
    bool is_from;
} meta_rule;

static const meta_rule g_meta[] = {
    {"new file mode ", KIND_NEW, true, false, false},
    {"deleted file mode ", KIND_GONE, true, false, false},
    {"new mode ", KIND_NONE, true, false, false},
    {"old mode ", KIND_NONE, true, true, false},
    {"rename from ", KIND_RENAME, false, false, true},
    {"copy from ", KIND_COPY, false, false, true},
    {"rename to ", KIND_RENAME, false, false, false},
    {"copy to ", KIND_COPY, false, false, false},
};

typedef struct patch_run {
    core_str_t input;
    size_t pos;
    size_t line_num;
    int8_t strip;
    size_t files;
    size_t hunks;
    size_t moved;
    size_t out_start;
    const treerows_row *old_row;
    shwrite_patch_flags flags;
    shwrite_hunk_state state;
} patch_run;

static bool refuse_line(shwrite_work *work, size_t line_num, const char *before, const char *after) {
    shwrite_say_begin(work);
    shwrite_say_put(work, before);
    shwrite_say_num(work, line_num);
    shwrite_say_put(work, after);
    shwrite_say_end(work);
    work->said->exit_code = 1;
    work->answer = SHWRITE_REFUSED;
    return false;
}

static bool refuse_lost(shwrite_work *work, size_t line_num) {
    return refuse_line(work, line_num, "line ", " of the patch belongs to no hunk; correct the @@ line in front of it");
}

static bool refuse_quoted(shwrite_work *work, size_t line_num) {
    return refuse_line(work, line_num, "line ", " of the patch has a name in quotes; write it plain, without quotes and escapes");
}

static bool refuse_one_name(shwrite_work *work, size_t line_num) {
    return refuse_line(work, line_num, "line ",
                       " of the patch does not name one file; write diff --git a/PATH b/PATH, "
                       "and for a rename the lines rename from and rename to");
}

static bool refuse_binary(shwrite_work *work, size_t line_num) {
    return refuse_line(work, line_num, "line ", " of the patch is a binary change; leave this file out");
}

static bool refuse_one_side(shwrite_work *work, size_t line_num) {
    return refuse_line(work, line_num, "line ",
                       " of the patch says that a file is on one side only; "
                       "use write or rm for this file and take the line out");
}

static core_str_t strip_nl(core_str_t line) {
    if (line.len != 0 && line.ptr[line.len - 1u] == '\n') line.len--;
    return line;
}

static bool parse_options(shwrite_work *work, int8_t *strip) {
    *strip = -1;
    for (size_t index = 1; index < work->call->count; index++) {
        core_str_t word = work->call->words[index];
        if (shwrite_is(word, "-p0")) {
            *strip = 0;
        } else if (shwrite_is(word, "-p1")) {
            *strip = 1;
        } else {
            return shwrite_refuse(work, "the patch stands in the input; only -p0 and -p1 are known");
        }
    }
    return true;
}

static bool names_at(core_str_t input, size_t pos) {
    size_t scan = pos;
    shwrite_line first = {0};
    shwrite_line second = {0};
    if (!shwrite_line_next(input, &scan, &first)) return false;
    if (!core_str_starts_with(first.text, core_str_from_cstr("--- "))) return false;
    if (!shwrite_line_next(input, &scan, &second)) return false;
    return core_str_starts_with(second.text, core_str_from_cstr("+++ "));
}

static bool section_begins(core_str_t input, size_t pos) {
    core_str_t rest = shwrite_behind(input, pos);
    return core_str_starts_with(rest, core_str_from_cstr(git_header)) || names_at(input, pos);
}

static core_str_t before_tab(core_str_t name) {
    const char *tab = memchr(name.ptr, '\t', name.len);
    return tab == NULL ? name : (core_str_t){name.ptr, (size_t)(tab - name.ptr)};
}

static core_str_t strip_prefix(core_str_t name, bool letters) {
    name = before_tab(name);
    if (shwrite_is(name, "/dev/null")) return (core_str_t){NULL, 0};
    if (!letters) return name;
    const char *slash = memchr(name.ptr, '/', name.len);
    return slash == NULL ? name : shwrite_behind(name, (size_t)(slash - name.ptr) + 1u);
}

static bool take_name(patch_run *run, core_str_t *name) {
    shwrite_line line = {0};
    if (!shwrite_line_next(run->input, &run->pos, &line)) return false;
    *name = shwrite_behind(strip_nl(line.text), NAME_MARK);
    return true;
}

static void keep_names(patch_run *run, core_str_t one, core_str_t two) {
    bool auto_one = shwrite_is(before_tab(one), "/dev/null") || core_str_starts_with(one, core_str_from_cstr("a/"));
    bool auto_two = shwrite_is(before_tab(two), "/dev/null") || core_str_starts_with(two, core_str_from_cstr("b/"));
    bool letters = run->strip == -1 ? (auto_one && auto_two) : (run->strip == 1);
    if (run->flags.kind != KIND_RENAME && run->flags.kind != KIND_COPY) {
        run->flags.old_raw = strip_prefix(one, letters);
        run->flags.new_raw = strip_prefix(two, letters);
    }
}

static bool read_names(shwrite_work *work, patch_run *run) {
    core_str_t one = {0};
    core_str_t two = {0};
    if (!take_name(run, &one) || !take_name(run, &two)) return refuse_lost(work, run->line_num);
    if (shwrite_begins(one, '"')) return refuse_quoted(work, run->line_num);
    if (shwrite_begins(two, '"')) return refuse_quoted(work, run->line_num + 1u);
    keep_names(run, one, two);
    run->flags.has_names = true;
    run->line_num += NAME_LINES;
    return true;
}

static bool check_signature(shwrite_work *work, const patch_run *run, size_t scan) {
    size_t probe = scan;
    shwrite_line next = {0};
    if (!shwrite_line_next(run->input, &probe, &next)) return refuse_lost(work, run->line_num);
    if (next.text.len == 0 || strchr("+- \\@\n", next.text.ptr[0]) != NULL) return refuse_lost(work, run->line_num);
    if (section_begins(run->input, scan)) return refuse_lost(work, run->line_num);
    return true;
}

static bool take_meta_mode(shwrite_work *work, patch_run *run, const meta_rule *rule, core_str_t rest) {
    if (!shwrite_is(rest, "100644") && !shwrite_is(rest, "100755")) {
        return refuse_line(work, run->line_num, "line ", " of the patch has a file mode that is not 100644 or 100755; leave this file out");
    }
    if (!rule->is_old_mode) {
        run->flags.has_mode = true;
        run->flags.mode = shwrite_is(rest, "100755") ? TREEROWS_EXECUTABLE : TREEROWS_PLAIN;
    }
    return true;
}

static bool take_meta_kind(shwrite_work *work, patch_run *run, const meta_rule *rule) {
    if (rule->kind == KIND_NONE) return true;
    if (run->flags.kind != KIND_NONE && run->flags.kind != rule->kind) {
        return refuse_line(work, run->line_num, "line ", " of the patch names a second kind of change; one of new, deleted, rename and copy");
    }
    run->flags.kind = rule->kind;
    return true;
}

static bool take_meta(shwrite_work *work, patch_run *run, const meta_rule *rule, core_str_t line) {
    if (run->flags.has_names) return refuse_lost(work, run->line_num);
    core_str_t rest = shwrite_behind(line, strlen(rule->prefix));
    if (!take_meta_kind(work, run, rule)) return false;
    if (rule->is_mode) return take_meta_mode(work, run, rule, rest);
    if (shwrite_begins(rest, '"')) return refuse_quoted(work, run->line_num);
    if (rule->is_from) {
        run->flags.has_from = true;
        run->flags.old_raw = rest;
    } else {
        run->flags.has_to = true;
        run->flags.new_raw = rest;
    }
    return true;
}

static const meta_rule *find_meta(core_str_t line) {
    for (size_t index = 0; index < sizeof g_meta / sizeof g_meta[0]; index++) {
        if (core_str_starts_with(line, core_str_from_cstr(g_meta[index].prefix))) return &g_meta[index];
    }
    return NULL;
}

static bool refuse_two_names(shwrite_work *work, core_str_t old_name, core_str_t new_name) {
    shwrite_say_begin(work);
    shwrite_say_str(work, old_name);
    shwrite_say_put(work, " and ");
    shwrite_say_str(work, new_name);
    shwrite_say_put(work, ": two names without a rename");
    shwrite_say_end(work);
    work->said->exit_code = 1;
    work->answer = SHWRITE_REFUSED;
    return false;
}

static bool split_whole(shwrite_work *work, patch_run *run) {
    core_str_t whole = run->flags.whole;
    if (whole.len < SHORTEST_PAIR) return refuse_one_name(work, run->flags.start_line);
    size_t half = (whole.len - 1u) / MIDPOINT_HALVES;
    core_str_t one = {whole.ptr, half};
    core_str_t two = {whole.ptr + half + 1u, whole.len - half - 1u};
    if (whole.ptr[half] != ' ') return refuse_one_name(work, run->flags.start_line);
    if (shwrite_begins(one, '"') || shwrite_begins(two, '"')) return refuse_quoted(work, run->flags.start_line);
    bool auto_letters = core_str_starts_with(one, core_str_from_cstr("a/")) && core_str_starts_with(two, core_str_from_cstr("b/"));
    bool letters = run->strip == -1 ? auto_letters : (run->strip == 1);
    run->flags.old_raw = strip_prefix(one, letters);
    run->flags.new_raw = strip_prefix(two, letters);
    if (!core_str_eq(run->flags.old_raw, run->flags.new_raw)) {
        return refuse_two_names(work, run->flags.old_raw, run->flags.new_raw);
    }
    return true;
}

static bool check_pair_names(shwrite_work *work, const shwrite_patch_flags *flags) {
    bool has_both = flags->has_from && flags->has_to;
    if (has_both && flags->old_raw.len != 0 && flags->new_raw.len != 0) return true;
    return refuse_line(work, flags->start_line, "the section at line ",
                       " of the patch needs two lines for a rename or copy, from and to, each with a path");
}

static bool check_name_pair(shwrite_work *work, patch_run *run) {
    shwrite_patch_flags *flags = &run->flags;
    if (flags->kind == KIND_RENAME || flags->kind == KIND_COPY) return check_pair_names(work, flags);
    if (!flags->has_names) return split_whole(work, run);
    if (flags->old_raw.len != 0 && flags->new_raw.len != 0 && !core_str_eq(flags->old_raw, flags->new_raw)) {
        return refuse_two_names(work, flags->old_raw, flags->new_raw);
    }
    return true;
}

static bool resolve_one_path(shwrite_work *work, core_str_t raw, core_str_t *out) {
    if (raw.len == 0) return true;
    if (!shwrite_path(work, raw, out)) return false;
    return out->len != 0 ? true : shwrite_other_quoted(work, raw, " is no path");
}

static bool resolve_section_paths(shwrite_work *work, patch_run *run) {
    shwrite_patch_flags *flags = &run->flags;
    if (!check_name_pair(work, run)) return false;
    if (!resolve_one_path(work, flags->old_raw, &flags->old_path)) return false;
    return resolve_one_path(work, flags->new_raw, &flags->new_path);
}

static bool refuse_if_exists(shwrite_work *work, core_str_t path) {
    treerows_entry entry = {0};
    if (path.len == 0) return true;
    if (shwrite_look(work, path, &entry) == SHWRITE_LOOK_NONE) return true;
    return shwrite_refuse_path(work, path, ": is there already");
}

static bool check_section_targets(shwrite_work *work, patch_run *run) {
    shwrite_patch_flags *flags = &run->flags;
    if ((flags->kind == KIND_RENAME || flags->kind == KIND_COPY) && !refuse_if_exists(work, flags->new_path)) {
        return false;
    }
    if (flags->kind == KIND_NEW || flags->old_path.len == 0) {
        flags->old_path = (core_str_t){NULL, 0};
        if (!refuse_if_exists(work, flags->new_path)) return false;
    }
    if (flags->kind == KIND_GONE) flags->new_path = (core_str_t){NULL, 0};
    if (flags->old_path.len == 0 && flags->new_path.len == 0) {
        return refuse_line(work, flags->start_line, "the section at line ",
                           " of the patch names no file; write its path in the lines --- and +++");
    }
    return true;
}

static bool prepare_section(shwrite_work *work, patch_run *run) {
    shwrite_patch_flags *flags = &run->flags;
    treerows_entry entry = {0};
    if (!resolve_section_paths(work, run) || !check_section_targets(work, run)) return false;
    run->old_row = NULL;
    run->state.content = (core_str_t){NULL, 0};
    if (flags->old_path.len != 0) {
        if (shwrite_look(work, flags->old_path, &entry) != SHWRITE_LOOK_FILE) {
            return shwrite_refuse_path(work, flags->old_path, ": no such file");
        }
        run->old_row = entry.row;
        if (!shwrite_read_bytes(work, flags->old_path, entry.row, &run->state.content)) return false;
    }
    run->state.path = flags->new_path.len != 0 ? flags->new_path : flags->old_path;
    run->out_start = core_buf_len(&work->list->made);
    flags->started = true;
    return true;
}

static treerows_mode commit_mode(const patch_run *run) {
    if (run->flags.has_mode) return run->flags.mode;
    return run->old_row != NULL ? run->old_row->mode : TREEROWS_PLAIN;
}

static bool commit_section(shwrite_work *work, patch_run *run) {
    shwrite_patch_flags *flags = &run->flags;
    if (!shwrite_hunk_finish(work, &run->state)) return false;
    core_str_t result = shwrite_made_from(work->list, run->out_start);
    if (flags->new_path.len == 0) {
        if (result.len != 0) return shwrite_refuse_path(work, flags->old_path, ": is not empty behind the patch");
        return shwrite_add(work, SHWRITE_GONE, flags->old_path) != NULL;
    }
    if (flags->old_path.len != 0 && flags->kind != KIND_COPY && !core_str_eq(flags->old_path, flags->new_path)) {
        if (shwrite_add(work, SHWRITE_GONE, flags->old_path) == NULL) return false;
    }
    shwrite_change *change = shwrite_add(work, SHWRITE_FILE, flags->new_path);
    if (change == NULL) return false;
    change->content = result;
    change->mode = commit_mode(run);
    return true;
}

static bool finish_section(shwrite_work *work, patch_run *run) {
    shwrite_patch_flags *flags = &run->flags;
    if (!flags->started) {
        if (flags->has_names || (flags->kind == KIND_NONE && !flags->has_mode)) {
            return refuse_line(work, flags->start_line, "the section at line ", " of the patch has no hunk");
        }
        if (!prepare_section(work, run)) return false;
    }
    if (!commit_section(work, run)) return false;
    run->files++;
    run->hunks += run->state.hunks;
    run->moved += run->state.moved;
    return true;
}

static bool handle_hunk(shwrite_work *work, patch_run *run) {
    shwrite_hunk hunk = {0};
    size_t scan = run->pos;
    shwrite_line line = {0};
    bool matched = false;
    if (!shwrite_line_next(run->input, &scan, &line)) return refuse_lost(work, run->line_num);
    if (!shwrite_hunk_head(strip_nl(line.text), run->line_num, &hunk, &matched)) {
        return refuse_line(work, run->line_num, "line ", " of the patch is no hunk head; write @@ -LINE,COUNT +LINE,COUNT @@");
    }
    if (!run->flags.has_names) return refuse_lost(work, run->line_num);
    if (!shwrite_hunk_body(work, run->input, &scan, &hunk)) return false;
    if (!run->flags.started && !prepare_section(work, run)) return false;
    if (!shwrite_hunk_apply(work, run->input, &run->state, &hunk)) return false;
    run->line_num += shwrite_count_lines(shwrite_behind(run->input, run->pos), scan - run->pos) - 1u;
    run->pos = scan;
    return true;
}

static bool is_binary_line(core_str_t stripped) {
    return core_str_starts_with(stripped, core_str_from_cstr(binary_files)) ||
           core_str_starts_with(stripped, core_str_from_cstr("GIT binary patch"));
}

static bool is_binary_pair(core_str_t line) {
    core_str_t end = core_str_from_cstr(" differ");
    if (!core_str_starts_with(line, core_str_from_cstr(binary_files))) return false;
    core_str_t rest = shwrite_behind(line, sizeof binary_files - 1u);
    if (rest.len < end.len) return false;
    if (core_str_find(rest, core_str_from_cstr(" and ")) == CORE_NPOS) return false;
    return core_str_eq(shwrite_behind(rest, rest.len - end.len), end);
}

static bool is_one_side(core_str_t line) {
    if (!core_str_starts_with(line, core_str_from_cstr(only_in))) return false;
    return core_str_find(shwrite_behind(line, sizeof only_in - 1u), core_str_from_cstr(": ")) != CORE_NPOS;
}

static bool step_meta_or_skip(shwrite_work *work, patch_run *run, core_str_t stripped, size_t scan) {
    if (stripped.len != 0 && strchr("+- \\", stripped.ptr[0]) != NULL) return refuse_lost(work, run->line_num);
    const meta_rule *rule = find_meta(stripped);
    if (rule != NULL && !take_meta(work, run, rule, stripped)) return false;
    run->pos = scan;
    run->line_num++;
    return true;
}

static bool step_section(shwrite_work *work, patch_run *run) {
    size_t scan = run->pos;
    shwrite_line line = {0};
    if (!shwrite_line_next(run->input, &scan, &line)) return refuse_lost(work, run->line_num);
    core_str_t stripped = strip_nl(line.text);
    if (shwrite_is(stripped, "-- ")) {
        if (!check_signature(work, run, scan)) return false;
        run->pos = scan;
        run->line_num++;
        return false;
    }
    if (is_binary_line(stripped)) return refuse_binary(work, run->line_num);
    if (is_one_side(stripped)) return refuse_one_side(work, run->line_num);
    if (names_at(run->input, run->pos)) return read_names(work, run);
    if (core_str_starts_with(stripped, core_str_from_cstr("@@"))) return handle_hunk(work, run);
    return step_meta_or_skip(work, run, stripped, scan);
}

static bool take_git_header(shwrite_work *work, patch_run *run) {
    if (!core_str_starts_with(shwrite_behind(run->input, run->pos), core_str_from_cstr(git_header))) return true;
    shwrite_line line = {0};
    if (!shwrite_line_next(run->input, &run->pos, &line)) return refuse_lost(work, run->line_num);
    core_str_t whole = shwrite_behind(strip_nl(line.text), sizeof git_header - 1u);
    if (shwrite_begins(whole, '"')) return refuse_quoted(work, run->line_num);
    run->flags.whole = whole;
    run->line_num++;
    return true;
}

static bool read_section(shwrite_work *work, patch_run *run) {
    memset(&run->flags, 0, sizeof run->flags);
    memset(&run->state, 0, sizeof run->state);
    run->flags.start_line = run->line_num;
    run->flags.mode = TREEROWS_PLAIN;
    if (!take_git_header(work, run)) return false;
    while (run->pos < run->input.len) {
        if (core_str_starts_with(shwrite_behind(run->input, run->pos), core_str_from_cstr(git_header))) break;
        if (run->flags.has_names && names_at(run->input, run->pos)) break;
        if (!step_section(work, run)) {
            if (work->answer != SHWRITE_DONE) return false;
            break;
        }
    }
    return finish_section(work, run);
}

static bool say_done(shwrite_work *work, const patch_run *run) {
    shwrite_say_begin(work);
    shwrite_say_num(work, run->files);
    shwrite_say_put(work, run->files == 1 ? " file, " : " files, ");
    shwrite_say_num(work, run->hunks);
    shwrite_say_put(work, run->hunks == 1 ? " hunk" : " hunks");
    if (run->moved != 0) {
        shwrite_say_put(work, ", ");
        shwrite_say_num(work, run->moved);
        shwrite_say_put(work, " moved");
    }
    shwrite_say_end(work);
    return true;
}

static bool step_front(shwrite_work *work, patch_run *run) {
    shwrite_line line = {0};
    if (!shwrite_line_next(run->input, &run->pos, &line)) return refuse_lost(work, run->line_num);
    core_str_t stripped = strip_nl(line.text);
    if (core_str_starts_with(stripped, core_str_from_cstr("@@ -"))) return refuse_lost(work, run->line_num);
    if (is_binary_pair(stripped)) return refuse_binary(work, run->line_num);
    if (is_one_side(stripped)) return refuse_one_side(work, run->line_num);
    run->line_num++;
    return true;
}

bool shwrite_run_patch(shwrite_work *work) {
    patch_run run = {.input = work->call->input, .line_num = 1};
    if (!parse_options(work, &run.strip)) return false;
    if (run.input.len > SHWRITE_PATCH) return shwrite_refuse(work, "patch is larger than 1 MiB");
    while (run.pos < run.input.len) {
        bool taken = section_begins(run.input, run.pos) ? read_section(work, &run) : step_front(work, &run);
        if (!taken) return false;
    }
    return run.files == 0 ? shwrite_refuse(work, "the input names no file") : say_done(work, &run);
}
