#ifndef LIB_VIEW_DIFFROWS_DIFFROWS_H
#define LIB_VIEW_DIFFROWS_DIFFROWS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum {
    DIFFROWS_FILES = 512,
    DIFFROWS_HUNKS = 4096,
    DIFFROWS_FOLDS = 4096,
    DIFFROWS_SPANS = DIFFROWS_FILES + DIFFROWS_HUNKS + 2 * DIFFROWS_FOLDS,
    DIFFROWS_PATCH_BYTES = 8388608,
    DIFFROWS_NEVER_FOLDED = 8,
    DIFFROWS_NEAR = 3,
    DIFFROWS_TEXT_BYTES = 240,
    DIFFROWS_TEXT_ROOM = 244
};

typedef enum diffrows_kind {
    DIFFROWS_SAME = 0,
    DIFFROWS_ADDED = 1,
    DIFFROWS_REMOVED = 2,
    DIFFROWS_HEADING = 3,
    DIFFROWS_FOLDED = 4
} diffrows_kind;

typedef enum diffrows_answer {
    DIFFROWS_READ,
    DIFFROWS_TOO_LONG,
    DIFFROWS_TOO_MANY_FILES,
    DIFFROWS_TOO_MANY_HUNKS,
    DIFFROWS_NOT_UNDERSTOOD
} diffrows_answer;

typedef struct diffrows_result {
    diffrows_answer answer;
    uint64_t number;
} diffrows_result;

typedef struct diffrows_name {
    size_t place;
    size_t length;
    bool quoted;
} diffrows_name;

typedef struct diffrows_file {
    diffrows_name old_name;
    diffrows_name new_name;
    size_t old_mode;
    size_t new_mode;
    uint32_t first_span;
    uint32_t notes;
} diffrows_file;

typedef struct diffrows_span {
    size_t place;
    uint32_t first_row;
    uint32_t old_number;
    uint32_t new_number;
    uint32_t lines;
    uint32_t file;
    diffrows_kind kind;
} diffrows_span;

_Static_assert(sizeof(diffrows_span) == 32, "a span is 32 bytes");

typedef struct diffrows {
    core_str_t patch;
    uint32_t row_count;
    uint32_t file_count;
    uint32_t span_count;
    uint32_t fold_count;
    diffrows_file files[DIFFROWS_FILES];
    diffrows_span spans[DIFFROWS_SPANS];
} diffrows;

typedef struct diffrows_line {
    diffrows_kind kind;
    uint32_t old_number;
    uint32_t new_number;
    size_t length;
    bool cut;
    bool without_newline;
    char text[DIFFROWS_TEXT_ROOM];
} diffrows_line;

typedef enum diffrows_side { DIFFROWS_WHOLE_FILE, DIFFROWS_OLD, DIFFROWS_NEW } diffrows_side;

typedef struct diffrows_target {
    uint32_t file;
    diffrows_side side;
    uint32_t line;
} diffrows_target;

__attribute__((warn_unused_result)) diffrows_result diffrows_index(diffrows *rows, core_str_t patch);
__attribute__((warn_unused_result)) uint32_t diffrows_window(const diffrows *rows, uint32_t first, uint32_t count, diffrows_line *lines);
__attribute__((warn_unused_result)) bool diffrows_unfold(diffrows *rows, uint32_t row);
__attribute__((warn_unused_result)) bool diffrows_place(const diffrows *rows, uint32_t row, diffrows_target *target);
__attribute__((warn_unused_result)) bool diffrows_row(const diffrows *rows, const diffrows_target *target, uint32_t *row);
__attribute__((warn_unused_result)) bool diffrows_path(const diffrows *rows, const diffrows_target *target, core_buf_t *path);

#endif
