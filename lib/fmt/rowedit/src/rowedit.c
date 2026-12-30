#include "lib/fmt/rowedit/rowedit.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/rowedit/src/rowedit_plan.h"

enum { ROWEDIT_HAS_KEY = 1u, ROWEDIT_HAS_OLD = 2u, ROWEDIT_HAS_NEW = 4u };

enum { ROWEDIT_BREAK_BEFORE, ROWEDIT_NEW_ROW, ROWEDIT_BREAK_BEHIND };

core_str_t rowedit_part(core_str_t text, size_t from, size_t to) {
    return from < to ? (core_str_t){text.ptr + from, to - from} : (core_str_t){NULL, 0u};
}

bool rowedit_stands_at(core_str_t text, size_t place, core_str_t wanted) {
    return place <= text.len && wanted.len <= text.len - place &&
           (wanted.len == 0u || memcmp(text.ptr + place, wanted.ptr, wanted.len) == 0);
}

size_t rowedit_back(core_str_t text, size_t from, size_t to) {
    while (from > to && (text.ptr[from - 1u] == ' ' || text.ptr[from - 1u] == '\t')) {
        from--;
    }
    return from;
}

size_t rowedit_forward(core_str_t text, size_t from) {
    while (from < text.len && (text.ptr[from] == ' ' || text.ptr[from] == '\t')) {
        from++;
    }
    return from;
}

static bool rowedit_whole_lines(core_str_t text, size_t place, core_str_t lines) {
    size_t end = place + lines.len;
    return rowedit_stands_at(text, place, lines) && (place == 0u || text.ptr[place - 1u] == '\n') &&
           (end == text.len || text.ptr[end] == '\n');
}

static size_t rowedit_count_lines(core_str_t text, core_str_t lines, size_t *place) {
    size_t count = 0;
    for (size_t at = 0; at < text.len; at++) {
        if (rowedit_whole_lines(text, at, lines)) {
            *place = at;
            count++;
        }
    }
    return count;
}

static rowedit_answer rowedit_plan_end(core_str_t text, const rowedit_row *row, rowedit_plan *plan) {
    size_t count = rowedit_count_lines(text, row->new_text, &plan->from);
    if (count > 0u) {
        return (rowedit_answer){ROWEDIT_SAME, count};
    }
    plan->from = text.len;
    plan->to = text.len;
    plan->piece[ROWEDIT_BREAK_BEFORE] = core_str_from_cstr(text.len == 0u || text.ptr[text.len - 1u] == '\n' ? "" : "\n");
    plan->piece[ROWEDIT_NEW_ROW] = row->new_text;
    plan->piece[ROWEDIT_BREAK_BEHIND] = core_str_from_cstr("\n");
    return (rowedit_answer){ROWEDIT_CHANGED, 0u};
}

static rowedit_answer rowedit_plan_drop(core_str_t text, const rowedit_row *row, rowedit_plan *plan) {
    size_t count = rowedit_count_lines(text, row->old_text, &plan->from);
    if (count != 1u) {
        return (rowedit_answer){count == 0u ? ROWEDIT_SAME : ROWEDIT_NOT_ONCE, count};
    }
    plan->to = plan->from + row->old_text.len;
    plan->to += plan->to < text.len ? 1u : 0u;
    return (rowedit_answer){ROWEDIT_CHANGED, count};
}

static bool rowedit_is_swapped(core_str_t text, size_t place, const rowedit_row *row) {
    for (size_t inside = 0; inside < row->new_text.len && inside <= place; inside++) {
        if (rowedit_stands_at(row->new_text, inside, row->old_text) &&
            rowedit_stands_at(text, place - inside, row->new_text)) {
            return true;
        }
    }
    return false;
}

static rowedit_answer rowedit_plan_swap(core_str_t text, const rowedit_row *row, rowedit_plan *plan) {
    size_t count = 0;
    size_t swapped = 0;
    for (size_t at = 0; at < text.len; at++) {
        if (rowedit_stands_at(text, at, row->old_text)) {
            plan->from = at;
            count++;
            swapped += rowedit_is_swapped(text, at, row) ? 1u : 0u;
        }
    }
    if (count == swapped && core_str_find(text, row->new_text) != CORE_NPOS) {
        return (rowedit_answer){ROWEDIT_SAME, count};
    }
    plan->to = plan->from + row->old_text.len;
    plan->piece[0] = row->new_text;
    return (rowedit_answer){count == 1u ? ROWEDIT_CHANGED : ROWEDIT_NOT_ONCE, count};
}

static bool rowedit_lines_valid(core_str_t lines) {
    return lines.ptr[0] != '\n' && lines.ptr[lines.len - 1u] != '\n';
}

static bool rowedit_key_valid(core_str_t key) {
    static const char plain[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-";
    for (size_t place = 0; place < key.len; place++) {
        if (memchr(plain, key.ptr[place], sizeof plain - 1u) == NULL) {
            return false;
        }
    }
    return true;
}

static bool rowedit_fields_valid(const rowedit_row *row) {
    uint32_t key = row->key.len > 0u ? ROWEDIT_HAS_KEY : 0u;
    uint32_t old_text = row->old_text.len > 0u ? ROWEDIT_HAS_OLD : 0u;
    uint32_t given = (row->new_text.len > 0u ? ROWEDIT_HAS_NEW : 0u) | old_text;
    switch (row->kind) {
        case ROWEDIT_END: return (given | key) == ROWEDIT_HAS_NEW;
        case ROWEDIT_LIST: return (given | key) == (ROWEDIT_HAS_NEW | ROWEDIT_HAS_KEY);
        case ROWEDIT_SWAP: return (given | key) == (ROWEDIT_HAS_NEW | ROWEDIT_HAS_OLD);
        case ROWEDIT_DROP: return given == ROWEDIT_HAS_OLD;
        default: return false;
    }
}

static bool rowedit_row_valid(const rowedit_row *row) {
    core_str_t said = row->kind == ROWEDIT_DROP ? row->old_text : row->new_text;
    if (!rowedit_fields_valid(row)) {
        return false;
    }
    if (row->key.len > 0u) {
        return rowedit_key_valid(row->key) && rowedit_element_valid(said);
    }
    return row->kind == ROWEDIT_SWAP || rowedit_lines_valid(said);
}

static rowedit_answer rowedit_look(core_str_t text, const rowedit_row *row, rowedit_plan *plan) {
    if (row->key.len > 0u) {
        return rowedit_plan_list(text, row, plan);
    }
    if (row->kind == ROWEDIT_SWAP) {
        return rowedit_plan_swap(text, row, plan);
    }
    return row->kind == ROWEDIT_END ? rowedit_plan_end(text, row, plan) : rowedit_plan_drop(text, row, plan);
}

static bool rowedit_write(core_buf_t *into, core_str_t text, const rowedit_plan *plan) {
    core_buf_put_str(into, rowedit_part(text, 0u, plan->from));
    for (size_t place = 0; place < ROWEDIT_PIECES; place++) {
        core_buf_put_str(into, plan->piece[place]);
    }
    core_buf_put_str(into, rowedit_part(text, plan->to, text.len));
    return !core_buf_overflow(into);
}

static bool rowedit_is_done(const core_buf_t *into, size_t before, const rowedit_row *row) {
    rowedit_plan again = {0};
    core_str_t written = rowedit_part(core_buf_str(into), before, core_buf_len(into));
    return rowedit_look(written, row, &again).code == ROWEDIT_SAME;
}

static rowedit_code rowedit_put(core_buf_t *into, core_str_t text, const rowedit_row *row, const rowedit_plan *plan) {
    core_buf_t before = *into;
    rowedit_code code = ROWEDIT_CHANGED;
    if (!rowedit_write(into, text, plan)) {
        code = ROWEDIT_NO_ROOM;
    } else if (!rowedit_is_done(into, core_buf_len(&before), row)) {
        code = ROWEDIT_AGAIN;
    }
    if (code != ROWEDIT_CHANGED) {
        core_buf_truncate(into, core_buf_len(&before));
        *into = before;
    }
    return code;
}

rowedit_answer rowedit_apply(core_buf_t *into, core_str_t text, const rowedit_row *row) {
    rowedit_plan plan = {0};
    rowedit_answer answer = {ROWEDIT_BAD_ROW, 0u};
    rowedit_code code;
    if (into == NULL || row == NULL || !rowedit_row_valid(row)) {
        return answer;
    }
    answer = rowedit_look(text, row, &plan);
    if (answer.code == ROWEDIT_SAME) {
        plan = (rowedit_plan){0};
    } else if (answer.code != ROWEDIT_CHANGED) {
        return answer;
    }
    code = rowedit_put(into, text, row, &plan);
    answer.code = code == ROWEDIT_CHANGED ? answer.code : code;
    return answer;
}
