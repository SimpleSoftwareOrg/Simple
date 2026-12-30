#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/textdiff/src/textdiff_internal.h"
#include "lib/fmt/textdiff/textdiff.h"

typedef struct walk_step {
    uint32_t start;
    bool is_down;
} walk_step;

typedef struct walk_end {
    uint32_t sum;
    uint32_t edits;
    uint32_t place;
} walk_end;

enum { TRIANGLE_DIVISOR = 2 };

static uint32_t row_start(uint32_t edits) {
    return edits * (edits + 1u) / TRIANGLE_DIVISOR;
}

static walk_step came_from(const textdiff *diff, uint32_t edits, uint32_t place) {
    const uint32_t *before;
    uint32_t down;
    uint32_t right;
    if (edits == 0) return (walk_step){0, false};
    before = &diff->walk[row_start(edits - 1u)];
    down = place < edits ? before[place] : 0;
    right = place > 0 ? before[place - 1u] + 1u : 0;
    if (place == 0 || (place < edits && down >= right)) return (walk_step){down, true};
    return (walk_step){right, false};
}

static bool is_same_kind(const textdiff *diff, uint32_t old_place, uint32_t new_place) {
    const textdiff_side *old_side = &diff->old_side;
    const textdiff_side *new_side = &diff->new_side;
    if (old_place >= old_side->kept_count || new_place >= new_side->kept_count) return false;
    return old_side->kinds[old_side->kept[old_place]] == new_side->kinds[new_side->kept[new_place]];
}

enum { DIAGONAL_STEP = 2 };

static void take_cell(textdiff *diff, uint32_t edits, uint32_t place, walk_end *best) {
    uint32_t old_place = came_from(diff, edits, place).start;
    uint32_t new_place = old_place + edits - DIAGONAL_STEP * place;
    while (is_same_kind(diff, old_place, new_place)) {
        old_place++;
        new_place++;
    }
    diff->walk[row_start(edits) + place] = old_place;
    if (old_place > diff->old_side.kept_count || new_place > diff->new_side.kept_count) return;
    if (old_place + new_place <= best->sum) return;
    *best = (walk_end){.sum = old_place + new_place, .edits = edits, .place = place};
}

static void go_back(textdiff *diff, const walk_end *end) {
    uint32_t edits = end->edits;
    uint32_t place = end->place;
    uint32_t old_place = diff->walk[row_start(edits) + place];
    for (;;) {
        walk_step step = came_from(diff, edits, place);
        while (old_place > step.start) {
            old_place--;
            diff->old_side.changed[diff->old_side.kept[old_place]] = false;
            diff->new_side.changed[diff->new_side.kept[old_place + edits - DIAGONAL_STEP * place]] = false;
        }
        if (edits == 0) return;
        edits--;
        if (!step.is_down) place--;
        old_place = diff->walk[row_start(edits) + place];
    }
}

static void walk_kinds(textdiff *diff) {
    uint32_t whole = diff->old_side.kept_count + diff->new_side.kept_count;
    walk_end best = {0};
    for (uint32_t edits = 0; edits <= TEXTDIFF_EDITS_MOST && best.sum < whole; edits++) {
        for (uint32_t place = 0; place <= edits; place++) take_cell(diff, edits, place, &best);
    }
    go_back(diff, &best);
}

static bool same_line(const textdiff *diff, uint32_t old_line, uint32_t new_line) {
    return core_str_eq(textdiff_line(&diff->old_side, old_line), textdiff_line(&diff->new_side, new_line));
}

static uint32_t marked(const textdiff_side *side) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < side->count; index++) count += side->changed[index] ? 1u : 0u;
    return count;
}

void textdiff_compare(textdiff *diff) {
    textdiff_side *old_side = &diff->old_side;
    textdiff_side *new_side = &diff->new_side;
    uint32_t most = textdiff_smaller(old_side->count, new_side->count);
    uint32_t front = 0;
    uint32_t back = 0;
    while (front < most && same_line(diff, front, front)) front++;
    while (back < most - front && same_line(diff, old_side->count - 1u - back, new_side->count - 1u - back)) back++;
    textdiff_find_kinds(diff, front, back);
    if (old_side->kept_count != 0) walk_kinds(diff);
    textdiff_settle(old_side, new_side);
    textdiff_settle(new_side, old_side);
    diff->counts = (textdiff_counts){.added = marked(new_side), .removed = marked(old_side)};
}
