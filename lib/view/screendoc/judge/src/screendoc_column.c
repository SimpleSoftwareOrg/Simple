#include "lib/view/screendoc/judge/screendoc_judge.h"

static const char *const column_binding[] = {"@path"};
static const rows_field column_page[] = {
    {.name = "/page/today", .kind = ROWS_COLUMN_DAY, .label = "today", .fact = "today in the club's own time"},
    {.name = "/page/now", .kind = ROWS_COLUMN_MOMENT, .label = "now", .fact = "the time of this answer in the club's own time"},
};

bool screendoc_page_fact(core_str_t path) {
    return core_str_starts_with(path, core_str_from_cstr("/page/"));
}

uint32_t screendoc_part_named(const screendoc *doc, core_str_t name) {
    uint32_t index = 0;
    while (index < doc->part_count && !core_str_eq(doc->parts[index].name, name)) index++;
    return index;
}

const screendoc_source *screendoc_source_named(const screendoc *doc, core_str_t name) {
    for (uint32_t index = 0; index < doc->source_count; index++) {
        if (core_str_eq(doc->sources[index].name, name)) return &doc->sources[index];
    }
    return NULL;
}

static screendoc_column column_refused(const screendoc_spot *spot, const screendoc_reason *reason) {
    screendoc_refuse(spot->judge, spot->where, reason);
    return (screendoc_column){0};
}

static uint32_t column_source(const screendoc *doc, const screendoc_source *source) {
    uint32_t index = 0;
    while (index < doc->source_count && &doc->sources[index] != source) index++;
    return index;
}

static screendoc_column column_of_list(const screendoc_spot *spot, const screendoc_source *source, core_str_t list) {
    static const char *const lists[] = {"rows", "none", "may"};
    static const uint32_t scopes[] = {SCREENDOC_ROW, SCREENDOC_LINE, SCREENDOC_TOP};
    for (uint32_t index = 0; index < sizeof scopes / sizeof *scopes; index++) {
        if (!core_str_eq(list, core_str_from_cstr(lists[index]))) continue;
        if (source->read == NULL) return (screendoc_column){0};
        const rows_table *table = source->read->table;
        return (screendoc_column){.known = true, .list = true, .table = table, .shape = table->shape, .scope = scopes[index],
                                  .source = column_source(spot->judge->doc, source)};
    }
    screendoc_reason reason = {.before = "there is no list ", .given = list, .after = ". A source has the lists: "};
    reason.names = screendoc_names_text(lists, sizeof scopes / sizeof *scopes);
    return column_refused(spot, &reason);
}

static screendoc_column column_of_source(const screendoc_spot *spot, core_str_t path) {
    core_str_t name = {.ptr = path.ptr + 1, .len = path.len - 1};
    core_str_t list = core_str_from_cstr("");
    core_str_halve(name, core_str_from_cstr("/"), &name, &list);
    const screendoc_source *source = screendoc_source_named(spot->judge->doc, name);
    if (source != NULL) return column_of_list(spot, source, list);
    screendoc_reason reason = {.before = "there is no source ", .given = name, .after = ". Sources of this screen: "};
    reason.names = screendoc_names_sources(spot->judge->doc);
    return column_refused(spot, &reason);
}

static screendoc_column column_in_row(const screendoc_spot *spot, core_str_t path) {
    const screendoc_part *part = spot->part;
    const rows_field *field = rows_table_column(part->table, part->shape, path);
    const rows_list *list = rows_table_list(part->table, part->shape, path);
    screendoc_mark_shown(&spot->judge->doc->sources[part->source], field, list);
    if (field != NULL) return (screendoc_column){.known = true, .kind = field->kind, .field = field};
    if (list == NULL) return (screendoc_column){0};
    return (screendoc_column){
        .known = true, .list = true, .table = part->table, .shape = list->shape, .scope = SCREENDOC_ROW, .source = part->source};
}

static screendoc_column column_of_row(const screendoc_spot *spot, core_str_t path) {
    const screendoc_part *part = spot->part;
    if (part->scope == SCREENDOC_ROW) {
        screendoc_column column = column_in_row(spot, path);
        if (column.known) return column;
    }
    if (part->scope == SCREENDOC_LINE && core_str_eq(path, core_str_from_cstr("text"))) {
        return (screendoc_column){.known = true, .kind = ROWS_COLUMN_WORDS};
    }
    screendoc_reason reason = {.before = "the row has no ", .given = path, .after = ". It has: ", .names = screendoc_names_row(part)};
    return column_refused(spot, &reason);
}

static screendoc_column column_of_page(const screendoc_spot *spot, core_str_t path) {
    static const char *const names[] = {"/page/today", "/page/now"};
    for (uint32_t index = 0; index < sizeof column_page / sizeof *column_page; index++) {
        const rows_field *field = &column_page[index];
        if (core_str_eq(path, core_str_from_cstr(field->name))) return (screendoc_column){.known = true, .kind = field->kind, .field = field};
    }
    screendoc_reason reason = {.before = "the page has no ", .given = path, .after = ". It has: "};
    reason.names = screendoc_names_text(names, sizeof names / sizeof *names);
    return column_refused(spot, &reason);
}

screendoc_column screendoc_column_inner(const screendoc_spot *spot, core_str_t text, bool inner) {
    if (text.ptr == NULL || text.len == 0) return column_refused(spot, &(screendoc_reason){.before = "needs a path as text.", .after = ""});
    bool top = text.ptr[0] == '/';
    if (screendoc_page_fact(text)) return column_of_page(spot, text);
    if (spot->part->scope == SCREENDOC_TOP || inner) {
        if (top) return column_of_source(spot, text);
        if (spot->part->scope != SCREENDOC_TOP) return column_of_row(spot, text);
        screendoc_reason reason = {.before = "", .given = text};
        reason.after = " is a path inside a row, but this part is not inside a list. Start with /source/rows.";
        return column_refused(spot, &reason);
    }
    if (!top) return column_of_row(spot, text);
    screendoc_reason reason = {.before = "", .given = text, .names = screendoc_names_row(spot->part)};
    reason.after = " starts at the top, but this part stands inside a list. Columns of its row: ";
    return column_refused(spot, &reason);
}

screendoc_column screendoc_column_named(const screendoc_spot *spot, core_str_t path) {
    return screendoc_column_inner(spot, path, false);
}

screendoc_column screendoc_column_drawn(const screendoc_spot *spot, core_str_t path) {
    screendoc_source *source = &spot->judge->doc->sources[spot->part->source];
    screendoc_marks told = source->told;
    screendoc_column column = screendoc_column_named(spot, path);
    source->told = told;
    return column;
}

static bool column_bound(const json_value_t *given) {
    return json_type(given) == JSON_OBJECT && screendoc_get(given, "@path") != NULL;
}

void screendoc_picture(const screendoc_spot *spot, const json_value_t *given) {
    if (!column_bound(given)) {
        screendoc_say(spot->judge, spot->where, "a picture comes only from the data: {\"@path\":\"...\"} inside a list whose rows have a picture.");
        return;
    }
    if (!screendoc_only(spot->judge, spot->where, given, screendoc_names_text(column_binding, 1))) return;
    screendoc_column column = screendoc_column_named(spot, screendoc_text(screendoc_get(given, "@path")));
    if (column.known && (column.list || column.kind != ROWS_COLUMN_PICTURE)) {
        screendoc_say(spot->judge, spot->where, "this column is no picture.");
    }
}
