#include <stddef.h>

#include "lib/view/rows/rows.h"
#include "lib/view/rows/src/rows_internal.h"

enum { ROWS_NAME_MAX = 32 };

static bool rows_name_byte(unsigned char byte, bool first) {
    if (byte >= 'a' && byte <= 'z') return true;
    return !first && ((byte >= '0' && byte <= '9') || byte == '_');
}

static bool rows_name_good(const char *name) {
    core_str_t text = core_str_from_cstr(name);
    if (text.len == 0 || text.len > ROWS_NAME_MAX) return false;
    for (size_t position = 0; position < text.len; position++) {
        if (!rows_name_byte((unsigned char)text.ptr[position], position == 0)) return false;
    }
    return true;
}

const rows_list *rows_list_of(const rows_table *table, uint32_t shape) {
    for (uint32_t index = 0; index < table->list_count; index++) {
        if (table->lists[index].shape == shape) return &table->lists[index];
    }
    return NULL;
}

uint32_t rows_shape_level(const rows_table *table, uint32_t shape) {
    uint32_t current = shape;
    for (uint32_t level = 1; level <= ROWS_LEVELS_MAX; level++) {
        const rows_list *list = rows_list_of(table, current);
        if (current == table->shape) return level;
        if (list == NULL) return 0;
        current = list->parent;
    }
    return 0;
}

const rows_field *rows_column_of(const rows_table *table, uint32_t shape, uint8_t key) {
    for (uint32_t index = 0; index < table->column_count; index++) {
        const rows_field *column = &table->columns[index];
        if (column->shape == shape && column->key == key) return column;
    }
    return NULL;
}

const rows_field *rows_table_column(const rows_table *table, uint32_t shape, core_str_t name) {
    if (table == NULL) return NULL;
    for (uint32_t index = 0; index < table->column_count; index++) {
        const rows_field *column = &table->columns[index];
        if (column->shape == shape && core_str_eq(core_str_from_cstr(column->name), name)) return column;
    }
    return NULL;
}

const rows_list *rows_table_list(const rows_table *table, uint32_t parent, core_str_t name) {
    if (table == NULL) return NULL;
    for (uint32_t index = 0; index < table->list_count; index++) {
        const rows_list *list = &table->lists[index];
        if (list->parent == parent && core_str_eq(core_str_from_cstr(list->name), name)) return list;
    }
    return NULL;
}

static bool rows_column_good(const rows_table *table, const rows_field *column) {
    core_str_t name = core_str_from_cstr(column->name);
    if (!rows_name_good(column->name) || rows_shape_level(table, column->shape) == 0) return false;
    if (column->kind < ROWS_COLUMN_WORDS || column->kind > ROWS_COLUMN_SWITCH) return false;
    if (rows_column_of(table, column->shape, column->key) != column) return false;
    return rows_table_column(table, column->shape, name) == column && rows_table_list(table, column->shape, name) == NULL;
}

static bool rows_list_good(const rows_table *table, const rows_list *list) {
    if (!rows_name_good(list->name) || list->shape == table->shape) return false;
    if (rows_shape_level(table, list->shape) == 0 || rows_list_of(table, list->shape) != list) return false;
    return rows_table_list(table, list->parent, core_str_from_cstr(list->name)) == list;
}

bool rows_table_sound(const rows_table *table) {
    if (table == NULL || table->columns == NULL || table->column_count == 0) return false;
    if (table->lists == NULL && table->list_count > 0) return false;
    for (uint32_t index = 0; index < table->list_count; index++) {
        if (!rows_list_good(table, &table->lists[index])) return false;
    }
    for (uint32_t index = 0; index < table->column_count; index++) {
        if (!rows_column_good(table, &table->columns[index])) return false;
    }
    return true;
}
