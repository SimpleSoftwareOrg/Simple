#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/lake/usage/lines/usage_lines.h"

bool usage_lines_start(usage_lines *lines, char *bytes, size_t capacity) {
    if (lines->files.read_at == NULL || bytes == NULL || capacity == 0 || lines->from > lines->size) return false;
    lines->bytes = bytes;
    lines->capacity = capacity;
    lines->start = 0;
    lines->stop = 0;
    lines->offset = lines->from;
    lines->whole = lines->from;
    lines->too_long = 0;
    lines->skipping = false;
    lines->failed = false;
    return true;
}

static void make_room(usage_lines *lines) {
    size_t rest = lines->stop - lines->start;
    if (rest == lines->capacity) lines->skipping = true;
    if (lines->skipping) rest = 0;
    if (rest > 0) memmove(lines->bytes, lines->bytes + lines->start, rest);
    lines->start = 0;
    lines->stop = rest;
}

static bool read_more(usage_lines *lines) {
    uint64_t left = lines->size - lines->offset;
    usage_piece piece = {lines->offset, NULL, 0, 0};
    make_room(lines);
    if (left == 0) return false;
    piece.bytes = lines->bytes + lines->stop;
    piece.capacity = lines->capacity - lines->stop;
    if (piece.capacity > left) piece.capacity = (size_t)left;
    if (!lines->files.read_at(lines->files.context, lines->path, &piece) || piece.length == 0) {
        lines->failed = true;
        return false;
    }
    lines->stop += piece.length;
    lines->offset += piece.length;
    return true;
}

static bool take_line(usage_lines *lines, const char *end, core_str_t *line) {
    bool skipped = lines->skipping;
    *line = (core_str_t){lines->bytes + lines->start, (size_t)(end - lines->bytes) - lines->start};
    lines->start += line->len + 1;
    lines->whole = lines->offset - (lines->stop - lines->start);
    lines->skipping = false;
    if (skipped) lines->too_long++;
    return !skipped;
}

bool usage_lines_next(usage_lines *lines, core_str_t *line) {
    do {
        size_t length = lines->stop - lines->start;
        const char *end = length == 0 ? NULL : memchr(lines->bytes + lines->start, '\n', length);
        while (end != NULL) {
            if (take_line(lines, end, line)) return true;
            end = memchr(lines->bytes + lines->start, '\n', lines->stop - lines->start);
        }
    } while (read_more(lines));
    return false;
}

static bool read_state(void *context, core_str_t path, usage_piece *piece) {
    const ports_kfs_t *state = context;
    return state->ops->read_at(state->ctx, path, (ports_kfs_window_t){piece->offset, piece->bytes, piece->capacity}, &piece->length) ==
           PORTS_KFS_OK;
}

usage_files usage_files_of(ports_kfs_t *state) {
    return (usage_files){read_state, state};
}

bool usage_file_size(const ports_kfs_t *state, core_str_t name, uint64_t *size) {
    size_t bytes = 0;
    ports_kfs_err_t result = state->ops->read_all(state->ctx, name, (ports_room_t){NULL, 0}, &bytes);
    *size = result == PORTS_KFS_E_TOO_BIG ? bytes : 0;
    return result == PORTS_KFS_OK || result == PORTS_KFS_E_TOO_BIG || result == PORTS_KFS_E_NOT_FOUND;
}
