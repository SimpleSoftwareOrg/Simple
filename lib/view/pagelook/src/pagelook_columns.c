#include "lib/view/pagelook/src/pagelook_internal.h"

typedef struct columns_work {
    const screendoc_source *source;
    const rows_table *all;
    rows_field *kept;
    const pagelook_words *words;
    uint16_t count;
    uint8_t reserved[6];
} columns_work;

static const rows_field *columns_named(const rows_table *all, core_str_t name) {
    uint32_t shape = all->shape;
    core_str_t left = name;
    core_str_t first = {0};
    core_str_t rest = {0};
    while (core_str_split_once(left, core_str_from_cstr("/"), &first, &rest)) {
        const rows_list *list = rows_table_list(all, shape, first);
        if (list == NULL) return NULL;
        shape = list->shape;
        left = rest;
    }
    return rows_table_column(all, shape, left);
}

static bool columns_also(const columns_work *work, const rows_field *column) {
    for (uint32_t index = 0; index < work->words->also_count; index++) {
        if (columns_named(work->all, core_str_from_cstr(work->words->also[index])) == column) return true;
    }
    return false;
}

static bool columns_open(const columns_work *work, const rows_field *column) {
    if (work->words->only == NULL) return true;
    for (uint32_t index = 0; index < work->words->only_count; index++) {
        if (columns_named(work->all, core_str_from_cstr(work->words->only[index])) == column) return true;
    }
    return false;
}

static bool columns_words_sound(const columns_work *work) {
    if (work->words->also == NULL) return work->words->also_count == 0;
    return !columns_also(work, NULL);
}

static void columns_keep(columns_work *work) {
    for (uint32_t index = 0; index < work->all->column_count; index++) {
        const rows_field *column = &work->all->columns[index];
        if (!screendoc_shows_column(work->source, index) && !columns_also(work, column)) continue;
        if (!columns_open(work, column)) continue;
        work->kept[work->count] = *column;
        work->count++;
    }
}

static uint16_t columns_lists(const columns_work *work, rows_list *kept) {
    uint16_t count = 0;
    for (uint32_t index = 0; index < work->all->list_count; index++) {
        if (!screendoc_shows_list(work->source, index)) continue;
        kept[count] = work->all->lists[index];
        count++;
    }
    return count;
}

static bool columns_button(const screendoc_part *part) {
    core_str_t component = {0};
    bool named = json_get_str(json_obj_get(part->value, core_str_from_cstr("component")), &component);
    return named && part->scope == SCREENDOC_ROW && core_str_eq(component, core_str_from_cstr("Button"));
}

static bool columns_buttons_sound(const pagelook *look, uint32_t source) {
    for (uint32_t index = 0; index < look->doc->part_count; index++) {
        const screendoc_part *part = &look->doc->parts[index];
        if (part->source == source && columns_button(part) && !rows_table_ids(&look->tables[source], part->shape)) return false;
    }
    return true;
}

bool pagelook_columns(pagelook *look, uint32_t index, const pagelook_words *words) {
    const screendoc_source *source = &look->doc->sources[index];
    const rows_table *all = source->read->table;
    columns_work work = {.source = source, .all = all, .words = words};
    rows_list *lists = NULL;
    work.kept = core_arena_alloc(&look->arena, all->column_count * sizeof *work.kept, _Alignof(rows_field));
    if (all->list_count > 0) lists = core_arena_alloc(&look->arena, all->list_count * sizeof *lists, _Alignof(rows_list));
    if (work.kept == NULL || (all->list_count > 0 && lists == NULL)) return false;
    if (!columns_words_sound(&work)) return false;
    columns_keep(&work);
    look->tables[index] = (rows_table){
        .columns = work.kept, .lists = lists, .shape = all->shape, .column_count = work.count, .list_count = columns_lists(&work, lists)};
    return columns_buttons_sound(look, index);
}
