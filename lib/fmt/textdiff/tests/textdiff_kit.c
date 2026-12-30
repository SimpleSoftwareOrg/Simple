#include "lib/fmt/textdiff/tests/textdiff_kit.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/textdiff/textdiff.h"

enum { DECIMAL = 10 };

typedef struct reader {
    core_str_t old_rest;
    core_str_t patch;
    core_buf_t *into;
    uint32_t old_line;
    uint32_t new_line;
} reader;

typedef struct side_range {
    uint32_t first;
    uint32_t count;
} side_range;

static textdiff g_diff;
static textdiff_counts g_marked;

textdiff_ask textdiff_kit_ask(core_str_t old_text, core_str_t new_text) {
    return (textdiff_ask){
        .old_name = core_str_from_cstr("a/old"),
        .new_name = core_str_from_cstr("b/new"),
        .old_text = old_text,
        .new_text = new_text,
        .around = TEXTDIFF_AROUND,
    };
}

textdiff_answer textdiff_kit_write(const textdiff_ask *ask, core_buf_t *into) {
    textdiff_answer answer = textdiff_begin(&g_diff, ask);
    core_str_t piece;
    while (textdiff_next(&g_diff, &piece)) {
        if (piece.len == 0) core_buf_put_str(into, core_str_from_cstr("(an empty piece)"));
        core_buf_put_str(into, piece);
    }
    if (textdiff_next(&g_diff, &piece)) core_buf_put_str(into, core_str_from_cstr("(a piece behind the end)"));
    return answer;
}

textdiff_counts textdiff_kit_counts(void) {
    return textdiff_stat(&g_diff);
}

textdiff_counts textdiff_kit_marked(void) {
    return g_marked;
}

static void pass(core_str_t *rest, size_t length) {
    rest->ptr += length;
    rest->len -= length;
}

static core_str_t take(core_str_t *rest, size_t length) {
    core_str_t taken = {.ptr = rest->ptr, .len = length};
    pass(rest, length);
    return taken;
}

static bool take_line(core_str_t *rest, core_str_t *line) {
    size_t newline = core_str_find(*rest, core_str_from_cstr("\n"));
    if (rest->len == 0) return false;
    *line = take(rest, newline == CORE_NPOS ? rest->len : newline + 1u);
    return true;
}

static bool take_word(core_str_t *rest, const char *word) {
    core_str_t wanted = core_str_from_cstr(word);
    if (!core_str_starts_with(*rest, wanted)) return false;
    pass(rest, wanted.len);
    return true;
}

static bool take_number(core_str_t *rest, uint32_t *value) {
    static const char digits[] = "0123456789";
    size_t before = rest->len;
    *value = 0;
    while (rest->len > 0 && *value <= TEXTDIFF_LINES_MOST) {
        size_t digit = core_str_find(core_str_from_cstr(digits), (core_str_t){.ptr = rest->ptr, .len = 1});
        if (digit == CORE_NPOS) break;
        *value = *value * DECIMAL + (digit & UINT32_MAX);
        pass(rest, 1);
    }
    return rest->len < before;
}

static bool take_range(core_str_t *rest, side_range *range) {
    range->count = 1;
    if (!take_number(rest, &range->first)) return false;
    if (take_word(rest, ",") && !take_number(rest, &range->count)) return false;
    if (range->count == 0) return true;
    if (range->first == 0) return false;
    range->first--;
    return true;
}

static bool take_ranges(reader *now, side_range *old_range, side_range *new_range) {
    core_str_t head;
    if (!take_line(&now->patch, &head)) return false;
    if (!take_word(&head, "@@ -") || !take_range(&head, old_range)) return false;
    if (!take_word(&head, " +") || !take_range(&head, new_range) || !take_word(&head, " @@")) return false;
    return core_str_starts_with(head, core_str_from_cstr(" ")) || core_str_eq(head, core_str_from_cstr("\n"));
}

static bool copy_up_to(reader *now, uint32_t old_line) {
    core_str_t line;
    if (old_line < now->old_line) return false;
    while (now->old_line < old_line) {
        if (!take_line(&now->old_rest, &line)) return false;
        core_buf_put_str(now->into, line);
        now->old_line++;
        now->new_line++;
    }
    return true;
}

static bool take_signed_line(reader *now, char *sign, core_str_t *line) {
    if (!take_line(&now->patch, line)) return false;
    *sign = take(line, 1).ptr[0];
    if (*sign != ' ' && *sign != '+' && *sign != '-') return false;
    if (line->len == 0) return false;
    if (take_word(&now->patch, "\\ No newline at end of file\n")) line->len--;
    return line->len != 0;
}

static bool pass_old(reader *now, core_str_t line, uint32_t *left) {
    core_str_t old_line;
    if (*left == 0 || !take_line(&now->old_rest, &old_line) || !core_str_eq(line, old_line)) return false;
    now->old_line++;
    (*left)--;
    return true;
}

static bool write_new(reader *now, core_str_t line, uint32_t *left) {
    if (*left == 0) return false;
    core_buf_put_str(now->into, line);
    now->new_line++;
    (*left)--;
    return true;
}

static bool take_step(reader *now, uint32_t *old_left, uint32_t *new_left) {
    core_str_t line;
    char sign;
    if (!take_signed_line(now, &sign, &line)) return false;
    if (sign == '+') g_marked.added++;
    if (sign == '-') g_marked.removed++;
    if (sign != '+' && !pass_old(now, line, old_left)) return false;
    return sign == '-' || write_new(now, line, new_left);
}

static bool read_hunk(reader *now) {
    side_range old_range;
    side_range new_range;
    if (!take_ranges(now, &old_range, &new_range) || !copy_up_to(now, old_range.first)) return false;
    if (now->new_line != new_range.first) return false;
    while (old_range.count != 0 || new_range.count != 0) {
        if (!take_step(now, &old_range.count, &new_range.count)) return false;
    }
    return true;
}

bool textdiff_kit_apply(core_str_t old_text, core_str_t patch, core_buf_t *into) {
    reader now = {.old_rest = old_text, .patch = patch, .into = into};
    core_str_t line;
    g_marked = (textdiff_counts){0};
    if (patch.len != 0) {
        if (!take_line(&now.patch, &line) || !take_word(&line, "--- ")) return false;
        if (!take_line(&now.patch, &line) || !take_word(&line, "+++ ")) return false;
    }
    while (now.patch.len != 0) {
        if (!read_hunk(&now)) return false;
    }
    core_buf_put_str(into, now.old_rest);
    return !core_buf_overflow(into);
}

static uint32_t split(core_str_t text, core_str_t lines[TEXTDIFF_KIT_LINES]) {
    uint32_t count = 0;
    while (count < TEXTDIFF_KIT_LINES && take_line(&text, &lines[count])) count++;
    return count;
}

uint32_t textdiff_kit_smallest(core_str_t old_text, core_str_t new_text) {
    static core_str_t old_lines[TEXTDIFF_KIT_LINES];
    static core_str_t new_lines[TEXTDIFF_KIT_LINES];
    static uint32_t common[TEXTDIFF_KIT_LINES + 1][TEXTDIFF_KIT_LINES + 1];
    uint32_t old_count = split(old_text, old_lines);
    uint32_t new_count = split(new_text, new_lines);
    for (uint32_t row = 1; row <= old_count; row++) {
        for (uint32_t place = 1; place <= new_count; place++) {
            uint32_t above = common[row - 1u][place];
            uint32_t beside = common[row][place - 1u];
            common[row][place] = above > beside ? above : beside;
            if (core_str_eq(old_lines[row - 1u], new_lines[place - 1u])) common[row][place] = common[row - 1u][place - 1u] + 1u;
        }
    }
    return old_count + new_count - 2u * common[old_count][new_count];
}
