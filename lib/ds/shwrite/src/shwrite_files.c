#include <string.h>

#include "lib/ds/shwrite/src/shwrite_internal.h"

typedef struct file_opts {
    bool recursive;
    bool force;
    bool append;
    bool parents;
    size_t count;
} file_opts;

typedef struct transfer_ask {
    bool moving;
    bool recursive;
    bool into;
    core_str_t to_path;
} transfer_ask;

static bool take_flag_word(shwrite_work *work, const char *allowed, core_str_t word, file_opts *opts) {
    for (size_t pos = 1; pos < word.len; pos++) {
        char flag = word.ptr[pos];
        if (strchr(allowed, flag) == NULL) return shwrite_other(work);
        if (flag == 'r' || flag == 'R') opts->recursive = true;
        if (flag == 'f') opts->force = true;
        if (flag == 'a') opts->append = true;
        if (flag == 'p') opts->parents = true;
    }
    return true;
}

static bool parse_flags(shwrite_work *work, const char *allowed, file_opts *opts) {
    bool ended = false;
    for (size_t index = 1; index < work->call->count; index++) {
        core_str_t word = work->call->words[index];
        if (!ended && shwrite_is(word, "--")) {
            ended = true;
            continue;
        }
        if (!ended && shwrite_is_option(word)) {
            if (!take_flag_word(work, allowed, word, opts)) return false;
            continue;
        }
        opts->count++;
    }
    return true;
}

static core_str_t operand_at(const shwrite_call *call, size_t target) {
    bool ended = false;
    size_t seen = 0;
    for (size_t index = 1; index < call->count; index++) {
        core_str_t word = call->words[index];
        if (!ended && shwrite_is(word, "--")) {
            ended = true;
            continue;
        }
        if (!ended && shwrite_is_option(word)) continue;
        if (seen == target) return word;
        seen++;
    }
    return (core_str_t){"", 0};
}

static bool add_tree_bytes(shwrite_work *work, core_str_t path, const treerows_row *row, core_str_t content) {
    shwrite_change *change = shwrite_add(work, SHWRITE_FILE, path);
    if (change == NULL) return false;
    change->mode = row != NULL ? row->mode : TREEROWS_PLAIN;
    change->content = content;
    return true;
}

static bool append_tee(shwrite_work *work, core_str_t path, const treerows_row *row) {
    core_str_t old = {0};
    if (!shwrite_read_bytes(work, path, row, &old)) return false;
    size_t start = core_buf_len(&work->list->made);
    core_buf_put_str(&work->list->made, old);
    core_buf_put_str(&work->list->made, work->call->input);
    if (core_buf_overflow(&work->list->made)) return shwrite_refuse(work, "more than 16 MiB");
    return add_tree_bytes(work, path, row, shwrite_made_from(work->list, start));
}

static bool tee_one(shwrite_work *work, core_str_t word, bool append) {
    core_str_t path = {0};
    treerows_entry entry = {0};
    if (!shwrite_path(work, word, &path)) return false;
    if (path.len == 0) return shwrite_other(work);
    uint8_t found = shwrite_look(work, path, &entry);
    if (found == SHWRITE_LOOK_FOLDER) return shwrite_refuse_path(work, path, " is a folder");
    if (found == SHWRITE_LOOK_LINK || found == SHWRITE_LOOK_REPO) return shwrite_other(work);
    if (!append || found != SHWRITE_LOOK_FILE) return add_tree_bytes(work, path, entry.row, work->call->input);
    return append_tee(work, path, entry.row);
}

bool shwrite_run_tee(shwrite_work *work) {
    file_opts opts = {0};
    if (!parse_flags(work, "a", &opts)) return false;
    work->list->passes_on = true;
    for (size_t index = 0; index < opts.count; index++) {
        if (!tee_one(work, operand_at(work->call, index), opts.append)) return false;
    }
    return true;
}

static bool remove_folder(shwrite_work *work, core_str_t path) {
    shwrite_walk_begin(work, path);
    while (shwrite_walk_next(work)) {
        shwrite_walk *walk = &work->list->walk;
        if (walk->row->mode == TREEROWS_REPOSITORY) return shwrite_other(work);
        core_str_t item = {walk->path, walk->length};
        if (shwrite_add(work, SHWRITE_GONE, item) == NULL) return false;
    }
    return work->answer == SHWRITE_DONE;
}

static bool remove_one(shwrite_work *work, core_str_t word, const file_opts *opts) {
    core_str_t path = {0};
    treerows_entry entry = {0};
    if (!shwrite_path(work, word, &path)) return false;
    if (path.len == 0) return shwrite_other(work);
    int found = shwrite_look(work, path, &entry);
    if (found == SHWRITE_LOOK_NONE) return opts->force ? true : shwrite_refuse_path(work, path, ": no such file");
    if (found == SHWRITE_LOOK_REPO) return shwrite_other(work);
    if (found == SHWRITE_LOOK_FOLDER) {
        return opts->recursive ? remove_folder(work, path) : shwrite_refuse_path(work, path, ": is a folder, use -r");
    }
    return shwrite_add(work, SHWRITE_GONE, path) != NULL;
}

bool shwrite_run_remove(shwrite_work *work) {
    file_opts opts = {0};
    if (!parse_flags(work, "rRf", &opts)) return false;
    if (opts.count == 0) return shwrite_other(work);
    for (size_t index = 0; index < opts.count; index++) {
        if (!remove_one(work, operand_at(work->call, index), &opts)) return false;
    }
    return true;
}

static bool is_inside(core_str_t parent, core_str_t target) {
    if (core_str_eq(parent, target)) return true;
    return core_str_starts_with(target, parent) && target.len > parent.len && target.ptr[parent.len] == '/';
}

static bool put_transferred(shwrite_work *work, core_str_t dest, const treerows_row *src_row, bool moving) {
    treerows_entry dst_entry = {0};
    int dst_found = shwrite_look(work, dest, &dst_entry);
    if (dst_found == SHWRITE_LOOK_FOLDER) return shwrite_refuse_path(work, dest, " is a folder");
    if (dst_found == SHWRITE_LOOK_LINK || dst_found == SHWRITE_LOOK_REPO) return shwrite_other(work);
    core_str_t bytes = {0};
    if (!shwrite_read_bytes(work, dest, src_row, &bytes)) return false;
    shwrite_change *change = shwrite_add(work, SHWRITE_FILE, dest);
    if (change == NULL) return false;
    change->content = bytes;
    change->mode = (!moving && dst_found == SHWRITE_LOOK_FILE) ? dst_entry.row->mode : src_row->mode;
    return true;
}

static bool transfer_folder(shwrite_work *work, core_str_t src, core_str_t dst, bool moving) {
    shwrite_walk_begin(work, src);
    while (shwrite_walk_next(work)) {
        shwrite_walk *walk = &work->list->walk;
        if (walk->row->mode == TREEROWS_REPOSITORY) return shwrite_other(work);
        core_str_t item = {walk->path, walk->length};
        core_str_t rel = shwrite_behind(item, src.len + 1u);
        core_str_t dest = {0};
        if (!shwrite_join(dst, rel, work->list->room + TREEROWS_PATH_ROOM, &dest)) return shwrite_other(work);
        if (moving && shwrite_add(work, SHWRITE_GONE, item) == NULL) return false;
        if (!put_transferred(work, dest, walk->row, moving)) return false;
    }
    return work->answer == SHWRITE_DONE;
}

static bool transfer_one_folder(shwrite_work *work, core_str_t src, core_str_t dst, const transfer_ask *ask) {
    if (!ask->moving && !ask->recursive) return shwrite_refuse_path(work, src, ": is a folder, use -r");
    if (is_inside(src, dst)) return shwrite_refuse_path(work, src, ": cannot go into itself");
    treerows_entry dst_entry = {0};
    int dst_found = shwrite_look(work, dst, &dst_entry);
    if (dst_found == SHWRITE_LOOK_FILE) return shwrite_refuse_path(work, dst, ": is a file");
    if (dst_found == SHWRITE_LOOK_LINK || dst_found == SHWRITE_LOOK_REPO) return shwrite_other(work);
    if (ask->moving && dst_found == SHWRITE_LOOK_FOLDER) return shwrite_refuse_path(work, dst, ": is a folder with files");
    return transfer_folder(work, src, dst, ask->moving);
}

static bool transfer_entry(shwrite_work *work, core_str_t src, core_str_t dst, const transfer_ask *ask) {
    treerows_entry src_entry = {0};
    int src_found = shwrite_look(work, src, &src_entry);
    if (src_found == SHWRITE_LOOK_NONE) return shwrite_refuse_path(work, src, ": no such file");
    if (src_found == SHWRITE_LOOK_REPO) return shwrite_other(work);
    if (src_found == SHWRITE_LOOK_LINK && !ask->moving) return shwrite_other(work);
    if (core_str_eq(src, dst)) return shwrite_refuse_path(work, src, ": is the same file");
    if (src_found == SHWRITE_LOOK_FOLDER) return transfer_one_folder(work, src, dst, ask);
    if (ask->moving && shwrite_add(work, SHWRITE_GONE, src) == NULL) return false;
    return put_transferred(work, dst, src_entry.row, ask->moving);
}

static bool transfer_pair(shwrite_work *work, core_str_t src_word, const transfer_ask *ask) {
    core_str_t src = {0};
    core_str_t dst = ask->to_path;
    if (!shwrite_path(work, src_word, &src)) return false;
    if (src.len == 0) return shwrite_other(work);
    if (ask->into && !shwrite_join(ask->to_path, shwrite_base(src), work->list->room, &dst)) return shwrite_other(work);
    return transfer_entry(work, src, dst, ask);
}

enum { SOURCE_AND_TARGET = 2, MODE_AND_FILE = 2 };

static bool check_transfer_target(shwrite_work *work, core_str_t to_word, size_t count, transfer_ask *ask) {
    treerows_entry to_entry = {0};
    if (!shwrite_path(work, to_word, &ask->to_path)) return false;
    int to_found = shwrite_look(work, ask->to_path, &to_entry);
    if (to_found == SHWRITE_LOOK_LINK || to_found == SHWRITE_LOOK_REPO) return shwrite_other(work);
    ask->into = to_found == SHWRITE_LOOK_FOLDER || shwrite_ends_slash(to_word) || count > SOURCE_AND_TARGET;
    if (ask->into && to_found == SHWRITE_LOOK_NONE) return shwrite_refuse_path(work, to_word, ": no such folder");
    if (ask->into && to_found == SHWRITE_LOOK_FILE) return shwrite_refuse_path(work, ask->to_path, ": is a file");
    return true;
}

static bool run_transfer(shwrite_work *work, const file_opts *opts, bool moving) {
    if (opts->count < SOURCE_AND_TARGET) return shwrite_other(work);
    core_str_t to_word = operand_at(work->call, opts->count - 1u);
    transfer_ask ask = {.moving = moving, .recursive = opts->recursive};
    if (!check_transfer_target(work, to_word, opts->count, &ask)) return false;
    for (size_t index = 0; index + 1u < opts->count; index++) {
        if (!transfer_pair(work, operand_at(work->call, index), &ask)) return false;
    }
    return true;
}

bool shwrite_run_move(shwrite_work *work) {
    file_opts opts = {0};
    if (!parse_flags(work, "f", &opts)) return false;
    return run_transfer(work, &opts, true);
}

bool shwrite_run_copy(shwrite_work *work) {
    file_opts opts = {0};
    if (!parse_flags(work, "rRf", &opts)) return false;
    return run_transfer(work, &opts, false);
}

static bool mkdir_one(shwrite_work *work, core_str_t word) {
    core_str_t path = {0};
    treerows_entry entry = {0};
    if (!shwrite_path(work, word, &path)) return false;
    int found = shwrite_look(work, path, &entry);
    if (found == SHWRITE_LOOK_FOLDER) return true;
    if (found == SHWRITE_LOOK_FILE) return shwrite_refuse_path(work, path, ": is a file");
    if (found == SHWRITE_LOOK_LINK || found == SHWRITE_LOOK_REPO) return shwrite_other(work);
    return shwrite_add(work, SHWRITE_FOLDER, path) != NULL;
}

bool shwrite_run_mkdir(shwrite_work *work) {
    file_opts opts = {0};
    if (!parse_flags(work, "p", &opts)) return false;
    if (!opts.parents || opts.count == 0) return shwrite_other(work);
    for (size_t index = 0; index < opts.count; index++) {
        if (!mkdir_one(work, operand_at(work->call, index))) return false;
    }
    return true;
}

static bool touch_one(shwrite_work *work, core_str_t word) {
    core_str_t path = {0};
    treerows_entry entry = {0};
    if (!shwrite_path(work, word, &path)) return false;
    if (path.len == 0) return shwrite_other(work);
    int found = shwrite_look(work, path, &entry);
    if (found == SHWRITE_LOOK_FILE || found == SHWRITE_LOOK_FOLDER) return true;
    if (found == SHWRITE_LOOK_LINK || found == SHWRITE_LOOK_REPO) return shwrite_other(work);
    return shwrite_add(work, SHWRITE_FILE, path) != NULL;
}

bool shwrite_run_touch(shwrite_work *work) {
    file_opts opts = {0};
    if (!parse_flags(work, "", &opts)) return false;
    if (opts.count == 0) return shwrite_other(work);
    for (size_t index = 0; index < opts.count; index++) {
        if (!touch_one(work, operand_at(work->call, index))) return false;
    }
    return true;
}

static bool chmod_apply(shwrite_work *work, core_str_t path, const treerows_row *row) {
    if (row->mode == TREEROWS_EXECUTABLE) return true;
    core_str_t bytes = {0};
    if (!shwrite_read_bytes(work, path, row, &bytes)) return false;
    shwrite_change *change = shwrite_add(work, SHWRITE_FILE, path);
    if (change == NULL) return false;
    change->mode = TREEROWS_EXECUTABLE;
    change->content = bytes;
    return true;
}

static bool chmod_one(shwrite_work *work, core_str_t word) {
    core_str_t path = {0};
    treerows_entry entry = {0};
    if (!shwrite_path(work, word, &path)) return false;
    if (path.len == 0) return shwrite_other(work);
    uint8_t found = shwrite_look(work, path, &entry);
    if (found == SHWRITE_LOOK_NONE) return shwrite_refuse_path(work, path, ": no such file");
    if (found == SHWRITE_LOOK_FOLDER) return true;
    if (found == SHWRITE_LOOK_LINK || found == SHWRITE_LOOK_REPO) return shwrite_other(work);
    return chmod_apply(work, path, entry.row);
}

bool shwrite_run_chmod(shwrite_work *work) {
    file_opts opts = {0};
    if (!parse_flags(work, "", &opts)) return false;
    if (opts.count < MODE_AND_FILE || !shwrite_is(operand_at(work->call, 0), "+x")) return shwrite_other(work);
    for (size_t index = 1; index < opts.count; index++) {
        if (!chmod_one(work, operand_at(work->call, index))) return false;
    }
    return true;
}
