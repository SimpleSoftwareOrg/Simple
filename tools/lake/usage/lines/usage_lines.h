#ifndef TOOLS_LAKE_USAGE_LINES_USAGE_LINES_H
#define TOOLS_LAKE_USAGE_LINES_USAGE_LINES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"

typedef struct usage_piece {
    uint64_t offset;
    char *bytes;
    size_t capacity;
    size_t length;
} usage_piece;

typedef struct usage_files {
    bool (*read_at)(void *context, core_str_t path, usage_piece *piece);
    void *context;
} usage_files;

typedef struct usage_lines {
    usage_files files;
    core_str_t path;
    uint64_t size;
    uint64_t from;
    char *bytes;
    size_t capacity;
    size_t start;
    size_t stop;
    uint64_t offset;
    uint64_t whole;
    uint64_t too_long;
    bool skipping;
    bool failed;
} usage_lines;

bool usage_lines_start(usage_lines *lines, char *bytes, size_t capacity);
bool usage_lines_next(usage_lines *lines, core_str_t *line);

usage_files usage_files_of(ports_kfs_t *state);
bool usage_file_size(const ports_kfs_t *state, core_str_t name, uint64_t *size);

#endif
