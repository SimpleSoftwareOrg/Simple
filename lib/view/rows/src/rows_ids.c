#include <stddef.h>

#include "lib/view/rows/rows.h"
#include "lib/view/rows/src/rows_internal.h"

enum { ROWS_ID_MAX = 64, ROWS_ID_FIRST = 0x21, ROWS_ID_LAST = 0x7E };

typedef struct rows_ids {
    const rows_data *data;
    uint32_t starts[ROWS_LEVELS_MAX + 1];
    uint32_t offset;
} rows_ids;

bool rows_id_named(core_str_t name) {
    return core_str_eq(name, core_str_from_cstr("id"));
}

static bool rows_shape_ids(const rows_table *table, uint32_t shape) {
    return rows_table_column(table, shape, core_str_from_cstr("id")) != NULL;
}

bool rows_table_ids(const rows_table *table, uint32_t shape) {
    uint32_t current = shape;
    if (table == NULL || rows_shape_level(table, shape) == 0) return false;
    while (current != table->shape) {
        if (!rows_shape_ids(table, current)) return false;
        current = rows_list_of(table, current)->parent;
    }
    return rows_shape_ids(table, current);
}

static core_str_t rows_id_at(const rows_ids *ids, uint32_t start, char digits[ROWS_DIGITS_BYTES]) {
    return rows_data_text(ids->data, (rows_place){start, ids->data->bytes}, core_str_from_cstr("id"), digits);
}

bool rows_id_plain(core_str_t text) {
    if (text.len == 0 || text.len > ROWS_ID_MAX) return false;
    for (size_t position = 0; position < text.len; position++) {
        unsigned char byte = (unsigned char)text.ptr[position];
        if (byte < ROWS_ID_FIRST || byte > ROWS_ID_LAST) return false;
    }
    return true;
}

static bool rows_id_sign(unsigned char byte) {
    bool letter = (byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z');
    return letter || (byte >= '0' && byte <= '9') || byte == '.' || byte == '_' || byte == '-';
}

static bool rows_id_fits(core_str_t text) {
    for (size_t position = 0; position < text.len; position++) {
        if (!rows_id_sign((unsigned char)text.ptr[position])) return false;
    }
    return text.len > 0 && text.len <= ROWS_ID_MAX;
}

static bool rows_id_taken(const rows_ids *ids, uint32_t shape, uint32_t level, core_str_t own) {
    rows_place earlier = {0, ids->starts[level - 1]};
    char digits[ROWS_DIGITS_BYTES];
    while (rows_row_find(ids->data, (rows_place){earlier.end, ids->offset}, shape, &earlier)) {
        if (core_str_eq(rows_id_at(ids, earlier.start, digits), own)) return true;
    }
    return false;
}

static bool rows_id_good(rows_ids *ids) {
    uint32_t shape = rows_item_shape(ids->data->tail + ids->offset);
    uint32_t level = rows_shape_level(ids->data->table, shape);
    char digits[ROWS_DIGITS_BYTES];
    if (level == 0) return true;
    ids->starts[level] = ids->offset;
    if (!rows_shape_ids(ids->data->table, shape)) return true;
    core_str_t own = rows_id_at(ids, ids->offset, digits);
    return rows_id_fits(own) && !rows_id_taken(ids, shape, level, own);
}

bool rows_data_idless(const rows_data *data, rows_place *found) {
    rows_ids ids = {.data = data};
    rows_item item;
    if (data == NULL || found == NULL || data->table == NULL) return true;
    while (ids.offset < data->bytes && rows_item_read(data->tail, data->bytes, ids.offset, &item)) {
        if (item.tag == ROWS_TAG_ROW && !rows_id_good(&ids)) {
            uint32_t shape = rows_item_shape(data->tail + ids.offset);
            return rows_row_find(data, (rows_place){ids.offset, data->bytes}, shape, found);
        }
        ids.offset += item.size;
    }
    return false;
}
