#include <stddef.h>
#include <string.h>

#include "lib/view/rows/rows.h"
#include "lib/view/rows/src/rows_internal.h"

typedef struct rows_look {
    const rows_data *data;
    uint32_t shape;
    uint32_t offset;
    uint64_t seen[ROWS_KEYS_WORDS];
} rows_look;

static bool rows_shape_known(const rows_table *table, uint32_t shape) {
    return rows_shape_level(table, shape) > 0 || rows_left_row(table, shape);
}

static bool rows_named_rest(const rows_look *look) {
    rows_item whose;
    rows_item count;
    if (!rows_rest_read(look->data, look->offset, &whose, &count)) return false;
    uint32_t shape = whose.value & UINT16_MAX;
    return whose.value == shape && rows_shape_known(look->data->table, shape);
}

static bool rows_named_cell(rows_look *look) {
    const rows_table *table = look->data->table;
    uint8_t key = rows_item_key(look->data->tail + look->offset);
    if (rows_left_cell(table, look->shape, key)) return true;
    return rows_column_of(table, look->shape, key) != NULL && rows_key_first(look->seen, key);
}

static bool rows_named_item(rows_look *look, const rows_item *item) {
    const rows_table *table = look->data->table;
    if (rows_left_row(table, look->shape)) return true;
    if (item->tag != ROWS_TAG_LITERAL) return rows_named_cell(look);
    core_str_t words = {(const char *)item->payload, item->length};
    return rows_only_layout(words) || rows_left_words(table, look->shape, words);
}

static uint32_t rows_named_size(rows_look *look, const rows_item *item) {
    if (item->tag != ROWS_TAG_ROW) return rows_named_item(look, item) ? item->size : 0;
    look->shape = rows_item_shape(look->data->tail + look->offset);
    memset(look->seen, 0, sizeof look->seen);
    if (look->shape == ROWS_SHAPE_REST) return rows_named_rest(look) ? ROWS_REST_BYTES : 0;
    return rows_shape_known(look->data->table, look->shape) ? item->size : 0;
}

bool rows_data_unnamed(const rows_data *data, rows_place *found) {
    rows_look look = {.data = data};
    rows_item item;
    if (data == NULL || found == NULL || data->table == NULL) return true;
    while (look.offset < data->bytes && rows_item_read(data->tail, data->bytes, look.offset, &item)) {
        uint32_t size = rows_named_size(&look, &item);
        *found = (rows_place){look.offset, look.offset + item.size};
        if (size == 0) return true;
        look.offset += size;
    }
    return false;
}
