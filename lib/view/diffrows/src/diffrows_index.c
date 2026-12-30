#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/view/diffrows/diffrows.h"
#include "lib/view/diffrows/src/diffrows_internal.h"

void diffrows_put_span(diffrows_reader *reader, diffrows_kind kind, const diffrows_cursor *cursor) {
    diffrows *rows = reader->rows;
    diffrows_span *span;
    if (rows->span_count < DIFFROWS_SPANS) rows->span_count++;
    span = &rows->spans[rows->span_count - 1u];
    *span = (diffrows_span){.place = cursor->place, .old_number = cursor->old_number, .new_number = cursor->new_number};
    span->file = rows->file_count - 1u;
    span->kind = kind;
}

diffrows_span *diffrows_add_span(diffrows_reader *reader, diffrows_kind kind, const diffrows_cursor *cursor) {
    diffrows_put_span(reader, kind, cursor);
    return &reader->rows->spans[reader->rows->span_count - 1u];
}

static uint32_t rows_of(const diffrows_span *span) {
    return span->kind == DIFFROWS_SAME ? span->lines : 1u;
}

static void number_rows(diffrows *rows) {
    uint32_t row = 0;
    for (uint32_t index = 0; index < rows->span_count; index++) {
        rows->spans[index].first_row = row;
        row += rows_of(&rows->spans[index]);
    }
    rows->row_count = row;
}

static bool read_patch(diffrows_reader *reader) {
    core_str_t patch = reader->rows->patch;
    while (reader->place < patch.len) {
        bool in_file = reader->files != 0 && patch.ptr[reader->place] == '@';
        if (!(in_file ? diffrows_read_hunk(reader) : diffrows_read_header(reader))) return false;
    }
    return true;
}

static void clear(diffrows *rows) {
    rows->patch = (core_str_t){0};
    rows->row_count = 0;
    rows->file_count = 0;
    rows->span_count = 0;
    rows->fold_count = 0;
}

static diffrows_result refuse(diffrows *rows, diffrows_answer answer, uint64_t number) {
    clear(rows);
    return (diffrows_result){.answer = answer, .number = number};
}

static uint64_t line_of(core_str_t patch, size_t place) {
    uint64_t line = 1;
    for (size_t index = 0; index < place; index++) line += patch.ptr[index] == '\n' ? 1u : 0u;
    return line;
}

diffrows_result diffrows_index(diffrows *rows, core_str_t patch) {
    diffrows_reader reader = {.rows = rows};
    clear(rows);
    if (patch.len > DIFFROWS_PATCH_BYTES) return refuse(rows, DIFFROWS_TOO_LONG, patch.len);
    rows->patch = patch;
    if (!read_patch(&reader)) return refuse(rows, DIFFROWS_NOT_UNDERSTOOD, line_of(patch, reader.place));
    if (reader.files > DIFFROWS_FILES) return refuse(rows, DIFFROWS_TOO_MANY_FILES, reader.files);
    if (reader.hunks > DIFFROWS_HUNKS) return refuse(rows, DIFFROWS_TOO_MANY_HUNKS, reader.hunks);
    number_rows(rows);
    return (diffrows_result){.answer = DIFFROWS_READ, .number = rows->row_count};
}

bool diffrows_unfold(diffrows *rows, uint32_t row) {
    for (uint32_t index = 0; index < rows->span_count; index++) {
        diffrows_span *span = &rows->spans[index];
        if (span->first_row != row || span->kind != DIFFROWS_FOLDED) continue;
        span->kind = DIFFROWS_SAME;
        number_rows(rows);
        return true;
    }
    return false;
}
