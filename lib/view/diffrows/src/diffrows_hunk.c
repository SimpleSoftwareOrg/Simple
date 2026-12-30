#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/view/diffrows/diffrows.h"
#include "lib/view/diffrows/src/diffrows_internal.h"

enum { DECIMAL = 10 };

typedef struct side_range {
    uint32_t first;
    uint32_t count;
} side_range;

typedef struct hunk {
    diffrows_cursor cursor;
    diffrows_cursor run;
    diffrows_span *span;
    size_t start;
    uint32_t run_lines;
    uint32_t old_left;
    uint32_t new_left;
} hunk;

static bool take_number(core_str_t *rest, uint32_t *value) {
    size_t digits = 0;
    uint32_t digit;
    *value = 0;
    while (digits < rest->len && diffrows_digit(rest->ptr[digits], DECIMAL, &digit)) {
        if (*value > (UINT32_MAX - 1u - digit) / DECIMAL) return false;
        *value = *value * DECIMAL + digit;
        digits++;
    }
    rest->ptr += digits;
    rest->len -= digits;
    return digits != 0;
}

static bool take_range(core_str_t *rest, side_range *range) {
    range->count = 1;
    if (!take_number(rest, &range->first)) return false;
    if (diffrows_take_word(rest, ",") && !take_number(rest, &range->count)) return false;
    if (range->count == 0) range->first++;
    return range->count < UINT32_MAX - range->first;
}

static bool read_ranges(core_str_t text, side_range *old_range, side_range *new_range) {
    if (!diffrows_take_word(&text, "@@ -") || !take_range(&text, old_range)) return false;
    if (!diffrows_take_word(&text, " +") || !take_range(&text, new_range)) return false;
    return diffrows_take_word(&text, " @@") && (old_range->count != 0 || new_range->count != 0);
}

static bool is_next(const diffrows_reader *reader, const side_range *old_range, const side_range *new_range) {
    if (old_range->first < reader->old_floor || new_range->first < reader->new_floor) return false;
    return old_range->first - reader->old_floor == new_range->first - reader->new_floor;
}

static bool may_step(core_str_t patch, const hunk *now) {
    char first;
    if (now->cursor.place >= patch.len) return false;
    first = patch.ptr[now->cursor.place];
    if (first == '-') return now->old_left != 0;
    if (first == '+') return now->new_left != 0;
    return (first == ' ' || first == '\n') && now->old_left != 0 && now->new_left != 0;
}

static void pass_lines(core_str_t patch, diffrows_cursor *cursor, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) *cursor = diffrows_next(patch, *cursor).after;
}

static void end_run(diffrows_reader *reader, hunk *now, uint32_t kept_after) {
    uint32_t kept_before = now->run.place == now->start ? 0 : DIFFROWS_NEAR;
    uint32_t run_lines = now->run_lines;
    now->run_lines = 0;
    if (run_lines <= DIFFROWS_NEVER_FOLDED || reader->rows->fold_count == DIFFROWS_FOLDS) return;
    reader->rows->fold_count++;
    now->span->lines -= run_lines - kept_before;
    pass_lines(reader->rows->patch, &now->run, kept_before);
    if (now->span->lines != 0) now->span = diffrows_add_span(reader, DIFFROWS_FOLDED, &now->run);
    now->span->kind = DIFFROWS_FOLDED;
    now->span->lines = run_lines - kept_before - kept_after;
    if (kept_after == 0) return;
    pass_lines(reader->rows->patch, &now->run, now->span->lines);
    now->span = diffrows_add_span(reader, DIFFROWS_SAME, &now->run);
    now->span->lines = kept_after;
}

static void read_line(diffrows_reader *reader, hunk *now) {
    diffrows_cursor before = now->cursor;
    diffrows_step step = diffrows_next(reader->rows->patch, before);
    now->cursor = step.after;
    if (step.kind != DIFFROWS_ADDED) now->old_left--;
    if (step.kind != DIFFROWS_REMOVED) now->new_left--;
    if (step.kind != DIFFROWS_SAME) end_run(reader, now, DIFFROWS_NEAR);
    if (step.kind == DIFFROWS_SAME) {
        if (now->run_lines == 0) now->run = before;
        now->run_lines++;
    }
    now->span->lines++;
}

static bool begin_hunk(diffrows_reader *reader, hunk *now) {
    core_str_t patch = reader->rows->patch;
    side_range old_range;
    side_range new_range;
    if (!read_ranges(diffrows_text_at(patch, reader->place), &old_range, &new_range)) return false;
    if (!is_next(reader, &old_range, &new_range)) return false;
    reader->hunks++;
    *now = (hunk){.start = diffrows_after(patch, reader->place), .old_left = old_range.count, .new_left = new_range.count};
    now->cursor = (diffrows_cursor){.place = now->start, .old_number = old_range.first, .new_number = new_range.first};
    now->span = diffrows_add_span(reader, DIFFROWS_SAME, &now->cursor);
    return true;
}

bool diffrows_read_hunk(diffrows_reader *reader) {
    hunk now;
    if (!begin_hunk(reader, &now)) return false;
    while (now.old_left != 0 || now.new_left != 0) {
        reader->place = now.cursor.place;
        if (!may_step(reader->rows->patch, &now)) return false;
        read_line(reader, &now);
    }
    end_run(reader, &now, 0);
    reader->place = now.cursor.place;
    reader->old_floor = now.cursor.old_number;
    reader->new_floor = now.cursor.new_number;
    return true;
}
