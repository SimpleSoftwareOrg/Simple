#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/ds/writeright/src/writeright_internal.h"
#include "lib/ds/writeright/writeright.h"

static writeright_verdict opened(const writeright_task *task, core_str_t folder) {
    for (uint32_t index = 0; index < task->opened_count; index++) {
        uint64_t holder = task->opened[index].task;
        if (!core_str_eq(task->opened[index].folder, folder)) continue;
        return holder != 0 && holder == task->number ? WRITERIGHT_YES : WRITERIGHT_TAKEN;
    }
    return WRITERIGHT_CLOSED;
}

static bool yours(const writeright_task *task, core_str_t path) {
    for (uint32_t index = 0; index < task->folder_count; index++) {
        core_str_t folder = task->folders[index];
        if (writeright_good(folder, false) && writeright_covers(folder, path) != 0) return true;
    }
    return false;
}

static writeright_answer by_row(const writeright_row *row, const writeright_task *task, core_str_t path) {
    size_t length = writeright_covers(row->folder, path);
    if (length != 0) {
        core_str_t folder = {path.ptr, length};
        return (writeright_answer){folder, opened(task, folder), row->kind};
    }
    if (writeright_covers(path, row->folder) != 0) return (writeright_answer){path, WRITERIGHT_HOLDS, row->kind};
    return (writeright_answer){.verdict = WRITERIGHT_YES};
}

writeright_answer writeright_may(const writeright_table *table, const writeright_task *task, core_str_t path) {
    if (table->count == 0 || table->count > WRITERIGHT_ROWS) return (writeright_answer){.verdict = WRITERIGHT_NO_TABLE};
    if (!writeright_good(path, false)) return (writeright_answer){.verdict = WRITERIGHT_BAD_PATH};
    for (uint32_t index = 0; index < table->count; index++) {
        writeright_answer answer = by_row(&table->rows[index], task, path);
        if (answer.verdict != WRITERIGHT_YES) return answer;
    }
    return (writeright_answer){.verdict = yours(task, path) ? WRITERIGHT_YES : WRITERIGHT_NOT_YOURS};
}
