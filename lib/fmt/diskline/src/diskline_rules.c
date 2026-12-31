#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/narrow.h"
#include "lib/fmt/diskline/src/diskline_rules.h"

bool dkline_is_plain(uint8_t byte) {
    bool is_upper = byte >= 'A' && byte <= 'Z';
    bool is_lower = byte >= 'a' && byte <= 'z';
    bool is_digit = byte >= '0' && byte <= '9';
    bool is_punct = byte == '.' || byte == '_' || byte == '-';
    return is_upper || is_lower || is_digit || is_punct;
}

bool dkline_is_path_plain(uint8_t byte) {
    return byte == '/' || dkline_is_plain(byte);
}

enum { DKLINE_PARENT_BYTES = sizeof ".." - 1 };

static bool dkline_is_dot_name(const uint8_t *name, uint8_t length) {
    if (length == 1u && name[0] == '.') {
        return true;
    }
    return length == DKLINE_PARENT_BYTES && name[0] == '.' && name[1] == '.';
}

static bool dkline_name_valid(const uint8_t *name, uint8_t length) {
    if (length == 0u || length > DISKLINE_NAME_MAX || dkline_is_dot_name(name, length)) {
        return false;
    }
    for (uint8_t index = 0; index < length; index++) {
        if (name[index] == 0u || name[index] == '/') {
            return false;
        }
    }
    return true;
}

static bool dkline_path_head_ok(const uint8_t *path, uint8_t length) {
    if (length == 0u || length > DISKLINE_PATH_MAX) {
        return false;
    }
    if (path[0] != '/' || (length > 1u && path[length - 1u] == '/')) {
        return false;
    }
    for (uint8_t index = 0u; index < length; index++) {
        if (path[index] == 0u || path[index] == ':') {
            return false;
        }
    }
    return true;
}

static bool dkline_path_part_ok(const uint8_t *path, size_t start, size_t end) {
    size_t seg_len = end - start;
    uint8_t part_len = 0;
    if (seg_len == 0u || !core_narrow_u8(seg_len, &part_len)) {
        return false;
    }
    return !dkline_is_dot_name(path + start, part_len);
}

static bool dkline_path_valid(const uint8_t *path, uint8_t length) {
    size_t start = 1u;
    if (!dkline_path_head_ok(path, length)) {
        return false;
    }
    if (length == 1u) {
        return true;
    }
    for (size_t index = 1u; index <= length; index++) {
        if (index != length && path[index] != '/') {
            continue;
        }
        if (!dkline_path_part_ok(path, start, index)) {
            return false;
        }
        start = index + 1u;
    }
    return true;
}

static bool dkline_no_path(const diskline *line) {
    if (line->path_len != 0u) {
        return false;
    }
    for (uint8_t index = 0u; index < DISKLINE_PATH_MAX; index++) {
        if (line->path[index] != 0u) {
            return false;
        }
    }
    return true;
}

static bool dkline_free_valid(const diskline *line) {
    if (line->root > DISKLINE_ROOT_MAX || !dkline_path_valid(line->path, line->path_len)) {
        return false;
    }
    if (line->state == DISKLINE_STATE_WHOLE) {
        return line->size_bytes > 0u && line->free_bytes <= line->size_bytes;
    }
    if (line->state == DISKLINE_STATE_UNREAD) {
        return line->free_bytes == 0u && line->size_bytes == 0u;
    }
    return false;
}

static bool dkline_folder_valid(const diskline *line) {
    if (line->root > DISKLINE_ROOT_MAX || line->number == 0u) {
        return false;
    }
    if (line->hidden > 1u || line->cut > 1u) {
        return false;
    }
    if (line->hidden == 1u) {
        return line->name_len == 0u && line->cut == 0u;
    }
    return dkline_name_valid(line->name, line->name_len);
}

static bool dkline_size_valid(const diskline *line) {
    if (line->state > DISKLINE_STATE_DEPTH || line->rebuild > line->bytes || line->newest_us < 0) {
        return false;
    }
    return dkline_folder_valid(line);
}

static bool dkline_non_free_valid(const diskline *line) {
    switch (line->kind) {
    case DISKLINE_SIZE:
        return dkline_size_valid(line);
    case DISKLINE_FOUND:
        return dkline_folder_valid(line);
    case DISKLINE_GONE:
        return line->root <= DISKLINE_ROOT_MAX && line->number != 0u;
    case DISKLINE_END:
        return line->root <= DISKLINE_ROOT_MAX && line->done <= 1u;
    default:
        return false;
    }
}

bool dkline_line_valid(const diskline *line) {
    if (line->kind == DISKLINE_FREE) {
        return dkline_free_valid(line);
    }
    return dkline_no_path(line) && dkline_non_free_valid(line);
}
