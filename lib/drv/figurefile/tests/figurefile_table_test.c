#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/figurefile/figurefile.h"

static figurefile_table parsed;
static char buffer[FIGUREFILE_BYTES + 16];

static figurefile_fault read_cstr(const char *text) {
    return figurefile_read(core_str_from_cstr(text), &parsed);
}

static size_t write_columns(uint32_t columns) {
    size_t used = 0;
    for (uint32_t column = 0; column < columns; column++) {
        if (column > 0u) buffer[used++] = '\t';
        used += (size_t)snprintf(buffer + used, sizeof buffer - used, "c%02u", column);
    }
    buffer[used++] = '\n';
    return used;
}

static size_t write_rows(uint32_t rows) {
    size_t used = 2u;
    memcpy(buffer, "a\n", 2u);
    for (uint32_t row = 0; row < rows; row++) {
        memcpy(buffer + used, "x\n", 2u);
        used += 2u;
    }
    return used;
}

static size_t write_exact_bytes(size_t last_row_bytes) {
    size_t used = 2u;
    memcpy(buffer, "a\n", 2u);
    for (uint32_t row = 0; row < 15u; row++) {
        memset(buffer + used, 'x', FIGUREFILE_LINE_BYTES);
        used += FIGUREFILE_LINE_BYTES;
        buffer[used++] = '\n';
    }
    memset(buffer + used, 'x', last_row_bytes);
    used += last_row_bytes;
    buffer[used++] = '\n';
    return used;
}

static void check_fault(ctest_t *test, const char *text, figurefile_refusal refusal, uint32_t line) {
    figurefile_fault fault = read_cstr(text);
    CHECK_EQ_U64(test, (uint64_t)fault.refusal, (uint64_t)refusal);
    CHECK_EQ_U64(test, fault.line, line);
    CHECK_EQ_U64(test, parsed.rows, 0u);
    CHECK_EQ_U64(test, parsed.columns, 0u);
}

static void check_bad_heads_and_rows(ctest_t *test) {
    check_fault(test, "", FIGUREFILE_NO_HEAD, 1u);
    check_fault(test, "a", FIGUREFILE_HALF_LINE, 1u);
    check_fault(test, "a\nb", FIGUREFILE_HALF_LINE, 2u);
    check_fault(test, "\n", FIGUREFILE_BAD_HEAD, 1u);
    check_fault(test, "a\t\n", FIGUREFILE_BAD_HEAD, 1u);
    check_fault(test, "a\ta\n", FIGUREFILE_BAD_HEAD, 1u);
    check_fault(test, "a\tb\n1\n", FIGUREFILE_OTHER_COLUMNS, 2u);
    check_fault(test, "a\tb\n1\t2\t3\n", FIGUREFILE_OTHER_COLUMNS, 2u);
    check_fault(test, "a\tb\n\n", FIGUREFILE_OTHER_COLUMNS, 2u);
    check_fault(test, "a\x7f\n", FIGUREFILE_BAD_BYTE, 1u);
}

static void t_heads_and_rows(ctest_t *test) {
    figurefile_fault fault;
    core_str_t cell;
    check_bad_heads_and_rows(test);
    fault = read_cstr("a\n");
    CHECK_EQ_U64(test, (uint64_t)fault.refusal, (uint64_t)FIGUREFILE_FINE);
    CHECK(test, parsed.columns == 1u && parsed.rows == 0u);
    fault = read_cstr("a\tb\n1\t2\n");
    CHECK_EQ_U64(test, (uint64_t)fault.refusal, (uint64_t)FIGUREFILE_FINE);
    CHECK(test, parsed.columns == 2u && parsed.rows == 1u);
    fault = read_cstr("a\n\n");
    CHECK_EQ_U64(test, (uint64_t)fault.refusal, (uint64_t)FIGUREFILE_FINE);
    CHECK(test, parsed.columns == 1u && parsed.rows == 1u);
    cell = figurefile_cell(&parsed, 0u, 0u);
    CHECK(test, cell.ptr != NULL && cell.len == 0u);
    fault = read_cstr("a\n\xc3\xa9\n");
    CHECK_EQ_U64(test, (uint64_t)fault.refusal, (uint64_t)FIGUREFILE_FINE);
}

static void check_line_and_size_limits(ctest_t *test) {
    size_t length;
    figurefile_fault fault;
    memcpy(buffer, "a\n", 2u);
    memset(buffer + 2u, 'x', FIGUREFILE_LINE_BYTES);
    buffer[2u + FIGUREFILE_LINE_BYTES] = '\n';
    fault = figurefile_read((core_str_t){.ptr = buffer, .len = FIGUREFILE_LINE_BYTES + 3u}, &parsed);
    CHECK_EQ_U64(test, (uint64_t)fault.refusal, (uint64_t)FIGUREFILE_FINE);
    buffer[2u + FIGUREFILE_LINE_BYTES] = 'x';
    buffer[3u + FIGUREFILE_LINE_BYTES] = '\n';
    fault = figurefile_read((core_str_t){.ptr = buffer, .len = FIGUREFILE_LINE_BYTES + 4u}, &parsed);
    CHECK_EQ_U64(test, (uint64_t)fault.refusal, (uint64_t)FIGUREFILE_LONG_LINE);
    CHECK_EQ_U64(test, fault.line, 2u);
    length = write_exact_bytes(4078u);
    CHECK_EQ_U64(test, length, FIGUREFILE_BYTES);
    fault = figurefile_read((core_str_t){.ptr = buffer, .len = length}, &parsed);
    CHECK_EQ_U64(test, (uint64_t)fault.refusal, (uint64_t)FIGUREFILE_FINE);
    CHECK_EQ_U64(test, parsed.rows, 16u);
    length = write_exact_bytes(4079u);
    CHECK_EQ_U64(test, length, FIGUREFILE_BYTES + 1u);
    fault = figurefile_read((core_str_t){.ptr = buffer, .len = length}, &parsed);
    CHECK_EQ_U64(test, (uint64_t)fault.refusal, (uint64_t)FIGUREFILE_TOO_BIG);
    CHECK_EQ_U64(test, fault.line, 0u);
}

static void t_the_limits_exactly(ctest_t *test) {
    figurefile_fault fault;
    size_t length = write_columns(FIGUREFILE_COLUMNS);
    fault = figurefile_read((core_str_t){.ptr = buffer, .len = length}, &parsed);
    CHECK_EQ_U64(test, (uint64_t)fault.refusal, (uint64_t)FIGUREFILE_FINE);
    CHECK_EQ_U64(test, parsed.columns, FIGUREFILE_COLUMNS);
    length = write_columns(FIGUREFILE_COLUMNS + 1u);
    fault = figurefile_read((core_str_t){.ptr = buffer, .len = length}, &parsed);
    CHECK_EQ_U64(test, (uint64_t)fault.refusal, (uint64_t)FIGUREFILE_MANY_COLUMNS);
    CHECK_EQ_U64(test, fault.line, 1u);
    length = write_rows(FIGUREFILE_ROWS);
    fault = figurefile_read((core_str_t){.ptr = buffer, .len = length}, &parsed);
    CHECK_EQ_U64(test, (uint64_t)fault.refusal, (uint64_t)FIGUREFILE_FINE);
    CHECK_EQ_U64(test, parsed.rows, FIGUREFILE_ROWS);
    length = write_rows(FIGUREFILE_ROWS + 1u);
    fault = figurefile_read((core_str_t){.ptr = buffer, .len = length}, &parsed);
    CHECK_EQ_U64(test, (uint64_t)fault.refusal, (uint64_t)FIGUREFILE_MANY_ROWS);
    CHECK_EQ_U64(test, fault.line, 258u);
    check_line_and_size_limits(test);
}

static void t_the_first_bad_line_wins(ctest_t *test) {
    check_fault(test, "a\tb\n1\n1\t\x01\n", FIGUREFILE_OTHER_COLUMNS, 2u);
}

static void t_cells_and_columns(ctest_t *test) {
    figurefile_fault fault = read_cstr("name\tused\tstart\nnora\t5\t\n\t\tx\n");
    core_str_t cell;
    CHECK_EQ_U64(test, (uint64_t)fault.refusal, (uint64_t)FIGUREFILE_FINE);
    cell = figurefile_cell(&parsed, 0u, 0u);
    CHECK(test, core_str_eq(cell, core_str_from_cstr("nora")));
    cell = figurefile_cell(&parsed, 0u, 2u);
    CHECK(test, cell.ptr != NULL && cell.len == 0u);
    cell = figurefile_cell(&parsed, 1u, 0u);
    CHECK(test, cell.ptr != NULL && cell.len == 0u);
    cell = figurefile_cell(&parsed, 1u, 2u);
    CHECK(test, core_str_eq(cell, core_str_from_cstr("x")));
    CHECK(test, figurefile_cell(&parsed, 2u, 0u).ptr == NULL);
    CHECK(test, figurefile_cell(&parsed, 0u, 3u).ptr == NULL);
    CHECK_EQ_U64(test, figurefile_column(&parsed, core_str_from_cstr("start")), 2u);
    CHECK_EQ_U64(test, figurefile_column(&parsed, core_str_from_cstr("star")), FIGUREFILE_NO_COLUMN);
    CHECK_EQ_U64(test, figurefile_column(&parsed, core_str_from_cstr("")), FIGUREFILE_NO_COLUMN);
}

CTEST_SUITE("figurefile_table",
            {"heads_and_rows", t_heads_and_rows},
            {"the_limits_exactly", t_the_limits_exactly},
            {"the_first_bad_line_wins", t_the_first_bad_line_wins},
            {"cells_and_columns", t_cells_and_columns})
