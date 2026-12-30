#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/parse.h"
#include "lib/base/core/str.h"
#include "lib/ds/guardfiles/src/guardfiles_internal.h"

typedef struct guardfiles_columns {
    core_str_t rest;
    bool more;
} guardfiles_columns;

static const core_str_t tab = {"\t", 1};

static bool take(guardfiles_columns *columns, core_str_t *column) {
    *column = (core_str_t){columns->rest.ptr, 0};
    if (!columns->more) return false;
    columns->more = core_str_split_once(columns->rest, tab, column, &columns->rest);
    return true;
}

static bool in_mask(uint32_t mask, uint32_t column) {
    return column <= GUARDFILES_COLUMNS && (mask & (1U << (column - 1))) != 0;
}

static bool column_of(core_str_t line, uint32_t wanted, core_str_t *column) {
    guardfiles_columns columns = {line, true};
    for (uint32_t index = 1; index < wanted; index++) {
        if (!take(&columns, column)) return false;
    }
    return take(&columns, column);
}

static bool ends_in_words(const guardfiles_rule *rule, core_str_t line) {
    uint32_t count = 1;
    for (size_t index = 0; index < line.len; index++) count += line.ptr[index] == '\t' ? 1U : 0U;
    return in_mask(rule->words, count);
}

static size_t last_number(const guardfiles_rule *rule, core_str_t line) {
    size_t at = line.len;
    if (rule->way != GUARDFILES_LINES_OPEN || rule->numbers != 0 || ends_in_words(rule, line)) return line.len;
    while (at > 0 && guardfiles_digit(line.ptr[at - 1])) at--;
    return at == 0 || guardfiles_blank(line.ptr[at - 1]) || line.ptr[at - 1] == '=' ? at : line.len;
}

static bool number_of(const guardfiles_rule *rule, core_str_t line, uint32_t column, uint64_t *number) {
    core_str_t text;
    size_t at = last_number(rule, line);
    if (rule->numbers != 0) return column_of(line, column, &text) && core_parse_u64(text, number);
    *number = 0;
    return at == line.len || core_parse_u64((core_str_t){line.ptr + at, line.len - at}, number);
}

static bool counts(const guardfiles_rule *rule, uint32_t column) {
    return rule->numbers == 0 ? column == 1 : in_mask(rule->numbers, column);
}

static bool numbers_are_good(const guardfiles_rule *rule, core_str_t line) {
    uint64_t number;
    for (uint32_t column = 1; column <= GUARDFILES_COLUMNS; column++) {
        if (counts(rule, column) && !number_of(rule, line, column, &number)) return false;
    }
    return true;
}

void guardfiles_read_lines(guardfiles_side *side, const guardfiles_rule *rule) {
    guardfiles_row line;
    uint32_t place = 0;
    while (!side->broken && guardfiles_next_line(side->bytes, side->size, &place, &line)) {
        guardfiles_push(side, line);
        if (!numbers_are_good(rule, (core_str_t){side->bytes + line.at, line.size})) side->broken = true;
    }
}

static int32_t columns_order(uint32_t skipped, core_str_t left, core_str_t right) {
    guardfiles_columns lefts = {left, true};
    guardfiles_columns rights = {right, true};
    for (uint32_t column = 1; lefts.more || rights.more; column++) {
        bool left_there = take(&lefts, &left);
        bool right_there = take(&rights, &right);
        int32_t order = guardfiles_text_order(left, right);
        if (in_mask(skipped, column)) continue;
        if (left_there != right_there) return left_there ? 1 : -1;
        if (order != 0) return order;
    }
    return 0;
}

int32_t guardfiles_line_order(const guardfiles_rule *rule, guardfiles_item left, guardfiles_item right) {
    core_str_t left_line = guardfiles_text_of(left);
    core_str_t right_line = guardfiles_text_of(right);
    size_t left_size = last_number(rule, left_line);
    size_t right_size = last_number(rule, right_line);
    bool left_counts = left_size != left_line.len;
    bool right_counts = right_size != right_line.len;
    if (left_counts != right_counts) return left_counts ? 1 : -1;
    left_line.len = left_size;
    right_line.len = right_size;
    return columns_order(rule->numbers | rule->words, left_line, right_line);
}

static int32_t one_number_order(const guardfiles_rule *rule, uint32_t column, guardfiles_item left, guardfiles_item right) {
    uint64_t left_number = 0;
    uint64_t right_number = 0;
    if (!counts(rule, column)) return 0;
    if (!number_of(rule, guardfiles_text_of(left), column, &left_number)) return 0;
    if (!number_of(rule, guardfiles_text_of(right), column, &right_number)) return 0;
    return (left_number > right_number) - (left_number < right_number);
}

int32_t guardfiles_line_number_order(const guardfiles_rule *rule, guardfiles_item left, guardfiles_item right) {
    int32_t order = 0;
    for (uint32_t column = 1; order == 0 && column <= GUARDFILES_COLUMNS; column++) {
        order = one_number_order(rule, column, right, left);
    }
    return order;
}

guardfiles_answer guardfiles_new_line(const guardfiles_rule *rule, guardfiles_item item) {
    guardfiles_columns columns = {guardfiles_text_of(item), true};
    core_str_t column;
    if (rule->way == GUARDFILES_LINES_OPEN) return GUARDFILES_LOOSER;
    if (rule->looser == 0) return GUARDFILES_STRICTER;
    for (uint32_t index = 1; take(&columns, &column); index++) {
        if (!in_mask(rule->looser, index)) continue;
        return guardfiles_times_in(rule->looser_words, column) == 0 ? GUARDFILES_STRICTER : GUARDFILES_LOOSER;
    }
    return GUARDFILES_NOT_KNOWN;
}

guardfiles_answer guardfiles_line_pair(const guardfiles_rule *rule, guardfiles_item before, guardfiles_item after) {
    guardfiles_answer answer = GUARDFILES_EQUAL;
    for (uint32_t column = 1; column <= GUARDFILES_COLUMNS; column++) {
        int32_t order = one_number_order(rule, column, after, before);
        if (order > 0) return GUARDFILES_LOOSER;
        if (order < 0) answer = GUARDFILES_STRICTER;
    }
    return answer;
}
