#include <stddef.h>

#include "lib/base/core/narrow.h"
#include "lib/view/rows/rows.h"
#include "lib/view/rows/src/rows_internal.h"

enum { ROWS_REST_SHAPE_KEY = 1, ROWS_REST_COUNT_KEY = 2 };

void rows_rest(rows *builder, uint16_t shape, uint64_t count) {
    if (builder == NULL || !builder->data || count == 0) return;
    if (builder->page != NULL) rows_page_rest(builder, shape, count);
    else rows_rest_put(builder, shape, count);
}

void rows_rest_put(rows *builder, uint32_t shape, uint64_t count) {
    if (builder->open_table != NULL && !rows_shape_open(builder->open_table, builder->classes_left_out, shape)) return;
    rows_row_put(builder, ROWS_SHAPE_REST);
    rows_number_put(builder, ROWS_TAG_DATA_NUMBER, ROWS_REST_SHAPE_KEY, shape);
    rows_number_put(builder, ROWS_TAG_DATA_NUMBER, ROWS_REST_COUNT_KEY, count);
}

bool rows_rest_read(const rows_data *data, uint32_t start, rows_item *shape, rows_item *count) {
    uint32_t first = start + ROWS_ROW_BYTES;
    if (data->bytes - start < ROWS_REST_BYTES || rows_item_shape(data->tail + start) != ROWS_SHAPE_REST) return false;
    if (!rows_item_read(data->tail, data->bytes, first, shape) || shape->tag != ROWS_TAG_DATA_NUMBER) return false;
    return rows_item_read(data->tail, data->bytes, first + ROWS_NUMBER_BYTES, count) && count->tag == ROWS_TAG_DATA_NUMBER;
}

uint64_t rows_data_rest(const rows_data *data, rows_place place, uint16_t shape) {
    uint64_t rest = 0;
    uint32_t offset = place.start;
    rows_item item;
    rows_item whose;
    rows_item count;
    if (data == NULL || !rows_place_good(data, place)) return 0;
    while (offset < place.end && rows_item_read(data->tail, place.end, offset, &item)) {
        if (item.tag == ROWS_TAG_ROW && rows_rest_read(data, offset, &whose, &count) && whose.value == shape) {
            rest = count.value > UINT64_MAX - rest ? UINT64_MAX : rest + count.value;
        }
        offset += item.size;
    }
    return rest;
}

uint32_t rows_data_after(const rows_data *data, uint32_t kept) {
    rows_place place = {0};
    uint64_t rows = 0;
    if (data == NULL || data->table == NULL) return 0;
    while (rows_data_next(data, &place)) rows++;
    uint64_t rest = rows_data_rest(data, (rows_place){.end = data->bytes}, data->table->shape);
    uint32_t out = 0;
    if (rest > UINT32_MAX - rows || rows + rest < kept || !core_narrow_u32(rows + rest - kept, &out)) return 0;
    return out;
}
