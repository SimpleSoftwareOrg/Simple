#include <stddef.h>

#include "lib/view/rows/rows.h"
#include "lib/view/rows/src/rows_internal.h"

enum { ROWS_BOUND_BITS = 64, ROWS_CLASS_BITS = 32 };

static bool rows_bound_asked(const rows_table *table, const rows_bound *bound, const rows_field *column) {
    size_t place = (size_t)(column - table->columns);
    if (place >= ROWS_BOUND_COLUMNS) return false;
    return (bound->columns[place / ROWS_BOUND_BITS] >> (place % ROWS_BOUND_BITS) & 1U) != 0;
}

bool rows_class_closed(uint32_t classes_left_out, uint8_t class) {
    return class == 0 || class >= ROWS_CLASS_BITS || (classes_left_out >> class & 1U) != 0;
}

bool rows_bound_column(const rows_table *table, const rows_bound *bound, const rows_field *column) {
    if (bound == NULL) return true;
    return rows_bound_asked(table, bound, column) && !rows_class_closed(bound->classes_left_out, column->class);
}

static bool rows_shape_inside(const rows_table *table, uint32_t shape, uint32_t outer) {
    uint32_t inner = shape;
    for (uint32_t level = 0; level < ROWS_LEVELS_MAX; level++) {
        if (inner == outer) return true;
        const rows_list *own = rows_list_of(table, inner);
        if (own == NULL) return false;
        inner = own->parent;
    }
    return false;
}

bool rows_shape_open(const rows_table *table, uint32_t classes_left_out, uint32_t shape) {
    for (uint32_t index = 0; index < table->column_count; index++) {
        const rows_field *column = &table->columns[index];
        if (!rows_class_closed(classes_left_out, column->class) && rows_shape_inside(table, column->shape, shape)) return true;
    }
    return false;
}

bool rows_bound_list(const rows_table *table, const rows_bound *bound, const rows_list *list) {
    if (bound == NULL) return true;
    for (uint32_t index = 0; index < table->column_count; index++) {
        const rows_field *column = &table->columns[index];
        if (rows_bound_column(table, bound, column) && rows_shape_inside(table, column->shape, list->shape)) return true;
    }
    return false;
}

bool rows_bound_misses(const rows_table *table, const rows_bound *bound) {
    if (table == NULL || bound == NULL) return false;
    for (uint32_t index = 0; index < table->column_count; index++) {
        const rows_field *column = &table->columns[index];
        if (rows_bound_asked(table, bound, column) && rows_class_closed(bound->classes_left_out, column->class)) return true;
    }
    return false;
}

bool rows_data_write_bound(const rows_data *data, const rows_bound *bound, const rows_words *words, json_writer_t *writer) {
    rows_place place = {0};
    bool written = data != NULL && bound != NULL && writer != NULL;
    if (!written) return false;
    rows_order order = {.data = data, .bound = bound, .words = words};
    json_w_begin_array(writer);
    for (uint32_t row = 0; row < ROWS_BOUND_ROWS && written && rows_data_next(data, &place); row++) {
        if ((bound->rows >> row & 1U) != 0) written = rows_write_place(&order, place, writer);
    }
    json_w_end_array(writer);
    return written && json_w_ok(writer);
}
