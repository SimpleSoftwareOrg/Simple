#include "lib/view/screendoc/src/screendoc_internal.h"

static bool with_told(const screendoc_source *source, const rows_field *column, const rows_field *beside) {
    const rows_table *table = source->read->table;
    uint32_t index = 0;
    uint32_t place = 0;
    while (index < table->column_count && &table->columns[index] != column) index++;
    while (place < table->column_count && &table->columns[place] != beside) place++;
    if (screendoc_tells_column(source, place)) return true;
    return !screendoc_tells_column(source, index) && column->shape == beside->shape && screendoc_shows_column(source, place);
}

static void with_missing(screendoc_judge *judge, const screendoc_source *source, const rows_field *column, const rows_field *beside) {
    screendoc_reason reason = {.before = "uses ", .given = core_str_from_cstr(column->name)};
    reason.after = " but not the fact that says whether it is whole. Use that one in this screen too, in words or in a condition: ";
    reason.more = beside->name;
    screendoc_refuse(judge, (screendoc_where){.what = "source", .name = source->name}, &reason);
}

static void with_column(screendoc_judge *judge, const screendoc_source *source, const rows_field *column) {
    core_str_t left = core_str_from_cstr(column->with);
    core_str_t name = {0};
    while (rows_state_next(&left, &name)) {
        const rows_field *beside = rows_fact_beside(source->read->table, column, name);
        if (beside != NULL && !with_told(source, column, beside)) with_missing(judge, source, column, beside);
    }
}

void screendoc_with(screendoc_judge *judge) {
    for (uint32_t place = 0; place < judge->doc->source_count; place++) {
        const screendoc_source *source = &judge->doc->sources[place];
        for (uint32_t index = 0; source->read != NULL && index < source->read->table->column_count; index++) {
            const rows_field *column = &source->read->table->columns[index];
            if (column->with != NULL && screendoc_shows_column(source, index)) with_column(judge, source, column);
        }
    }
}
