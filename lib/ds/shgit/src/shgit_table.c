#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/ds/shgit/src/shgit_internal.h"

enum { GAP_HALVES = 2 };

static bool rows_differ(const treerows_row *before, const treerows_row *after) {
    if (before == NULL || after == NULL) return true;
    if (before->mode != after->mode) return true;
    return memcmp(before->content, after->content, TREEROWS_DIGEST_BYTES) != 0;
}

void shgit_too_many(shgit_run *run) {
    run->exit_code = 1;
    run->to_errors = true;
    shgit_put_word(run, shgit_verb_name(run));
    shgit_put_word(run, ": more than 4096 files differ; name a path\n");
    run->stage = SHGIT_END;
}

static void add_file(shgit_run *run, const treerows_row *before, const treerows_row *after, core_str_t path) {
    shgit_memory *memory = run->call.memory;
    shgit_file *file;
    if (memory->count == SHGIT_FILES) {
        shgit_too_many(run);
        return;
    }
    file = &memory->files[memory->count];
    *file = (shgit_file){.before = before, .after = after};
    if (!core_narrow_u8(path.len, &file->length)) {
        shgit_too_many(run);
        return;
    }
    memcpy(file->path, path.ptr, path.len);
    memory->order[memory->count] = memory->count;
    memory->count++;
}

void shgit_table_work_step(shgit_run *run) {
    core_str_t path;
    treerows_entry entry = {0};
    const treerows_row *before = NULL;
    if (!shgit_walk_next(run, run->call.work)) {
        memset(&run->walk, 0, sizeof run->walk);
        run->stage = SHGIT_WALK_BASE;
        return;
    }
    path = (core_str_t){run->walk.path, run->walk.length};
    if (!shgit_wanted(run, path)) return;
    if (run->ask.base->find(run->ask.base->context, path, &entry)) before = entry.row;
    if (rows_differ(before, run->walk.row)) add_file(run, before, run->walk.row, path);
}

void shgit_table_base_step(shgit_run *run) {
    core_str_t path;
    treerows_entry entry = {0};
    const treerows_row *after = NULL;
    if (!shgit_walk_next(run, run->ask.base)) {
        run->stage = SHGIT_SORT;
        return;
    }
    path = (core_str_t){run->walk.path, run->walk.length};
    if (!shgit_wanted(run, path)) return;
    if (run->call.work->find(run->call.work->context, path, &entry)) after = entry.row;
    if (run->ask.verb == SHGIT_BACK) {
        if (rows_differ(run->walk.row, after)) add_file(run, run->walk.row, after, path);
        return;
    }
    if (after == NULL) add_file(run, run->walk.row, NULL, path);
}

static bool in_front(const shgit_memory *memory, uint32_t left_index, uint32_t right_index) {
    const shgit_file *left = &memory->files[left_index];
    const shgit_file *right = &memory->files[right_index];
    size_t shared = left->length < right->length ? left->length : right->length;
    int order = shared == 0 ? 0 : memcmp(left->path, right->path, shared);
    return order < 0 || (order == 0 && left->length < right->length);
}

static void settle(shgit_memory *memory, uint32_t pos, uint32_t gap) {
    uint32_t moved = memory->order[pos];
    while (pos >= gap && in_front(memory, moved, memory->order[pos - gap])) {
        memory->order[pos] = memory->order[pos - gap];
        pos -= gap;
    }
    memory->order[pos] = moved;
}

void shgit_sort(shgit_memory *memory) {
    for (uint32_t gap = memory->count / GAP_HALVES; gap > 0; gap /= GAP_HALVES) {
        for (uint32_t pos = gap; pos < memory->count; pos++) settle(memory, pos, gap);
    }
}

const shgit_file *shgit_file_at(const shgit_run *run, size_t index) {
    return &run->call.memory->files[run->call.memory->order[index]];
}

char shgit_status_letter(const shgit_file *file) {
    if (file->before == NULL) return 'A';
    if (file->after == NULL) return 'D';
    if ((file->before->mode == TREEROWS_LINK) != (file->after->mode == TREEROWS_LINK)) return 'T';
    return 'M';
}
