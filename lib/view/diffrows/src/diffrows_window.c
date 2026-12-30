#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/view/diffrows/diffrows.h"
#include "lib/view/diffrows/src/diffrows_internal.h"

enum { SEARCH_HALVES = 2 };

static uint32_t span_of(const diffrows *rows, uint32_t row) {
    uint32_t low = 0;
    uint32_t high = rows->span_count;
    while (high - low > 1u) {
        uint32_t middle = low + (high - low) / SEARCH_HALVES;
        if (rows->spans[middle].first_row <= row) {
            low = middle;
        } else {
            high = middle;
        }
    }
    return low;
}

static diffrows_cursor start_of(const diffrows_span *span) {
    return (diffrows_cursor){.place = span->place, .old_number = span->old_number, .new_number = span->new_number};
}

static diffrows_cursor cursor_at(const diffrows *rows, const diffrows_span *span, uint32_t row) {
    diffrows_cursor cursor = start_of(span);
    for (uint32_t before = span->first_row; before < row; before++) cursor = diffrows_next(rows->patch, cursor).after;
    return cursor;
}

static void write_line(const diffrows *rows, diffrows_cursor *cursor, diffrows_line *line) {
    diffrows_step step = diffrows_next(rows->patch, *cursor);
    *cursor = step.after;
    line->kind = step.kind;
    line->old_number = step.old_number;
    line->new_number = step.new_number;
    line->without_newline = step.without_newline;
    diffrows_put_text(line, step.text);
}

static void write_fold(const diffrows_span *span, diffrows_line *line) {
    core_buf_t text;
    line->old_number = span->old_number;
    line->new_number = span->new_number;
    if (!core_buf_init(&text, line->text, sizeof line->text)) return;
    core_buf_put_u64(&text, span->lines);
    core_buf_put_str(&text, core_str_from_cstr(" unchanged lines"));
    line->length = core_buf_len(&text);
}

static void write_row(const diffrows *rows, const diffrows_span *span, diffrows_cursor *cursor, diffrows_line *line) {
    *line = (diffrows_line){.kind = span->kind};
    if (span->kind == DIFFROWS_HEADING) diffrows_put_heading(rows, span->file, line);
    if (span->kind == DIFFROWS_FOLDED) write_fold(span, line);
    if (span->kind == DIFFROWS_SAME) write_line(rows, cursor, line);
}

uint32_t diffrows_window(const diffrows *rows, uint32_t first, uint32_t count, diffrows_line *lines) {
    uint32_t left = first < rows->row_count ? rows->row_count - first : 0;
    uint32_t wanted = count < left ? count : left;
    uint32_t index = span_of(rows, first);
    diffrows_cursor cursor = wanted == 0 ? (diffrows_cursor){0} : cursor_at(rows, &rows->spans[index], first);
    for (uint32_t filled = 0; filled < wanted; filled++) {
        uint32_t row = first + filled;
        if (index + 1u < rows->span_count && rows->spans[index + 1u].first_row == row) {
            index++;
            cursor = start_of(&rows->spans[index]);
        }
        write_row(rows, &rows->spans[index], &cursor, &lines[filled]);
    }
    return wanted;
}

bool diffrows_place(const diffrows *rows, uint32_t row, diffrows_target *target) {
    const diffrows_span *span = &rows->spans[span_of(rows, row)];
    diffrows_cursor cursor;
    diffrows_step step;
    if (row >= rows->row_count) return false;
    *target = (diffrows_target){.file = span->file};
    if (span->kind == DIFFROWS_HEADING) return true;
    cursor = cursor_at(rows, span, row);
    step = diffrows_next(rows->patch, cursor);
    target->side = step.kind == DIFFROWS_REMOVED ? DIFFROWS_OLD : DIFFROWS_NEW;
    target->line = step.kind == DIFFROWS_REMOVED ? step.old_number : step.new_number;
    return true;
}

static uint32_t number_on(diffrows_side side, uint32_t old_number, uint32_t new_number) {
    return side == DIFFROWS_OLD ? old_number : new_number;
}

static const diffrows_span *span_with(const diffrows *rows, const diffrows_target *target) {
    uint32_t index = rows->files[target->file].first_span;
    const diffrows_span *found = &rows->spans[index];
    for (index++; index < rows->span_count && rows->spans[index].file == target->file; index++) {
        const diffrows_span *span = &rows->spans[index];
        if (number_on(target->side, span->old_number, span->new_number) > target->line) break;
        found = span;
    }
    return found;
}

static bool line_in(const diffrows *rows, const diffrows_span *span, const diffrows_target *target, uint32_t *row) {
    diffrows_cursor cursor = start_of(span);
    for (uint32_t index = 0; index < span->lines; index++) {
        diffrows_step step = diffrows_next(rows->patch, cursor);
        cursor = step.after;
        if (number_on(target->side, step.old_number, step.new_number) != target->line) continue;
        *row = span->first_row + (span->kind == DIFFROWS_FOLDED ? 0 : index);
        return true;
    }
    return false;
}

bool diffrows_row(const diffrows *rows, const diffrows_target *target, uint32_t *row) {
    if (target->file >= rows->file_count) return false;
    if (target->side == DIFFROWS_WHOLE_FILE && target->line == 0) {
        *row = rows->spans[rows->files[target->file].first_span].first_row;
        return true;
    }
    return target->side != DIFFROWS_WHOLE_FILE && target->line != 0 && line_in(rows, span_with(rows, target), target, row);
}

bool diffrows_path(const diffrows *rows, const diffrows_target *target, core_buf_t *path) {
    const diffrows_file *file;
    if (target->file >= rows->file_count) return false;
    file = &rows->files[target->file];
    diffrows_put_name(rows->patch, target->side == DIFFROWS_OLD ? &file->old_name : &file->new_name, path);
    return !core_buf_overflow(path);
}
