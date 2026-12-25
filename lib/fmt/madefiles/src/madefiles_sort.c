#include <stddef.h>
#include <string.h>

#include "lib/fmt/madefiles/src/madefiles_internal.h"

static bool covers(core_str_t row, core_str_t path) {
    return madefiles_is_folder(row) ? core_str_starts_with(path, row) : core_str_eq(row, path);
}

static const madefiles_row *row_of(const madefiles_table *table, core_str_t path) {
    const madefiles_row *best = NULL;
    if (!madefiles_path_ok(path)) return NULL;
    for (uint32_t index = 0; index < table->count; index++) {
        const madefiles_row *row = &table->rows[index];
        if (!covers(row->path, path)) continue;
        if (best == NULL || row->path.len > best->path.len) best = row;
    }
    return best;
}

static bool is_by_hand(const madefiles_row *row) {
    return core_str_eq(row->target, (core_str_t){"-", 1});
}

static void add_target(madefiles_answer *answer, core_str_t target) {
    for (uint32_t index = 0; index < answer->count; index++) {
        if (core_str_eq(answer->targets[index], target)) return;
    }
    answer->targets[answer->count] = target;
    answer->count++;
}

void madefiles_sort(const madefiles_table *table, const core_str_t *paths, uint32_t count, madefiles_answer *answer) {
    memset(answer, 0, sizeof *answer);
    for (uint32_t index = 0; index < count; index++) {
        const madefiles_row *row = row_of(table, paths[index]);
        if (row == NULL || is_by_hand(row)) {
            memset(answer, 0, sizeof *answer);
            answer->kind = MADEFILES_REAL;
            answer->real = paths[index];
            return;
        }
        add_target(answer, row->target);
    }
    if (count != 0) answer->kind = MADEFILES_ALL_MADE;
}
