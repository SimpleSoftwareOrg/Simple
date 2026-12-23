#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/diskline/src/diskline_rules.h"

bool dkline_is_plain(uint8_t byte) {
    bool is_upper = byte >= 'A' && byte <= 'Z';
    bool is_lower = byte >= 'a' && byte <= 'z';
    bool is_digit = byte >= '0' && byte <= '9';
    bool is_punct = byte == '.' || byte == '_' || byte == '-';
    return is_upper || is_lower || is_digit || is_punct;
}

static bool dkline_is_dot_name(const uint8_t *name, uint8_t length) {
    if (length == 1u && name[0] == '.') {
        return true;
    }
    return length == 2u && name[0] == '.' && name[1] == '.';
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

static bool dkline_free_valid(const diskline *line) {
    if (line->root > DISKLINE_ROOT_MAX) {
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

bool dkline_line_valid(const diskline *line) {
    switch (line->kind) {
    case DISKLINE_FREE:
        return dkline_free_valid(line);
    case DISKLINE_SIZE:
        return dkline_size_valid(line);
    case DISKLINE_FOUND:
        return dkline_folder_valid(line);
    case DISKLINE_GONE:
        return line->root <= DISKLINE_ROOT_MAX && line->number != 0u;
    case DISKLINE_END:
        return line->done <= 1u;
    default:
        return false;
    }
}
