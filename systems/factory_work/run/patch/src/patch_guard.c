#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/ds/guardfiles/guardfiles.h"
#include "systems/factory_work/run/patch/patch.h"

enum { GUARD_FIELDS_BEFORE_PATH = 3 };

const char patch_guard_list_path[] = "tools/guard/files.tsv";

static const char *const guard_words[] = {[PATCH_GUARD_NOBODY] = "", [PATCH_GUARD_READERS] = "readers ", [PATCH_GUARD_OWNER] = "owner "};

static bool next_row(core_str_t *rest, core_str_t *row) {
    const char *end = rest->len == 0u ? NULL : memchr(rest->ptr, '\n', rest->len);
    if (end == NULL) return false;
    *row = (core_str_t){.ptr = rest->ptr, .len = (size_t)(end - rest->ptr)};
    rest->ptr = end + 1;
    rest->len -= row->len + 1u;
    return true;
}

static core_str_t path_of(core_str_t row) {
    for (uint32_t field = 0; field < GUARD_FIELDS_BEFORE_PATH; field++) {
        const char *end = row.len == 0u ? NULL : memchr(row.ptr, ' ', row.len);
        size_t gone = end == NULL ? row.len : (size_t)(end - row.ptr) + 1u;
        row = (core_str_t){.ptr = row.ptr + gone, .len = row.len - gone};
    }
    return row;
}

static uint32_t read_rows(const patch_guard_ask *ask, const guardfiles_file *list, guardfiles_change *changes) {
    core_str_t rest = {.ptr = ask->rows, .len = ask->rows_len};
    core_str_t row;
    uint32_t count = 0;
    while (count < PATCH_FILES_MAX && next_row(&rest, &row)) {
        guardfiles_change *change = &changes[count];
        guardfiles_file same = {.bytes = "", .there = true};
        change->path = path_of(row);
        if (core_str_eq(change->path, core_str_from_cstr(patch_guard_list_path))) same = *list;
        change->before = row.ptr[0] == 'A' ? (guardfiles_file){.there = false} : same;
        change->after = row.ptr[0] == 'D' ? (guardfiles_file){.there = false} : same;
        count++;
    }
    return count;
}

static patch_guard_who who_agrees(guardfiles_answer answer) {
    guardfiles_ask asks = guardfiles_asks(answer);
    if (asks == GUARDFILES_ASK_NOBODY) return PATCH_GUARD_NOBODY;
    return asks == GUARDFILES_ASK_TWO_READERS ? PATCH_GUARD_READERS : PATCH_GUARD_OWNER;
}

static void put_row(patch_guard_sum *sum, const char *word, core_str_t path) {
    size_t head = strlen(word);
    if (head + path.len + 1u > sizeof sum->rows - sum->rows_bytes) return;
    memcpy(sum->rows + sum->rows_bytes, word, head);
    memcpy(sum->rows + sum->rows_bytes + head, path.ptr, path.len);
    sum->rows[sum->rows_bytes + head + path.len] = '\n';
    sum->rows_bytes += core_at_most_u32(head + path.len + 1u, sizeof sum->rows - sum->rows_bytes);
}

static void take(patch_guard_room *room, uint32_t count, patch_guard_who wanted) {
    for (uint32_t index = 0; index < count; index++) {
        if (who_agrees(room->answers[index]) != wanted) continue;
        room->sum.files++;
        put_row(&room->sum, guard_words[wanted], room->changes[index].path);
    }
}

void patch_guard(const patch_guard_ask *ask, patch_guard_room *room) {
    guardfiles_file list = {.bytes = ask->list, .size = core_at_most_u32(ask->list_len, UINT32_MAX), .there = true};
    guardfiles_input input = {.list_path = core_str_from_cstr(patch_guard_list_path), .list = list, .changes = room->changes};
    memset(&room->sum, 0, sizeof room->sum);
    input.change_count = read_rows(ask, &list, room->changes);
    guardfiles_judge_each(&room->space, &input, room->answers);
    take(room, input.change_count, PATCH_GUARD_OWNER);
    room->sum.owner_files = room->sum.files;
    take(room, input.change_count, PATCH_GUARD_READERS);
    room->sum.unread_files = ask->file_count > input.change_count ? ask->file_count - input.change_count : 0u;
}
