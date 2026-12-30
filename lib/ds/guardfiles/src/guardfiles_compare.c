#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/guardfiles/src/guardfiles_internal.h"

enum { HEAP_ARITY = 2 };

static bool is_lines(const guardfiles_rule *rule) {
    return rule->way == GUARDFILES_LINES_OPEN || rule->way == GUARDFILES_LINES_SHUT;
}

static int32_t same_thing(const guardfiles_rule *rule, guardfiles_item left, guardfiles_item right) {
    if (is_lines(rule)) return guardfiles_line_order(rule, left, right);
    if (rule->way == GUARDFILES_TOML_LISTS) return guardfiles_toml_order(left, right);
    return guardfiles_name_order(left, right);
}

static int32_t row_order(const guardfiles_rule *rule, const guardfiles_side *side, const guardfiles_row *left, const guardfiles_row *right) {
    guardfiles_item left_item = {side, left};
    guardfiles_item right_item = {side, right};
    int32_t order = same_thing(rule, left_item, right_item);
    return order == 0 && is_lines(rule) ? guardfiles_line_number_order(rule, left_item, right_item) : order;
}

static void swap(guardfiles_row *left, guardfiles_row *right) {
    guardfiles_row kept = *left;
    *left = *right;
    *right = kept;
}

static void sink(const guardfiles_rule *rule, guardfiles_side *side, uint32_t root, uint32_t count) {
    guardfiles_row *rows = side->rows;
    uint32_t child = HEAP_ARITY * root + 1;
    while (child < count) {
        if (child + 1 < count && row_order(rule, side, &rows[child], &rows[child + 1]) < 0) child++;
        if (row_order(rule, side, &rows[root], &rows[child]) >= 0) return;
        swap(&rows[root], &rows[child]);
        root = child;
        child = HEAP_ARITY * root + 1;
    }
}

static void sort(const guardfiles_rule *rule, guardfiles_side *side) {
    for (uint32_t root = side->row_count / HEAP_ARITY; root > 0; root--) sink(rule, side, root - 1, side->row_count);
    for (uint32_t last = side->row_count; last > 1; last--) {
        swap(&side->rows[0], &side->rows[last - 1]);
        sink(rule, side, 0, last - 1);
    }
}

static bool may_stand_twice(const guardfiles_rule *rule, const guardfiles_row *row) {
    return is_lines(rule) || (rule->way == GUARDFILES_TOML_LISTS && row->kind == GUARDFILES_ENTRY);
}

static void read_side(const guardfiles_rule *rule, guardfiles_side *side) {
    if (is_lines(rule)) guardfiles_read_lines(side, rule);
    else if (rule->way == GUARDFILES_TOML_LISTS) guardfiles_read_toml(side);
    else guardfiles_read_numbers(side);
    if (side->broken) return;
    sort(rule, side);
    for (uint32_t index = 1; index < side->row_count; index++) {
        const guardfiles_row *row = &side->rows[index];
        if (!may_stand_twice(rule, row) && row_order(rule, side, row - 1, row) == 0) side->broken = true;
    }
}

static guardfiles_answer single(const guardfiles_rule *rule, guardfiles_item item, bool added) {
    if (rule->way == GUARDFILES_TOML_LISTS) return guardfiles_toml_single(rule, item, added);
    if (!is_lines(rule)) return GUARDFILES_NOT_KNOWN;
    if (added) return guardfiles_new_line(rule, item);
    return rule->way == GUARDFILES_LINES_OPEN ? GUARDFILES_STRICTER : GUARDFILES_LOOSER;
}

static guardfiles_answer pair(const guardfiles_rule *rule, guardfiles_item before, guardfiles_item after) {
    if (rule->way == GUARDFILES_LINES_OPEN) return guardfiles_line_pair(rule, before, after);
    if (is_lines(rule) || rule->way == GUARDFILES_TOML_LISTS) return GUARDFILES_EQUAL;
    return guardfiles_number_pair(rule, before, after);
}

static int32_t next_order(const guardfiles_space *space, const guardfiles_rule *rule, guardfiles_item before, guardfiles_item after) {
    if (before.row == space->before.rows + space->before.row_count) return 1;
    if (after.row == space->after.rows + space->after.row_count) return -1;
    return same_thing(rule, before, after);
}

static guardfiles_answer walk(const guardfiles_space *space, const guardfiles_rule *rule) {
    guardfiles_item before = {&space->before, space->before.rows};
    guardfiles_item after = {&space->after, space->after.rows};
    const guardfiles_row *before_end = before.row + space->before.row_count;
    const guardfiles_row *after_end = after.row + space->after.row_count;
    guardfiles_answer worst = GUARDFILES_EQUAL;
    while (worst != GUARDFILES_NOT_KNOWN && (before.row < before_end || after.row < after_end)) {
        int32_t order = next_order(space, rule, before, after);
        guardfiles_answer answer = order == 0 ? pair(rule, before, after) : single(rule, order < 0 ? before : after, order > 0);
        if (order <= 0) before.row++;
        if (order >= 0) after.row++;
        if (answer > worst) worst = answer;
    }
    return worst;
}

guardfiles_answer guardfiles_compare(guardfiles_space *space, const guardfiles_rule *rule) {
    read_side(rule, &space->before);
    read_side(rule, &space->after);
    return space->before.broken || space->after.broken ? GUARDFILES_NOT_KNOWN : walk(space, rule);
}
