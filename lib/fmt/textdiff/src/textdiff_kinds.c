#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/str.h"
#include "lib/fmt/textdiff/src/textdiff_internal.h"
#include "lib/fmt/textdiff/textdiff.h"

typedef struct sort_run {
    const uint32_t *from;
    uint32_t *into;
    uint32_t start;
    uint32_t middle;
    uint32_t end;
} sort_run;

static core_str_t line_of(const textdiff *diff, uint32_t number) {
    if (number < TEXTDIFF_LINES_MOST) return textdiff_line(&diff->old_side, number);
    return textdiff_line(&diff->new_side, number - TEXTDIFF_LINES_MOST);
}

static bool is_before(const textdiff *diff, uint32_t number, uint32_t other_number) {
    core_str_t line = line_of(diff, number);
    core_str_t other = line_of(diff, other_number);
    int order = memcmp(line.ptr, other.ptr, line.len < other.len ? line.len : other.len);
    return order != 0 ? order < 0 : line.len < other.len;
}

static void merge(const textdiff *diff, const sort_run *run) {
    uint32_t left = run->start;
    uint32_t right = run->middle;
    for (uint32_t place = run->start; place < run->end; place++) {
        bool take_left = right == run->end || (left < run->middle && !is_before(diff, run->from[right], run->from[left]));
        run->into[place] = take_left ? run->from[left] : run->from[right];
        if (take_left) left++;
        else right++;
    }
}

enum { MERGE_WAYS = 2 };

static const uint32_t *sort(textdiff *diff, uint32_t count) {
    uint32_t *from = diff->order;
    uint32_t *into = diff->spare;
    for (uint32_t width = 1; width < count; width *= MERGE_WAYS) {
        uint32_t *swapped = from;
        uint32_t pair = MERGE_WAYS * width;
        for (uint32_t start = 0; start < count; start += pair) {
            sort_run run = {.from = from, .into = into, .start = start};
            run.middle = textdiff_smaller(start + width, count);
            run.end = textdiff_smaller(start + pair, count);
            merge(diff, &run);
        }
        from = into;
        into = swapped;
    }
    return from;
}

static uint32_t mark_changed(textdiff *diff, uint32_t front, uint32_t back) {
    uint32_t count = 0;
    for (uint32_t index = front; index < diff->old_side.count - back; index++) {
        diff->old_side.changed[index] = true;
        diff->order[count] = index;
        count++;
    }
    for (uint32_t index = front; index < diff->new_side.count - back; index++) {
        diff->new_side.changed[index] = true;
        diff->order[count] = TEXTDIFF_LINES_MOST + index;
        count++;
    }
    return count;
}

static void set_kind(textdiff *diff, uint32_t number, uint32_t kind) {
    if (number < TEXTDIFF_LINES_MOST) diff->old_side.kinds[number] = kind;
    else diff->new_side.kinds[number - TEXTDIFF_LINES_MOST] = kind;
}

static uint32_t group_end(const textdiff *diff, const uint32_t *sorted, uint32_t first, uint32_t count) {
    uint32_t end = first + 1u;
    while (end < count && !is_before(diff, sorted[first], sorted[end])) end++;
    return end;
}

static void number_groups(textdiff *diff, const uint32_t *sorted, uint32_t count) {
    uint32_t first = 0;
    while (first < count) {
        uint32_t end = group_end(diff, sorted, first, count);
        bool shared = sorted[first] < TEXTDIFF_LINES_MOST && sorted[end - 1u] >= TEXTDIFF_LINES_MOST;
        for (uint32_t place = first; place < end; place++) set_kind(diff, sorted[place], shared ? first + 1u : 0);
        first = end;
    }
}

static void keep_shared(textdiff_side *side, uint32_t front, uint32_t back) {
    for (uint32_t index = front; index < side->count - back; index++) {
        if (side->kinds[index] == 0) continue;
        side->kept[side->kept_count] = index;
        side->kept_count++;
    }
}

void textdiff_find_kinds(textdiff *diff, uint32_t front, uint32_t back) {
    uint32_t count = mark_changed(diff, front, back);
    number_groups(diff, sort(diff, count), count);
    keep_shared(&diff->old_side, front, back);
    keep_shared(&diff->new_side, front, back);
}
