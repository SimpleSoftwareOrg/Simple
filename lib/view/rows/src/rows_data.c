#include <stddef.h>
#include <string.h>

#include "lib/base/core/bytes.h"
#include "lib/view/rows/rows.h"
#include "lib/view/rows/src/rows_internal.h"

typedef struct rows_path {
    uint32_t shapes[ROWS_LEVELS_MAX + 1];
    uint32_t level;
} rows_path;

uint32_t rows_item_shape(const unsigned char *place) {
    return core_load_le16(place + ROWS_SHAPE_AT);
}

uint8_t rows_item_key(const unsigned char *place) {
    return place[1];
}

static bool rows_path_enter(rows_path *path, const rows_table *table, uint32_t shape) {
    uint32_t level = rows_shape_level(table, shape);
    if (level == 0) return true;
    if (level > path->level + 1) return false;
    if (level > 1 && path->shapes[level - 1] != rows_list_of(table, shape)->parent) return false;
    path->shapes[level] = shape;
    path->level = level;
    return true;
}

static bool rows_data_whole(const rows_data *data) {
    rows_path path = {.level = 0};
    uint32_t offset = 0;
    rows_item item;
    if (data->bytes > 0 && data->tail[0] != ROWS_TAG_ROW) return false;
    while (offset < data->bytes) {
        if (!rows_item_read(data->tail, data->bytes, offset, &item)) return false;
        if (item.tag == ROWS_TAG_ROW && !rows_path_enter(&path, data->table, rows_item_shape(data->tail + offset))) return false;
        offset += item.size;
    }
    return true;
}

bool rows_data_open(rows_data *data, const unsigned char *tail, uint32_t bytes, const rows_table *table) {
    if (data == NULL) return false;
    *data = (rows_data){.table = table};
    if (bytes > ROWS_TAIL_MAX || (tail == NULL && bytes > 0) || !rows_table_sound(table)) return false;
    data->tail = tail;
    data->bytes = bytes;
    if (rows_data_whole(data)) return true;
    data->bytes = 0;
    return false;
}

static rows_place rows_place_from(const rows_data *data, uint32_t start, uint32_t end) {
    uint32_t own = rows_shape_level(data->table, rows_item_shape(data->tail + start));
    uint32_t offset = start + ROWS_ROW_BYTES;
    rows_item item;
    while (offset < end && rows_item_read(data->tail, end, offset, &item)) {
        if (item.tag == ROWS_TAG_ROW) {
            uint32_t level = rows_shape_level(data->table, rows_item_shape(data->tail + offset));
            if (level > 0 && level <= own) return (rows_place){start, offset};
        }
        offset += item.size;
    }
    return (rows_place){start, end};
}

bool rows_row_find(const rows_data *data, rows_place range, uint32_t shape, rows_place *found) {
    uint32_t offset = range.start;
    rows_item item;
    while (offset < range.end && rows_item_read(data->tail, range.end, offset, &item)) {
        if (item.tag == ROWS_TAG_ROW && rows_item_shape(data->tail + offset) == shape) {
            *found = rows_place_from(data, offset, range.end);
            return true;
        }
        offset += item.size;
    }
    return false;
}

bool rows_data_next(const rows_data *data, rows_place *place) {
    if (data == NULL || place == NULL || data->table == NULL) return false;
    return rows_row_find(data, (rows_place){place->end, data->bytes}, data->table->shape, place);
}

static core_str_t rows_item_text(const rows_item *item, char digits[ROWS_DIGITS_BYTES]) {
    if (item->payload != NULL) return (core_str_t){(const char *)item->payload, item->length};
    return (core_str_t){digits, rows_number_text(rows_item_number_tag(item), item->value, digits)};
}

bool rows_place_good(const rows_data *data, rows_place place) {
    if (place.start >= place.end || place.end > data->bytes || place.end - place.start < ROWS_ROW_BYTES) return false;
    return data->tail[place.start] == ROWS_TAG_ROW;
}

static bool rows_cell_find(const rows_data *data, rows_place place, core_str_t name, rows_item *item) {
    const rows_field *column = rows_table_column(data->table, rows_item_shape(data->tail + place.start), name);
    uint32_t offset = place.start + ROWS_ROW_BYTES;
    while (column != NULL && offset < place.end && rows_item_read(data->tail, place.end, offset, item)) {
        if (item->tag == ROWS_TAG_ROW) break;
        if (item->tag != ROWS_TAG_LITERAL && rows_item_key(data->tail + offset) == column->key) return true;
        offset += item->size;
    }
    return false;
}

core_str_t rows_data_text(const rows_data *data, rows_place place, core_str_t name, char digits[ROWS_DIGITS_BYTES]) {
    rows_item item;
    if (data == NULL || digits == NULL || !rows_place_good(data, place)) return (core_str_t){NULL, 0};
    return rows_cell_find(data, place, name, &item) ? rows_item_text(&item, digits) : (core_str_t){NULL, 0};
}

bool rows_data_number(const rows_data *data, rows_place place, core_str_t name, int64_t *value) {
    rows_item item;
    if (data == NULL || value == NULL || !rows_place_good(data, place)) return false;
    if (!rows_cell_find(data, place, name, &item) || item.payload != NULL || !rows_item_exact(&item)) return false;
    memcpy(value, &item.value, sizeof *value);
    return true;
}
