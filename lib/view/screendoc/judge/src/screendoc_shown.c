#include "lib/view/screendoc/judge/screendoc_judge.h"

static bool shown_marked(const screendoc_marks *marks, uint32_t column) {
    return column < SCREENDOC_COLUMNS_MAX && (marks->columns[column / SCREENDOC_MARK_BITS] >> column % SCREENDOC_MARK_BITS & 1) == 1;
}

static void shown_mark(screendoc_marks *marks, uint32_t column) {
    marks->columns[column / SCREENDOC_MARK_BITS] |= UINT64_C(1) << column % SCREENDOC_MARK_BITS;
}

void screendoc_mark_shown(screendoc_source *source, const rows_field *column, const rows_list *list) {
    const rows_table *table = source->read->table;
    for (uint32_t index = 0; index < table->column_count && index < SCREENDOC_COLUMNS_MAX; index++) {
        if (&table->columns[index] != column) continue;
        shown_mark(&source->shown, index);
        shown_mark(&source->told, index);
    }
    for (uint32_t index = 0; index < table->list_count && index < SCREENDOC_LISTS_MAX; index++) {
        if (&table->lists[index] == list) source->shown.lists |= UINT64_C(1) << index;
    }
}

bool screendoc_shows_column(const screendoc_source *source, uint32_t column) {
    return shown_marked(&source->shown, column);
}

bool screendoc_tells_column(const screendoc_source *source, uint32_t column) {
    return shown_marked(&source->told, column);
}

bool screendoc_shows_list(const screendoc_source *source, uint32_t list) {
    return list < SCREENDOC_LISTS_MAX && (source->shown.lists >> list & 1) == 1;
}
