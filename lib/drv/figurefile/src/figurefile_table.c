#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/figurefile/figurefile.h"

static const core_str_t figurefile_tab = {.ptr = "\t", .len = 1};
static const core_str_t figurefile_end = {.ptr = "\n", .len = 1};

static uint32_t figurefile_count(core_str_t text, char sign) {
    uint32_t count = 0;
    for (size_t place = 0; place < text.len; place++) count += text.ptr[place] == sign ? 1u : 0u;
    return count;
}

static bool figurefile_control(char sign) {
    uint8_t byte;
    memcpy(&byte, &sign, 1);
    if (byte == '\t') return false;
    return byte < 0x20u || byte == 0x7fu;
}

static bool figurefile_has_control(core_str_t line) {
    for (size_t place = 0; place < line.len; place++) {
        if (figurefile_control(line.ptr[place])) return true;
    }
    return false;
}

static core_str_t figurefile_cell_of(core_str_t line, uint32_t column) {
    core_str_t cell = {.ptr = NULL, .len = 0};
    core_str_t rest = line;
    bool more = true;
    for (uint32_t place = 0; place <= column; place++) {
        if (!more) return (core_str_t){.ptr = NULL, .len = 0};
        more = core_str_split_once(rest, figurefile_tab, &cell, &rest);
    }
    return cell;
}

static bool figurefile_head_name_fits(core_str_t head, uint32_t column) {
    core_str_t name = figurefile_cell_of(head, column);
    if (name.len == 0) return false;
    for (uint32_t earlier = 0; earlier < column; earlier++) {
        if (core_str_eq(name, figurefile_cell_of(head, earlier))) return false;
    }
    return true;
}

static figurefile_refusal figurefile_judge_head(core_str_t head) {
    uint32_t columns = figurefile_count(head, '\t') + 1u;
    if (columns > FIGUREFILE_COLUMNS) return FIGUREFILE_MANY_COLUMNS;
    for (uint32_t column = 0; column < columns; column++) {
        if (!figurefile_head_name_fits(head, column)) return FIGUREFILE_BAD_HEAD;
    }
    return FIGUREFILE_FINE;
}

static figurefile_refusal figurefile_judge_line(const figurefile_table *table, core_str_t line, uint32_t number) {
    if (number > FIGUREFILE_ROWS + 1u) return FIGUREFILE_MANY_ROWS;
    if (line.len > FIGUREFILE_LINE_BYTES) return FIGUREFILE_LONG_LINE;
    if (figurefile_has_control(line)) return FIGUREFILE_BAD_BYTE;
    if (number == 1u) return figurefile_judge_head(line);
    return figurefile_count(line, '\t') + 1u == table->columns ? FIGUREFILE_FINE : FIGUREFILE_OTHER_COLUMNS;
}

static figurefile_fault figurefile_read_lines(core_str_t text, figurefile_table *table) {
    core_str_t rest = text;
    uint32_t number = 0;
    while (rest.len > 0) {
        core_str_t line = {.ptr = NULL, .len = 0};
        figurefile_refusal refusal;
        (void)core_str_split_once(rest, figurefile_end, &line, &rest);
        number++;
        refusal = figurefile_judge_line(table, line, number);
        if (refusal != FIGUREFILE_FINE) return (figurefile_fault){.refusal = refusal, .line = number};
        table->line[number - 1u] = line;
        if (number == 1u) table->columns = figurefile_count(line, '\t') + 1u;
    }
    table->rows = number - 1u;
    return (figurefile_fault){.refusal = FIGUREFILE_FINE, .line = 0};
}

figurefile_fault figurefile_read(core_str_t text, figurefile_table *table) {
    figurefile_fault fault;
    table->columns = 0;
    table->rows = 0;
    if (text.len > FIGUREFILE_BYTES) return (figurefile_fault){.refusal = FIGUREFILE_TOO_BIG, .line = 0};
    if (text.len == 0) return (figurefile_fault){.refusal = FIGUREFILE_NO_HEAD, .line = 1};
    if (text.ptr[text.len - 1u] != '\n')
        return (figurefile_fault){.refusal = FIGUREFILE_HALF_LINE, .line = figurefile_count(text, '\n') + 1u};
    fault = figurefile_read_lines(text, table);
    if (fault.refusal != FIGUREFILE_FINE) table->columns = 0;
    return fault;
}

core_str_t figurefile_cell(const figurefile_table *table, uint32_t row, uint32_t column) {
    if (row >= table->rows || column >= table->columns) return (core_str_t){.ptr = NULL, .len = 0};
    return figurefile_cell_of(table->line[row + 1u], column);
}

uint32_t figurefile_column(const figurefile_table *table, core_str_t name) {
    for (uint32_t column = 0; column < table->columns; column++) {
        if (core_str_eq(name, figurefile_cell_of(table->line[0], column))) return column;
    }
    return FIGUREFILE_NO_COLUMN;
}
