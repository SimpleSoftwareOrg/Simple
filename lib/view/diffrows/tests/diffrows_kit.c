#include "lib/view/diffrows/tests/diffrows_kit.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/parse.h"
#include "lib/base/core/str.h"

enum { NOWHERE = KIT_STEPS, SCATTER = 7919 };

typedef struct walk {
    const kit_file *old_file;
    const kit_file *new_file;
    uint32_t old_at;
    uint32_t new_at;
} walk;

static const char *const words[KIT_WORDS] = {"",
                                             "return 0;",
                                             "-- a/other.c",
                                             "++ b/other.c",
                                             "@@ -1 +1 @@",
                                             "diff --git a/other.c b/other.c",
                                             "\\ No newline at end of file",
                                             " two spaces ",
                                             "\ttab",
                                             "\xD1\x8E\xD0\xBD\xD0\xB8",
                                             "}",
                                             "+"};
static diffrows_line g_whole[KIT_WINDOW];
static diffrows_line g_part[KIT_WINDOW];

static uint32_t last_without(const kit_change *change, diffrows_kind left_out) {
    uint32_t last = NOWHERE;
    for (uint32_t step = 0; step < change->count; step++) {
        if (change->kinds[step] != left_out) last = step;
    }
    return last;
}

void diffrows_kit_settle(kit_change *change) {
    uint32_t old_last = last_without(change, DIFFROWS_ADDED);
    uint32_t new_last = last_without(change, DIFFROWS_REMOVED);
    if (old_last == NOWHERE) change->old_open = false;
    if (new_last == NOWHERE) change->new_open = false;
    if (old_last == new_last) {
        change->new_open = change->old_open;
        return;
    }
    if (old_last != NOWHERE && change->kinds[old_last] == DIFFROWS_SAME) change->old_open = false;
    if (new_last != NOWHERE && change->kinds[new_last] == DIFFROWS_SAME) change->new_open = false;
}

void diffrows_kit_file_of(const kit_change *change, diffrows_kind left_out, kit_file *file) {
    file->count = 0;
    file->open = left_out == DIFFROWS_ADDED ? change->old_open : change->new_open;
    for (uint32_t step = 0; step < change->count; step++) {
        if (change->kinds[step] == left_out) continue;
        file->words[file->count] = change->words[step];
        file->count++;
    }
}

static void put(core_buf_t *patch, const char *text) {
    core_buf_put_str(patch, core_str_from_cstr(text));
}

static void put_range(const kit_change *change, diffrows_kind left_out, const uint32_t ends[2], core_buf_t *patch) {
    uint32_t before = 0;
    uint32_t count = 0;
    for (uint32_t step = 0; step < ends[1]; step++) {
        if (change->kinds[step] == left_out) continue;
        if (step < ends[0]) before++;
        if (step >= ends[0]) count++;
    }
    core_buf_put_u64(patch, count == 0 ? before : before + 1u);
    if (count == 1) return;
    put(patch, ",");
    core_buf_put_u64(patch, count);
}

static void put_step(const kit_change *change, uint32_t step, core_buf_t *patch) {
    static const char *const signs[] = {[DIFFROWS_SAME] = " ", [DIFFROWS_ADDED] = "+", [DIFFROWS_REMOVED] = "-"};
    diffrows_kind kind = change->kinds[step];
    bool ends_old = change->old_open && step == last_without(change, DIFFROWS_ADDED);
    bool ends_new = change->new_open && step == last_without(change, DIFFROWS_REMOVED);
    if (!change->bare_blanks || kind != DIFFROWS_SAME || change->words[step] != 0) put(patch, signs[kind]);
    put(patch, words[change->words[step]]);
    put(patch, "\n");
    if (ends_old || ends_new) put(patch, "\\ No newline at end of file\n");
}

static uint32_t next_change(const kit_change *change, uint32_t step) {
    while (step < change->count && change->kinds[step] == DIFFROWS_SAME) step++;
    return step;
}

static uint32_t end_of_hunk(const kit_change *change, uint32_t changed) {
    uint32_t after = changed + 1u;
    uint32_t next = next_change(change, after);
    while (next < change->count && next - after <= 2u * change->context) {
        after = next + 1u;
        next = next_change(change, after);
    }
    return after + change->context < change->count ? after + change->context : change->count;
}

void diffrows_kit_write(const kit_change *change, core_buf_t *patch) {
    uint32_t changed = next_change(change, 0);
    put(patch, "diff --git a/lib/one.c b/lib/one.c\nindex 1111111..2222222 100644\n--- a/lib/one.c\n+++ b/lib/one.c\n");
    while (changed < change->count) {
        uint32_t ends[2] = {changed > change->context ? changed - change->context : 0, end_of_hunk(change, changed)};
        put(patch, "@@ -");
        put_range(change, DIFFROWS_ADDED, ends, patch);
        put(patch, " +");
        put_range(change, DIFFROWS_REMOVED, ends, patch);
        put(patch, " @@ int one(void) {\n");
        for (uint32_t step = ends[0]; step < ends[1]; step++) put_step(change, step, patch);
        changed = next_change(change, ends[1]);
    }
}

static bool pass_same(walk *now, uint64_t count) {
    for (uint64_t index = 0; index < count; index++) {
        if (now->old_at >= now->old_file->count || now->new_at >= now->new_file->count) return false;
        if (now->old_file->words[now->old_at] != now->new_file->words[now->new_at]) return false;
        now->old_at++;
        now->new_at++;
    }
    return true;
}

static bool is_line(const kit_file *file, uint32_t place, const diffrows_line *line) {
    core_str_t text = {.ptr = line->text, .len = line->length};
    bool open = file->open && place + 1u == file->count;
    return place < file->count && core_str_eq(text, core_str_from_cstr(words[file->words[place]])) && line->without_newline == open;
}

static bool reach(walk *now, const diffrows_line *line) {
    uint32_t reached = line->old_number != 0 ? now->old_at : now->new_at;
    uint32_t wanted = line->old_number != 0 ? line->old_number : line->new_number;
    if (wanted <= reached || !pass_same(now, wanted - 1u - reached)) return false;
    if (line->old_number != (line->kind == DIFFROWS_ADDED ? 0 : now->old_at + 1u)) return false;
    return line->new_number == (line->kind == DIFFROWS_REMOVED ? 0 : now->new_at + 1u);
}

static uint64_t folded_lines(const diffrows_line *line) {
    core_str_t text = {.ptr = line->text, .len = line->length};
    uint64_t count = 0;
    if (!core_str_split_once(text, core_str_from_cstr(" "), &text, NULL) || !core_parse_u64(text, &count)) return 0;
    return count;
}

static bool fits(walk *now, const diffrows_line *line) {
    if (!reach(now, line)) return false;
    if (line->kind == DIFFROWS_FOLDED) return folded_lines(line) != 0 && pass_same(now, folded_lines(line));
    if (line->kind != DIFFROWS_ADDED) {
        if (!is_line(now->old_file, now->old_at, line)) return false;
        now->old_at++;
    }
    if (line->kind == DIFFROWS_REMOVED) return true;
    now->new_at++;
    return is_line(now->new_file, now->new_at - 1u, line);
}

bool diffrows_kit_rows_fit(const diffrows *rows, const kit_file *old_file, const kit_file *new_file) {
    walk now = {.old_file = old_file, .new_file = new_file};
    uint32_t count = diffrows_window(rows, 0, KIT_WINDOW, g_whole);
    if (count != rows->row_count || g_whole[0].kind != DIFFROWS_HEADING) return false;
    for (uint32_t row = 1; row < count; row++) {
        if (!fits(&now, &g_whole[row])) return false;
    }
    return pass_same(&now, old_file->count - now.old_at) && now.new_at == new_file->count;
}

static bool leads_to(const diffrows *rows, const diffrows_target *target, uint32_t row) {
    uint32_t back = UINT32_MAX;
    return diffrows_row(rows, target, &back) && back == row;
}

static bool names_line(const diffrows_target *target, const diffrows_line *line) {
    if (target->line != (line->kind == DIFFROWS_REMOVED ? line->old_number : line->new_number)) return false;
    if ((target->side == DIFFROWS_WHOLE_FILE) != (line->kind == DIFFROWS_HEADING)) return false;
    return (target->side == DIFFROWS_OLD) == (line->kind == DIFFROWS_REMOVED);
}

bool diffrows_kit_goes_back(const diffrows *rows, uint32_t stride) {
    for (uint32_t row = 0; row < rows->row_count; row += stride) {
        const diffrows_line *line = diffrows_kit_line(rows, row);
        diffrows_target target;
        if (!diffrows_place(rows, row, &target) || !leads_to(rows, &target, row) || !names_line(&target, line)) return false;
        if (line->kind != DIFFROWS_SAME) continue;
        target = (diffrows_target){.file = target.file, .side = DIFFROWS_OLD, .line = line->old_number};
        if (!leads_to(rows, &target, row)) return false;
    }
    return true;
}

static bool same_line(const diffrows_line *one, const diffrows_line *other) {
    core_str_t text = {.ptr = one->text, .len = one->length};
    bool same_numbers = one->old_number == other->old_number && one->new_number == other->new_number;
    bool same_marks = one->kind == other->kind && one->cut == other->cut && one->without_newline == other->without_newline;
    return same_numbers && same_marks && core_str_eq(text, (core_str_t){.ptr = other->text, .len = other->length});
}

bool diffrows_kit_windows_fit(const diffrows *rows, uint32_t size) {
    uint32_t windows = rows->row_count / size + 1u;
    uint32_t whole = diffrows_window(rows, 0, KIT_WINDOW, g_whole);
    for (uint32_t turn = 0; turn < windows; turn++) {
        uint32_t first = (turn * SCATTER + 1u) % windows * size;
        uint32_t left = rows->row_count - first;
        uint32_t count = diffrows_window(rows, first, size, g_part);
        if (count != (left < size ? left : size)) return false;
        for (uint32_t index = 0; index < count && first + index < whole; index++) {
            if (!same_line(&g_part[index], &g_whole[first + index])) return false;
        }
    }
    return true;
}

uint32_t diffrows_kit_unfold_all(diffrows *rows) {
    uint32_t opened = 0;
    for (uint32_t row = 0; row < rows->row_count; row++) opened += diffrows_unfold(rows, row) ? 1u : 0u;
    return opened;
}

const diffrows_line *diffrows_kit_line(const diffrows *rows, uint32_t row) {
    static diffrows_line line;
    if (diffrows_window(rows, row, 1, &line) != 1) line = (diffrows_line){0};
    return &line;
}

diffrows_result diffrows_kit_index(diffrows *rows, const char *patch) {
    return diffrows_index(rows, core_str_from_cstr(patch));
}
