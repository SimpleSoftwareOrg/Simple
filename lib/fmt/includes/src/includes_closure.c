#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/fmt/includes/includes.h"

static const uint32_t g_hash_begin = 2166136261u;
static const uint32_t g_hash_times = 16777619u;

_Static_assert(INCLUDES_FILES < INCLUDES_SLOTS && INCLUDES_FILES < UINT16_MAX, "a free slot is always left");

static core_str_t name_of(const includes_needs *needs, uint32_t index) {
    return (core_str_t){needs->names + needs->files[index].name_at, needs->files[index].name_length};
}

static uint32_t slot_of(const includes_needs *needs, core_str_t name, bool there) {
    uint32_t hash = g_hash_begin;
    uint32_t slot;
    for (size_t index = 0; index < name.len; index++) hash = (hash ^ (uint8_t)name.ptr[index]) * g_hash_times;
    for (slot = hash % INCLUDES_SLOTS; needs->slots[slot] != 0; slot = (slot + 1u) % INCLUDES_SLOTS) {
        uint32_t index = needs->slots[slot] - 1u;
        if (needs->files[index].there == there && core_str_eq(name_of(needs, index), name)) break;
    }
    return slot;
}

static bool enter(includes_needs *needs, core_str_t name, includes_file file) {
    uint32_t slot = slot_of(needs, name, file.there);
    uint16_t entry = 0;
    if (needs->slots[slot] != 0) return true;
    if (needs->count == INCLUDES_FILES || name.len > INCLUDES_NAME_BYTES - needs->name_bytes) return false;
    if (!core_narrow_u16(needs->count + 1u, &entry) || entry > INCLUDES_FILES) return false;
    if (name.len != 0) memcpy(needs->names + needs->name_bytes, name.ptr, name.len);
    file.name_at = needs->name_bytes;
    file.name_length = name.len & UINT32_MAX;
    needs->files[needs->count] = file;
    needs->count++;
    needs->name_bytes += file.name_length;
    needs->slots[slot] = entry;
    return true;
}

static core_str_t folder_of(core_str_t path) {
    while (path.len != 0 && path.ptr[path.len - 1u] != '/') path.len--;
    if (path.len != 0) path.len--;
    return path;
}

static bool take_row(const includes_port *port, includes_needs *needs, uint32_t index, const includes_row *row) {
    includes_file *file = &needs->files[index];
    includes_file next = {.from = index, .line = row->line, .there = true};
    includes_path path;
    if (row->kind > INCLUDES_ANGLED) {
        if (file->unsafe == INCLUDES_NOTHING) {
            file->unsafe = row->kind;
            file->unsafe_line = row->line;
        }
        return true;
    }
    if (includes_find(port, folder_of(name_of(needs, index)), row, &path)) {
        return enter(needs, (core_str_t){path.bytes, path.length}, next);
    }
    next.there = false;
    return enter(needs, row->name, next);
}

static includes_code follow(const includes_port *port, includes_needs *needs, uint32_t index) {
    core_str_t text = {NULL, 0};
    includes_answer answer;
    if (!needs->files[index].there) return INCLUDES_READ;
    if (!port->read(port->context, name_of(needs, index), &text)) return INCLUDES_GONE;
    answer = includes_read(text, needs->rows, INCLUDES_ROWS);
    if (answer.code != INCLUDES_READ) return answer.code;
    for (uint32_t row = 0; row < answer.count; row++) {
        if (!take_row(port, needs, index, &needs->rows[row])) return INCLUDES_FULL;
    }
    return INCLUDES_READ;
}

includes_answer includes_closure(const includes_port *port, core_str_t start, includes_needs *needs) {
    needs->count = 0;
    needs->name_bytes = 0;
    memset(needs->slots, 0, sizeof needs->slots);
    if (!enter(needs, start, (includes_file){.there = true})) return (includes_answer){INCLUDES_FULL, 0};
    for (uint32_t index = 0; index < needs->count; index++) {
        includes_code code = follow(port, needs, index);
        if (code != INCLUDES_READ) return (includes_answer){code, index};
    }
    return (includes_answer){INCLUDES_READ, needs->count};
}
