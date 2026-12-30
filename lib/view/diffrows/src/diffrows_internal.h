#ifndef LIB_VIEW_DIFFROWS_SRC_DIFFROWS_INTERNAL_H
#define LIB_VIEW_DIFFROWS_SRC_DIFFROWS_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/view/diffrows/diffrows.h"

enum { DIFFROWS_MODE_BYTES = 6 };

typedef enum diffrows_note {
    DIFFROWS_NOTE_NEW = 1,
    DIFFROWS_NOTE_DELETED = 2,
    DIFFROWS_NOTE_RENAMED = 4,
    DIFFROWS_NOTE_COPIED = 8,
    DIFFROWS_NOTE_BINARY = 16
} diffrows_note;

typedef struct diffrows_cursor {
    size_t place;
    uint32_t old_number;
    uint32_t new_number;
} diffrows_cursor;

typedef struct diffrows_step {
    diffrows_kind kind;
    uint32_t old_number;
    uint32_t new_number;
    core_str_t text;
    diffrows_cursor after;
    bool without_newline;
} diffrows_step;

typedef struct diffrows_reader {
    diffrows *rows;
    size_t place;
    uint32_t files;
    uint32_t hunks;
    uint32_t old_floor;
    uint32_t new_floor;
} diffrows_reader;

__attribute__((warn_unused_result)) core_str_t diffrows_text_at(core_str_t patch, size_t place);
__attribute__((warn_unused_result)) size_t diffrows_after(core_str_t patch, size_t place);
__attribute__((warn_unused_result)) bool diffrows_digit(char letter, uint32_t base, uint32_t *digit);
__attribute__((warn_unused_result)) bool diffrows_take_word(core_str_t *rest, const char *word);
__attribute__((warn_unused_result)) diffrows_step diffrows_next(core_str_t patch, diffrows_cursor cursor);

void diffrows_put_span(diffrows_reader *reader, diffrows_kind kind, const diffrows_cursor *cursor);
__attribute__((warn_unused_result)) diffrows_span *diffrows_add_span(diffrows_reader *reader, diffrows_kind kind, const diffrows_cursor *cursor);
__attribute__((warn_unused_result)) bool diffrows_read_header(diffrows_reader *reader);
__attribute__((warn_unused_result)) bool diffrows_read_hunk(diffrows_reader *reader);

__attribute__((warn_unused_result)) bool diffrows_read_name(core_str_t patch, core_str_t text, diffrows_name *name);
void diffrows_put_name(core_str_t patch, const diffrows_name *name, core_buf_t *path);

void diffrows_put_text(diffrows_line *line, core_str_t text);
void diffrows_put_heading(const diffrows *rows, uint32_t file, diffrows_line *line);

#endif
