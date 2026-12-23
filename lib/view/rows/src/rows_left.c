#include <stddef.h>
#include <string.h>

#include "lib/view/rows/rows.h"
#include "lib/view/rows/src/rows_internal.h"

bool rows_only_layout(core_str_t words) {
    static const char layout[] = " \t\n,;:.()[]-/|\"";
    for (size_t place = 0; place < words.len; place++) {
        if (memchr(layout, words.ptr[place], sizeof layout - 1) == NULL) return false;
    }
    return true;
}

bool rows_left_row(const rows_table *table, uint32_t shape) {
    for (uint32_t index = 0; index < table->left_count; index++) {
        if (table->left[index].whole && table->left[index].shape == shape) return true;
    }
    return false;
}

bool rows_left_cell(const rows_table *table, uint32_t shape, uint8_t key) {
    for (uint32_t index = 0; index < table->left_count; index++) {
        const rows_left *left = &table->left[index];
        if (left->words == NULL && left->shape == shape && left->key == key) return true;
    }
    return false;
}

bool rows_left_words(const rows_table *table, uint32_t shape, core_str_t words) {
    for (uint32_t index = 0; index < table->left_count; index++) {
        const rows_left *left = &table->left[index];
        if (left->words != NULL && left->shape == shape && core_str_eq(core_str_from_cstr(left->words), words)) return true;
    }
    return false;
}

bool rows_left_sound(const rows_table *table, const rows_left *left) {
    bool placed = rows_shape_level(table, left->shape) > 0;
    if (left->words != NULL) return placed && !left->whole && left->key == 0 && !rows_only_layout(core_str_from_cstr(left->words));
    if (left->whole) return !placed && left->shape != ROWS_SHAPE_REST;
    return placed && rows_column_of(table, left->shape, left->key) == NULL;
}
