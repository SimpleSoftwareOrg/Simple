#include <stddef.h>

#include "lib/view/rows/rows.h"
#include "lib/view/rows/src/rows_internal.h"

static uint32_t rows_page_shape(const rows_table *table, uint32_t place) {
    return place == 0 ? table->shape : table->lists[place - 1].shape;
}

static uint32_t rows_page_place(const rows_table *table, uint32_t shape) {
    uint32_t place = 0;
    while (place < table->list_count && rows_page_shape(table, place) != shape) place++;
    return place;
}

static uint64_t rows_page_counted(const rows_page *page, uint32_t place) {
    return rows_load_le(page->rest[place], ROWS_PAGE_REST_BYTES);
}

static void rows_page_count(rows_page *page, uint32_t place, uint64_t count) {
    uint64_t counted = rows_page_counted(page, place);
    uint64_t rest = count > UINT32_MAX - counted ? UINT32_MAX : counted + count;
    rows_store_le(page->rest[place], rest, ROWS_PAGE_REST_BYTES);
}

bool rows_page_open(rows_page *page, const rows_table *table) {
    *page = (rows_page){.table = table};
    return rows_table_sound(table) && table->list_count < ROWS_PAGE_PLACES;
}

void rows_page_start(rows_page *page, rows_start *start) {
    if (start == NULL || start->after.len == 0) return;
    start->before = 0;
    start->found = false;
    page->start = start;
}

static bool rows_page_waits(const rows_page *page) {
    return page->start != NULL && !page->start->found;
}

static void rows_page_look_for(rows_page *page, const rows_cell *cell) {
    char digits[ROWS_NUMBER_TEXT_BYTES];
    core_str_t text = cell->shown;
    uint8_t tag = cell->head[0];
    const rows_field *column = rows_column_of(page->table, page->table->shape, cell->head[1]);
    if (!page->passing || column == NULL || !rows_id_named(core_str_from_cstr(column->name))) return;
    if (tag == ROWS_TAG_DATA_NUMBER) {
        uint64_t value = rows_load_le(cell->head + ROWS_VALUE_AT, ROWS_VALUE_BYTES);
        text = (core_str_t){digits, rows_number_text(ROWS_TAG_UNSIGNED, value, digits)};
    }
    page->start->found = core_str_eq(text, page->start->after);
}

void rows_page_close(rows *builder, uint32_t level) {
    rows_page *page = builder->page;
    page->skipped = 0;
    for (uint32_t place = 0; place <= page->table->list_count; place++) {
        uint32_t shape = rows_page_shape(page->table, place);
        if (rows_shape_level(page->table, shape) <= level) continue;
        uint64_t rest = rows_page_counted(page, place);
        if (rest > 0) rows_rest_put(builder, shape, rest);
        rows_store_le(page->rest[place], 0, ROWS_PAGE_REST_BYTES);
        page->seen[place] = 0;
    }
}

static bool rows_page_took(rows_page *page, uint32_t place) {
    if (page->seen[place] < ROWS_PAGE_ROWS) {
        page->seen[place]++;
        return true;
    }
    rows_page_count(page, place, 1);
    return false;
}

bool rows_page_row(rows *builder, uint16_t shape) {
    rows_page *page = builder->page;
    uint32_t level = rows_shape_level(page->table, shape);
    uint32_t place = rows_page_place(page->table, shape);
    if (level == 0) {
        builder->overflow = true;
        return false;
    }
    page->passing = level == 1 && rows_page_waits(page);
    if (page->skipped > 0 && level > page->skipped) return false;
    rows_page_close(builder, level);
    if (page->passing) page->start->before++;
    if (!page->passing && rows_page_took(page, place)) return true;
    page->skipped = level;
    return false;
}

void rows_page_rest(rows *builder, uint16_t shape, uint64_t count) {
    rows_page *page = builder->page;
    uint32_t level = rows_shape_level(page->table, shape);
    if (level == 0) builder->overflow = true;
    if (level == 0 || (page->skipped > 0 && level > page->skipped)) return;
    rows_page_count(page, rows_page_place(page->table, shape), count);
}

bool rows_page_cell(rows *builder, const rows_cell *cell) {
    if (cell->head[0] == ROWS_TAG_LITERAL) builder->overflow = true;
    if (builder->page->passing) rows_page_look_for(builder->page, cell);
    return !builder->overflow && builder->page->skipped == 0;
}
