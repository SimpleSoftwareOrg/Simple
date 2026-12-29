#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/ds/writeright/src/writeright_internal.h"
#include "lib/ds/writeright/tests/writeright_kit.h"
#include "lib/ds/writeright/writeright.h"

enum { PARTS = 5, PATH_ROOM = 64, FOLDERS = 2, OPENED = 2, TASKS = 3 };

typedef struct fuzz_bytes {
    const uint8_t *data;
    size_t size;
} fuzz_bytes;

static const char *const words[] = {"lib", "ab", "abc", "base", "mod", "catalog", "a.md", ".", "..", "", "*"};
static char g_rooms[1 + FOLDERS + OPENED][PATH_ROOM];
static writeright_table g_table;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t take(fuzz_bytes *bytes, uint32_t limit) {
    if (bytes->size == 0) return 0;
    bytes->size--;
    return *bytes->data++ % limit;
}

static core_str_t path_of(fuzz_bytes *bytes, char *room) {
    core_buf_t path;
    uint32_t parts = 1 + take(bytes, PARTS);
    (void)core_buf_init(&path, room, PATH_ROOM);
    for (uint32_t index = 0; index < parts; index++) {
        if (index != 0) core_buf_put_char(&path, '/');
        core_buf_put_str(&path, core_str_from_cstr(words[take(bytes, sizeof words / sizeof words[0])]));
    }
    require(!core_buf_overflow(&path));
    return core_buf_str(&path);
}

static bool below(core_str_t folder, core_str_t path) {
    size_t at = 0;
    for (size_t index = 0; index < folder.len; index++) {
        if (folder.ptr[index] == '*') {
            while (at < path.len && path.ptr[at] != '/') at++;
        } else if (at >= path.len || path.ptr[at++] != folder.ptr[index]) {
            return false;
        }
    }
    return at == path.len || path.ptr[at] == '/';
}

static size_t slashes(core_str_t path) {
    size_t count = 0;
    for (size_t index = 0; index < path.len; index++) count += path.ptr[index] == '/' ? 1u : 0u;
    return count;
}

static bool has(core_str_t text, const char *piece) {
    return core_str_find(text, core_str_from_cstr(piece)) != CORE_NPOS;
}

static bool real(core_str_t path) {
    char room[PATH_ROOM + 2];
    core_buf_t framed;
    core_str_t text;
    (void)core_buf_init(&framed, room, sizeof room);
    core_buf_put_char(&framed, '/');
    core_buf_put_str(&framed, path);
    core_buf_put_char(&framed, '/');
    text = core_buf_str(&framed);
    return !has(text, "//") && !has(text, "/./") && !has(text, "/../") && !has(text, "*");
}

static bool above(core_str_t path) {
    if (core_str_eq(path, core_str_from_cstr("lib")) || core_str_eq(path, core_str_from_cstr("lib/mod"))) return true;
    return below(core_str_from_cstr("lib/mod"), path) && slashes(path) == 2 && !has(path, ".");
}

static bool in_task(const writeright_task *task, core_str_t path) {
    for (uint32_t index = 0; index < task->folder_count; index++) {
        if (real(task->folders[index]) && below(task->folders[index], path)) return true;
    }
    return false;
}

static bool held(const writeright_task *task, core_str_t row, core_str_t path) {
    for (uint32_t index = 0; index < task->opened_count; index++) {
        core_str_t folder = task->opened[index].folder;
        if (!has(folder, "*") && below(folder, path) && slashes(folder) == slashes(row)) return task->opened[index].task == task->number;
    }
    return false;
}

static bool allowed(const writeright_task *task, core_str_t path) {
    const writeright_table *table = writeright_kit_table();
    if (!real(path) || above(path) || !in_task(task, path)) return false;
    for (uint32_t index = 0; index < table->count; index++) {
        if (below(table->rows[index].folder, path) && !held(task, table->rows[index].folder, path)) return false;
    }
    return true;
}

static void check_text(core_str_t text) {
    uint32_t line = writeright_read(text, &g_table);
    require(g_table.count <= WRITERIGHT_ROWS && (line == 0) == (g_table.count != 0));
    for (uint32_t index = 0; index < g_table.count; index++) require(writeright_good(g_table.rows[index].folder, true));
}

static void check_path(fuzz_bytes bytes) {
    core_str_t folders[FOLDERS];
    writeright_open opened[OPENED];
    writeright_task task = {.folders = folders, .opened = opened, .folder_count = FOLDERS, .opened_count = OPENED};
    core_str_t path = path_of(&bytes, g_rooms[0]);
    writeright_answer answer;
    task.number = 1 + take(&bytes, TASKS);
    for (uint32_t index = 0; index < FOLDERS; index++) folders[index] = path_of(&bytes, g_rooms[1 + index]);
    for (uint32_t index = 0; index < OPENED; index++) {
        opened[index].task = 1 + take(&bytes, TASKS);
        opened[index].folder = path_of(&bytes, g_rooms[1 + FOLDERS + index]);
    }
    answer = writeright_may(writeright_kit_table(), &task, path);
    require((answer.verdict == WRITERIGHT_YES) == allowed(&task, path));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size == 0) return 0;
    if (data[0] % 2 == 0) {
        check_text((core_str_t){(const char *)data + 1, size - 1});
    } else {
        check_path((fuzz_bytes){data + 1, size - 1});
    }
    return 0;
}
