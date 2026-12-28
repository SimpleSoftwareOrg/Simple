#include "lib/view/screendoc/src/screendoc_internal.h"

static const char *const column_binding[] = {"@path"};
static const char *const column_call[] = {"@call", "args"};
static const char *const column_pattern[] = {"value"};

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
    core_str_split_once(name, core_str_from_cstr("/"), &name, &list);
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
    if (field != NULL) return (screendoc_column){.known = true, .kind = field->kind};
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

screendoc_column screendoc_column_named(const screendoc_spot *spot, core_str_t text) {
    if (text.ptr == NULL || text.len == 0) return column_refused(spot, &(screendoc_reason){.before = "needs a path as text.", .after = ""});
    bool top = text.ptr[0] == '/';
    if (spot->part->scope == SCREENDOC_TOP) {
        if (top) return column_of_source(spot, text);
        screendoc_reason reason = {.before = "", .given = text};
        reason.after = " is a path inside a row, but this part is not inside a list. Start with /source/rows.";
        return column_refused(spot, &reason);
    }
    if (!top) return column_of_row(spot, text);
    screendoc_reason reason = {.before = "", .given = text, .names = screendoc_names_row(spot->part)};
    reason.after = " starts at the top, but this part stands inside a list. Columns of its row: ";
    return column_refused(spot, &reason);
}

static void column_words(const screendoc_spot *spot, const screendoc_column *column) {
    if (!column->known) return;
    if (column->list) {
        screendoc_say(spot->judge, spot->where, "is given a list, not a value. A list goes into children: {\"path\":\"...\",\"componentId\":\"...\"}.");
    }
    if (column->kind == ROWS_COLUMN_PICTURE) screendoc_say(spot->judge, spot->where, "the address of a picture is not shown as text.");
    if (column->kind == ROWS_COLUMN_LINK) screendoc_say(spot->judge, spot->where, "a link is not shown as text. A button takes it: _go.");
    if (column->kind == ROWS_COLUMN_SHARE) screendoc_say(spot->judge, spot->where, "a share is drawn by a PaceBar, not shown as text.");
}

static void column_formatted(const screendoc_spot *spot, const json_value_t *given) {
    core_str_t left = screendoc_pattern(given);
    screendoc_piece piece;
    if (!screendoc_only(spot->judge, spot->where, given, screendoc_names_text(column_call, 2))) return;
    if (!screendoc_only(spot->judge, spot->where, screendoc_get(given, "args"), screendoc_names_text(column_pattern, 1))) return;
    if (!core_str_eq(screendoc_text(screendoc_get(given, "@call")), core_str_from_cstr("formatString")) || left.ptr == NULL) {
        screendoc_say(spot->judge, spot->where, "the only function here is formatString, with args.value as text.");
        return;
    }
    screendoc_literal(spot->judge, spot->where, left);
    while (screendoc_piece_next(&left, &piece)) {
        if (piece.open) {
            screendoc_say(spot->judge, spot->where, "only the path of a column stands between ${ and }, without a \\ before it.");
            return;
        }
        if (!piece.bound) continue;
        screendoc_column column = screendoc_column_named(spot, piece.path);
        column_words(spot, &column);
    }
}

static bool column_bound(const json_value_t *given) {
    return json_type(given) == JSON_OBJECT && screendoc_get(given, "@path") != NULL;
}

void screendoc_words(const screendoc_spot *spot, const json_value_t *given) {
    if (json_type(given) == JSON_STRING) {
        screendoc_literal(spot->judge, spot->where, screendoc_text(given));
    } else if (column_bound(given)) {
        if (!screendoc_only(spot->judge, spot->where, given, screendoc_names_text(column_binding, 1))) return;
        screendoc_column column = screendoc_column_named(spot, screendoc_text(screendoc_get(given, "@path")));
        column_words(spot, &column);
    } else if (screendoc_get(given, "@call") != NULL) {
        column_formatted(spot, given);
    } else {
        screendoc_say(spot->judge, spot->where, "must be text, {\"@path\":\"...\"} or a formatString.");
    }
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

void screendoc_share(const screendoc_spot *spot, const json_value_t *given) {
    if (!column_bound(given)) {
        screendoc_say(spot->judge, spot->where, "a share comes only from the data: {\"@path\":\"...\"} inside a list whose rows have a share.");
        return;
    }
    if (!screendoc_only(spot->judge, spot->where, given, screendoc_names_text(column_binding, 1))) return;
    screendoc_column column = screendoc_column_named(spot, screendoc_text(screendoc_get(given, "@path")));
    if (column.known && (column.list || column.kind != ROWS_COLUMN_SHARE)) {
        screendoc_say(spot->judge, spot->where, "this column is no share.");
    }
}

void screendoc_written(const screendoc_spot *spot, const json_value_t *given) {
    if (json_type(given) != JSON_STRING) {
        screendoc_say(spot->judge, spot->where, "is written in the screen, never taken from the data. Write \"\" for none.");
        return;
    }
    screendoc_literal(spot->judge, spot->where, screendoc_text(given));
}
