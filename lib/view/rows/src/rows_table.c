#include <stddef.h>

#include "lib/view/rows/rows.h"
#include "lib/view/rows/src/rows_internal.h"

enum { ROWS_NAME_MAX = 32 };

static bool rows_name_byte(unsigned char byte, bool first) {
    if (byte >= 'a' && byte <= 'z') return true;
    return !first && ((byte >= '0' && byte <= '9') || byte == '_');
}

bool rows_name_sound(core_str_t name) {
    if (name.len == 0 || name.len > ROWS_NAME_MAX) return false;
    for (size_t position = 0; position < name.len; position++) {
        if (!rows_name_byte((unsigned char)name.ptr[position], position == 0)) return false;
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

static bool rows_words_of_unique(const rows_table *table, const rows_field *column) {
    for (uint32_t index = 0; index < table->column_count; index++) {
        const rows_field *other = &table->columns[index];
        if (other == column || other->kind == ROWS_COLUMN_SHARE) continue;
        if (other->shape == column->shape && other->words_of == column->words_of) return false;
    }
    return true;
}

static bool rows_words_of_matches(const rows_field *column, const rows_field *target) {
    if (target->kind < ROWS_COLUMN_NUMBER || target->kind > ROWS_COLUMN_STATE) return false;
    if (target->words_of != 0 || column->class != target->class) return false;
    if (column->label == NULL || target->label == NULL) return false;
    return core_str_eq(core_str_from_cstr(column->label), core_str_from_cstr(target->label));
}

static bool rows_share_figure_good(const rows_field *column, const rows_field *figure) {
    if (figure->kind != ROWS_COLUMN_NUMBER && figure->kind != ROWS_COLUMN_MONEY) return false;
    return column->class == figure->class;
}

static bool rows_words_of_good(const rows_table *table, const rows_field *column) {
    if (column->words_of == 0) return true;
    const rows_field *target = rows_column_of(table, column->shape, column->words_of);
    if (target == NULL || target == column) return false;
    if (column->kind == ROWS_COLUMN_SHARE) return rows_share_figure_good(column, target);
    if (column->kind != ROWS_COLUMN_WORDS) return false;
    if (!rows_words_of_matches(column, target)) return false;
    return rows_words_of_unique(table, column);
}

static bool rows_column_good(const rows_table *table, const rows_field *column) {
    core_str_t name = core_str_from_cstr(column->name);
    if (!rows_name_sound(name) || rows_shape_level(table, column->shape) == 0) return false;
    if (!rows_field_sound(column) || !rows_words_of_good(table, column)) return false;
    if (rows_id_named(name) && column->kind != ROWS_COLUMN_IDENTITY) return false;
    if (rows_column_of(table, column->shape, column->key) != column) return false;
    return rows_table_column(table, column->shape, name) == column && rows_table_list(table, column->shape, name) == NULL;
}

static bool rows_list_good(const rows_table *table, const rows_list *list) {
    if (!rows_name_sound(core_str_from_cstr(list->name)) || list->shape == table->shape || list->shape == ROWS_SHAPE_REST) return false;
    if (rows_shape_level(table, list->shape) == 0 || rows_list_of(table, list->shape) != list) return false;
    return rows_table_list(table, list->parent, core_str_from_cstr(list->name)) == list;
}

static bool rows_parts_there(const rows_table *table) {
    if (table->columns == NULL || table->column_count == 0 || table->shape == ROWS_SHAPE_REST) return false;
    return (table->lists != NULL || table->list_count == 0) && (table->left != NULL || table->left_count == 0);
}

bool rows_table_sound(const rows_table *table) {
    if (table == NULL || !rows_parts_there(table)) return false;
    for (uint32_t index = 0; index < table->left_count; index++) {
        if (!rows_left_sound(table, &table->left[index])) return false;
    }
    for (uint32_t index = 0; index < table->list_count; index++) {
        if (!rows_list_good(table, &table->lists[index])) return false;
    }
    for (uint32_t index = 0; index < table->column_count; index++) {
        if (!rows_column_good(table, &table->columns[index])) return false;
    }
    return true;
}
