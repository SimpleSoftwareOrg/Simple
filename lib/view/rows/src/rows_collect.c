#include <stddef.h>

#include "lib/view/rows/rows.h"
#include "lib/view/rows/src/rows_internal.h"

bool rows_cell_open(const rows *builder, const rows_cell *cell) {
    uint8_t tag = cell->head[0];
    if (tag == ROWS_TAG_LITERAL) return false;
    if (builder->shape == ROWS_SHAPE_REST) return true;
    if (tag == ROWS_TAG_ROW) return rows_shape_open(builder->open_table, builder->classes_left_out, builder->shape);
    const rows_field *column = rows_column_of(builder->open_table, builder->shape, cell->head[1]);
    return column != NULL && !rows_class_closed(builder->classes_left_out, column->class);
}

static const rows_field *rows_cell_column(const rows_data *data, uint32_t offset, uint8_t tag, uint32_t shape) {
    if (tag == ROWS_TAG_ROW || tag == ROWS_TAG_LITERAL || shape == ROWS_SHAPE_REST) return NULL;
    return rows_column_of(data->table, shape, rows_item_key(data->tail + offset));
}

bool rows_data_closed(const rows_data *data, uint32_t classes_left_out) {
    uint32_t offset = 0;
    uint32_t shape = 0;
    rows_item item;
    if (data == NULL || data->table == NULL) return false;
    while (offset < data->bytes && rows_item_read(data->tail, data->bytes, offset, &item)) {
        if (item.tag == ROWS_TAG_ROW) shape = rows_item_shape(data->tail + offset);
        const rows_field *column = rows_cell_column(data, offset, item.tag, shape);
        if (column != NULL && rows_class_closed(classes_left_out, column->class)) return true;
        offset += item.size;
    }
    return false;
}

bool rows_collect(const rows_reply *reply, unsigned char *place, uint32_t capacity, uint32_t *bytes) {
    rows writer = {.bytes = place, .data = true};
    if (bytes == NULL) return false;
    *bytes = 0;
    if (reply == NULL || reply->fill == NULL || place == NULL) return false;
    if (reply->classes_left_out != 0) {
        if (reply->table == NULL) return false;
        writer.open_table = reply->table;
        writer.classes_left_out = reply->classes_left_out;
    }
    writer.capacity = capacity < ROWS_TAIL_MAX ? capacity : ROWS_TAIL_MAX;
    reply->fill(&writer, reply->subject);
    if (writer.overflow) return false;
    *bytes = writer.used;
    return true;
}
