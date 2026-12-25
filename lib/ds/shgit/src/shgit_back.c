#include "lib/ds/shgit/src/shgit_internal.h"

static treerows_mode mode_of(uint8_t raw) {
    if (raw == TREEROWS_PLAIN) return TREEROWS_PLAIN;
    if (raw == TREEROWS_EXECUTABLE) return TREEROWS_EXECUTABLE;
    if (raw == TREEROWS_LINK) return TREEROWS_LINK;
    if (raw == TREEROWS_REPOSITORY) return TREEROWS_REPOSITORY;
    return TREEROWS_GONE;
}

static void back_error(shgit_run *run, core_str_t path, const char *reason) {
    run->exit_code = 1;
    run->to_errors = true;
    shgit_put_word(run, shgit_verb_name(run));
    shgit_put_word(run, ": ");
    shgit_put(run, path);
    shgit_put_word(run, reason);
    run->stage = SHGIT_END;
}

static void copy_path(shgit_run *run, core_str_t path) {
    if (path.len > sizeof run->names[0]) {
        run->not_ours = true;
        return;
    }
    for (size_t index = 0; index < path.len; index++) run->names[0][index] = path.ptr[index];
}

static void put_new_error(shgit_run *run, core_str_t path, bool is_folder) {
    const char *reason = is_folder ? ": is new, the version does not have it. To delete it: rm -r "
                                   : ": is new, the version does not have it. To delete it: rm ";
    back_error(run, path, reason);
    shgit_put(run, path);
    shgit_put_word(run, "\n");
}

void shgit_back_check(shgit_run *run, core_str_t path) {
    treerows_entry entry = {0};
    if (path.len == 0) return;
    if (run->ask.base->find(run->ask.base->context, path, &entry)) return;
    copy_path(run, path);
    if (run->not_ours) return;
    path = (core_str_t){run->names[0], path.len};
    if (!run->call.work->find(run->call.work->context, path, &entry)) {
        back_error(run, path, ": no such file in the version\n");
        return;
    }
    put_new_error(run, path, entry.row == NULL);
}

static void put_parent_error(shgit_run *run, core_str_t path, core_str_t parent) {
    back_error(run, path, ": ");
    shgit_put(run, parent);
    shgit_put_word(run, " is a file now. First: rm ");
    shgit_put(run, parent);
    shgit_put_word(run, "\n");
}

static bool parent_is_file(shgit_run *run, core_str_t path) {
    treerows_entry entry = {0};
    for (size_t index = 0; index < path.len; index++) {
        core_str_t parent;
        if (path.ptr[index] != '/') continue;
        parent = (core_str_t){path.ptr, index};
        if (run->call.work->find(run->call.work->context, parent, &entry) && entry.row != NULL) {
            put_parent_error(run, path, parent);
            return true;
        }
    }
    return false;
}

static bool can_restore_file(const shgit_run *run, const shgit_file *file) {
    core_str_t bytes;
    if (file->before->mode == TREEROWS_REPOSITORY) return false;
    if (file->after != NULL && file->after->mode == TREEROWS_REPOSITORY) return false;
    return run->ask.base->bytes(run->ask.base->context, file->before, &bytes);
}

static void check_back_file(shgit_run *run, const shgit_file *file) {
    core_str_t path = {file->path, file->length};
    treerows_entry entry = {0};
    if (!can_restore_file(run, file)) {
        run->not_ours = true;
        return;
    }
    if (parent_is_file(run, path)) return;
    if (run->call.work->find(run->call.work->context, path, &entry) && entry.row == NULL) {
        back_error(run, path, ": is a folder now. First: rm -r ");
        shgit_put(run, path);
        shgit_put_word(run, "\n");
        return;
    }
    run->at++;
}

void shgit_back_count_step(shgit_run *run) {
    if (run->at >= run->call.memory->count) {
        run->stage = SHGIT_END;
        return;
    }
    check_back_file(run, shgit_file_at(run, run->at));
}

size_t shgit_change_count(const shgit_run *run) {
    if (run->ask.verb != SHGIT_BACK || !run->finished || run->not_ours || run->exit_code != 0) return 0;
    return run->call.memory->count;
}

bool shgit_change_at(const shgit_run *run, size_t index, shgit_change *change) {
    const shgit_file *file;
    if (index >= shgit_change_count(run)) return false;
    file = shgit_file_at(run, index);
    if (!run->ask.base->bytes(run->ask.base->context, file->before, &change->content)) return false;
    change->mode = mode_of(file->before->mode);
    change->path = (core_str_t){file->path, file->length};
    return true;
}
