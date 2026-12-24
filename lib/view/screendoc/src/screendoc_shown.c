#include "lib/view/screendoc/src/screendoc_internal.h"

void screendoc_mark_shown(screendoc_source *source, const rows_field *column, const rows_list *list) {
    const rows_table *table = source->read->table;
    for (uint32_t index = 0; index < table->column_count && index < SCREENDOC_COLUMNS_MAX; index++) {
        if (&table->columns[index] == column) source->shown.columns[index / SCREENDOC_MARK_BITS] |= UINT64_C(1) << index % SCREENDOC_MARK_BITS;
    }
    for (uint32_t index = 0; index < table->list_count && index < SCREENDOC_LISTS_MAX; index++) {
        if (&table->lists[index] == list) source->shown.lists |= UINT64_C(1) << index;
    }
}

bool screendoc_shows_column(const screendoc_source *source, uint32_t column) {
    return column < SCREENDOC_COLUMNS_MAX && (source->shown.columns[column / SCREENDOC_MARK_BITS] >> column % SCREENDOC_MARK_BITS & 1) == 1;
}

bool screendoc_shows_list(const screendoc_source *source, uint32_t list) {
    return list < SCREENDOC_LISTS_MAX && (source->shown.lists >> list & 1) == 1;
}
