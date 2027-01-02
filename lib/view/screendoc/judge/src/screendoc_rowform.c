#include "lib/view/screendoc/judge/screendoc_judge.h"

static bool rowform_shown(const uint64_t *columns, uint32_t column_words, uint32_t index) {
    uint32_t word = index / SCREENDOC_MARK_BITS;
    return word < column_words && (columns[word] >> (index % SCREENDOC_MARK_BITS) & 1u) != 0;
}

static uint64_t rowform_state_bytes(const char *states) {
    core_str_t left = core_str_from_cstr(states);
    core_str_t word = {0};
    uint64_t longest = 0;
    while (rows_state_next(&left, &word)) {
        if (word.len > longest) longest = word.len;
    }
    return longest + 2u;
}

static uint64_t rowform_words_bytes(const rows_field *column) {
    if (column->whole != 0) return SCREENDOC_WHOLE_BYTES + 2u;
    if (column->field == ROWS_FIELD_WORDS) return (uint64_t)column->field_bytes * 2u + 2u;
    return SCREENDOC_DISPLAY_WORDS_BYTES + 2u;
}

static uint64_t rowform_value_bytes(const rows_field *column) {
    switch (column->kind) {
    case ROWS_COLUMN_SWITCH: return 5u;
    case ROWS_COLUMN_MONEY:
    case ROWS_COLUMN_NUMBER:
    case ROWS_COLUMN_MOMENT: return 17u;
    case ROWS_COLUMN_DAY:
    case ROWS_COLUMN_CLOCK: return 10u;
    case ROWS_COLUMN_STATE: return rowform_state_bytes(column->states);
    case ROWS_COLUMN_IDENTITY: return 66u;
    case ROWS_COLUMN_WORDS: return rowform_words_bytes(column);
    default: return 66u;
    }
}

static const rows_list *rowform_list_of_shape(const rows_table *table, uint32_t shape) {
    for (uint32_t index = 0; index < table->list_count; index++) {
        if (table->lists[index].shape == shape) return &table->lists[index];
    }
    return NULL;
}

uint32_t screendoc_shape_field_count(const rows_table *table, uint32_t shape) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < table->column_count; index++) {
        if (table->columns[index].shape == shape && table->columns[index].field != ROWS_FIELD_NONE) count++;
    }
    return count;
}

uint32_t screendoc_row_field_count(const rows_table *table) {
    return screendoc_shape_field_count(table, table->shape);
}

uint32_t screendoc_list_rows_most(const rows_list *list) {
    return list != NULL && list->row_limit > 0 && list->row_limit <= SCREENDOC_LIST_ROWS_MAX ? list->row_limit : SCREENDOC_LIST_ROWS_MAX;
}

uint32_t screendoc_source_rows_most(const screendoc_source *source) {
    int64_t rows = 0;
    if (json_get_i64(screendoc_get(source->value, "rows"), &rows) && rows >= 1 && rows <= SCREENDOC_ROWS_MAX) {
        return (uint32_t)rows;
    }
    return SCREENDOC_ROWS_MAX;
}

uint64_t screendoc_shape_payload_bytes(const rows_table *table, const screendoc_row_cap *cap) {
    uint64_t per_row = 3u;
    for (uint32_t index = 0; index < table->column_count; index++) {
        const rows_field *column = &table->columns[index];
        bool id = core_str_eq(core_str_from_cstr(column->name), core_str_from_cstr("id"));
        if (column->shape != cap->shape) continue;
        if (!id && column->field == ROWS_FIELD_NONE && !rowform_shown(cap->columns, cap->column_words, index)) continue;
        per_row += core_str_from_cstr(column->name).len + 4u + rowform_value_bytes(column);
    }
    return (uint64_t)SCREENDOC_PAYLOAD_ENVELOPE + (uint64_t)cap->rows_most * per_row;
}

uint64_t screendoc_row_payload_bytes(const rows_table *table, const uint64_t *columns, uint32_t column_words, uint32_t rows_most) {
    screendoc_row_cap cap = {.shape = table->shape, .rows_most = rows_most, .columns = columns, .column_words = column_words};
    return screendoc_shape_payload_bytes(table, &cap);
}

bool screendoc_row_input_kind(const json_value_t *part) {
    return screendoc_is(part, "TextField") || screendoc_is(part, "MoneyInput") || screendoc_is(part, "Select") || screendoc_is(part, "CheckBox");
}

static bool rowform_matches(const json_value_t *part, const rows_field *field) {
    bool numeric = core_str_eq(screendoc_text(screendoc_get(part, "variant")), core_str_from_cstr("number"));
    switch (field->field) {
    case ROWS_FIELD_WORDS: return screendoc_is(part, "TextField") && !numeric;
    case ROWS_FIELD_NUMBER: return screendoc_is(part, "TextField") && numeric;
    case ROWS_FIELD_MONEY: return screendoc_is(part, "MoneyInput");
    case ROWS_FIELD_CHOICE: return screendoc_is(part, "Select");
    case ROWS_FIELD_YES: return screendoc_is(part, "CheckBox");
    default: return false;
    }
}

static bool rowform_select_ok(const screendoc *doc, const json_value_t *part, const rows_field *field) {
    const json_value_t *children = screendoc_get(part, "children");
    if (json_type(children) != JSON_ARRAY) return true;
    for (size_t index = 0; index < json_len(children); index++) {
        uint32_t place = screendoc_part_named(doc, screendoc_text(json_at(children, index)));
        if (place >= doc->part_count) continue;
        core_str_t value = screendoc_text(screendoc_get(doc->parts[place].value, "value"));
        if (!rows_state_known(field, value)) return false;
    }
    return true;
}

static void rowform_check_column(const screendoc_spot *spot, const screendoc_column *column) {
    if (!column->known) return;
    if (column->list || column->field == NULL || column->field->field == ROWS_FIELD_NONE) {
        screendoc_say(spot->judge, spot->where, "is not marked as a field column by this read.");
    } else if (!rowform_matches(spot->part->value, column->field)) {
        screendoc_say(spot->judge, spot->where, "this input does not match the kind of the field column.");
    } else if (column->field->field == ROWS_FIELD_CHOICE && !rowform_select_ok(spot->judge->doc, spot->part->value, column->field)) {
        screendoc_say(spot->judge, spot->where, "each SelectOption value must be one of the column's states.");
    }
}

void screendoc_row_field_judge(const screendoc_spot *spot, const json_value_t *given) {
    static const char *const binding[] = {"@path"};
    if (!screendoc_row_input_kind(spot->part->value)) {
        screendoc_say(spot->judge, spot->where, "stands inside a list, so every row would write the same field. Put the input outside the list.");
        return;
    }
    if (!screendoc_only(spot->judge, spot->where, given, screendoc_names_text(binding, 1))) return;
    core_str_t path = screendoc_text(screendoc_get(given, "@path"));
    if (core_str_starts_with(path, core_str_from_cstr("/form/"))) {
        screendoc_say(spot->judge, spot->where, "stands inside a list, so every row would write the same field. Put the input outside the list.");
        return;
    }
    if (path.len == 0 || path.ptr[0] == '/') {
        screendoc_say(spot->judge, spot->where, "inside a row, use the relative path of a field column, not a path from the top.");
        return;
    }
    if (spot->part->shape != spot->part->table->shape) {
        const rows_list *list = rowform_list_of_shape(spot->part->table, spot->part->shape);
        if (list == NULL || list->parent != spot->part->table->shape) {
            screendoc_say(spot->judge, spot->where, "inputs stand only in the outer rows or a one-level nested list.");
            return;
        }
    }
    screendoc_column column = screendoc_column_named(spot, path);
    rowform_check_column(spot, &column);
}

static void rowform_list_shape(const screendoc_spot *spot, const screendoc_column *column, bool nested) {
    uint32_t fields = screendoc_shape_field_count(column->table, column->shape);
    if (fields == 0) {
        screendoc_say(spot->judge, spot->where, nested ? "this list has no columns marked as fields." : "this source has no columns marked as fields.");
    } else if (fields > SCREENDOC_ROW_CELLS_MAX) {
        screendoc_say(spot->judge, spot->where, nested ? "this list has more than 12 field columns." : "this source has more than 12 field columns.");
    } else if (!rows_table_ids(column->table, column->shape)) {
        screendoc_say(spot->judge, spot->where,
                      nested ? "this list has no \"id\" column for its rows." : "this source has no \"id\" column for its rows.");
    }
}

static void rowform_list_source(const screendoc_spot *spot, const screendoc_column *column) {
    if (!column->list || column->scope != SCREENDOC_ROW) {
        screendoc_say(spot->judge, spot->where, "takes {\"@path\":\"/<source>/rows\"} of a source in this block.");
        return;
    }
    rowform_list_shape(spot, column, false);
}

static void rowform_list_in_row(const screendoc_spot *spot, const json_value_t *given) {
    static const char *const binding[] = {"@path"};
    if (spot->part->shape != spot->part->table->shape) {
        screendoc_say(spot->judge, spot->where, "a button that sends rows stands outside the nested list.");
        return;
    }
    if (!screendoc_only(spot->judge, spot->where, given, screendoc_names_text(binding, 1))) return;
    core_str_t path = screendoc_text(screendoc_get(given, "@path"));
    if (path.len == 0 || path.ptr[0] == '/') {
        screendoc_say(spot->judge, spot->where,
                      "a button that sends /<source>/rows stands outside the rows; inside a row, use the relative path of a list of this row.");
        return;
    }
    screendoc_column column = screendoc_column_named(spot, path);
    if (!column.known) return;
    if (!column.list || column.scope != SCREENDOC_ROW) {
        screendoc_say(spot->judge, spot->where, "takes the relative path of a list of this row.");
        return;
    }
    rowform_list_shape(spot, &column, true);
}

void screendoc_list_take_judge(const screendoc_spot *spot, const json_value_t *given) {
    static const char *const binding[] = {"@path"};
    if (spot->part->scope == SCREENDOC_ROW) {
        rowform_list_in_row(spot, given);
        return;
    }
    if (spot->part->scope != SCREENDOC_TOP) {
        screendoc_say(spot->judge, spot->where, "a button that sends rows stands outside the rows.");
        return;
    }
    if (!screendoc_only(spot->judge, spot->where, given, screendoc_names_text(binding, 1))) return;
    core_str_t path = screendoc_text(screendoc_get(given, "@path"));
    if (path.len == 0 || path.ptr[0] != '/' || screendoc_page_fact(path) || core_str_starts_with(path, core_str_from_cstr("/form/"))) {
        screendoc_say(spot->judge, spot->where, "takes {\"@path\":\"/<source>/rows\"} of a source in this block.");
        return;
    }
    screendoc_column column = screendoc_column_named(spot, path);
    if (column.known) rowform_list_source(spot, &column);
}

static const screendoc_press *rowform_press_named(const screendoc_rules *rules, core_str_t name) {
    for (uint32_t index = 0; index < rules->press_count; index++) {
        if (core_str_eq(name, core_str_from_cstr(rules->presses[index].name))) return &rules->presses[index];
    }
    return NULL;
}

static void rowform_payload_check(screendoc_judge *judge, const screendoc_part *button, const char *field_name, core_str_t path) {
    if (path.len == 0 || path.ptr[0] != '/') return;
    core_str_t name = {.ptr = path.ptr + 1, .len = path.len - 1};
    core_str_t list = {0};
    core_str_halve(name, core_str_from_cstr("/"), &name, &list);
    const screendoc_source *source = screendoc_source_named(judge->doc, name);
    if (source == NULL || source->read == NULL || !core_str_eq(list, core_str_from_cstr("rows"))) return;
    uint64_t bytes = screendoc_row_payload_bytes(source->read->table, source->shown.columns, SCREENDOC_COLUMNS_MAX / SCREENDOC_MARK_BITS,
                                                 screendoc_source_rows_most(source));
    if (bytes <= SCREENDOC_PAYLOAD_MAX) return;
    screendoc_where where = {.what = "part", .name = button->name, .setting = core_str_from_cstr(field_name)};
    screendoc_say(judge, where, "this source could send more than 16384 bytes in one press. Lower rows or shorten field limits.");
}

static void rowform_list_payload_check(screendoc_judge *judge, const screendoc_part *button, const char *field_name, core_str_t path) {
    if (button->scope == SCREENDOC_TOP) {
        rowform_payload_check(judge, button, field_name, path);
        return;
    }
    if (button->scope != SCREENDOC_ROW || button->shape != button->table->shape || path.len == 0 || path.ptr[0] == '/') return;
    const rows_list *list = rows_table_list(button->table, button->shape, path);
    if (list == NULL) return;
    const screendoc_source *source = &judge->doc->sources[button->source];
    screendoc_row_cap cap = {.shape = list->shape, .rows_most = screendoc_list_rows_most(list), .columns = source->shown.columns,
                             .column_words = SCREENDOC_COLUMNS_MAX / SCREENDOC_MARK_BITS};
    if (screendoc_shape_payload_bytes(button->table, &cap) <= SCREENDOC_PAYLOAD_MAX) return;
    screendoc_where where = {.what = "part", .name = button->name, .setting = core_str_from_cstr(field_name)};
    screendoc_say(judge, where, "this list could send more than 16384 bytes in one press. Lower rows or shorten field limits.");
}

static bool rowform_button_sends(const screendoc_rules *rules, const screendoc_part *button, core_str_t target) {
    const json_value_t *event = screendoc_get(screendoc_get(button->value, "action"), "event");
    const json_value_t *context = screendoc_get(event, "context");
    const screendoc_press *press = rowform_press_named(rules, screendoc_text(screendoc_get(event, "name")));
    if (press == NULL || !press->fields || press->lists == 0) return false;
    uint32_t count = (uint32_t)press->take_count + press->may_count;
    for (uint32_t bit = 0; bit < count && bit < 32u; bit++) {
        if ((press->lists >> bit & 1u) == 0) continue;
        core_str_t path = screendoc_text(screendoc_get(screendoc_get(context, press->takes[bit]), "@path"));
        if (core_str_eq(path, target)) return true;
    }
    return false;
}

static bool rowform_list_has_button(const screendoc_judge *judge, const screendoc_part *input, const rows_list *list) {
    core_str_t target = core_str_from_cstr(list->name);
    for (uint32_t index = 0; index < judge->doc->part_count; index++) {
        const screendoc_part *part = &judge->doc->parts[index];
        if (!screendoc_is(part->value, "Button") || part->source != input->source) continue;
        if (part->scope != SCREENDOC_ROW || part->shape != list->parent) continue;
        if (rowform_button_sends(judge->rules, part, target)) return true;
    }
    return false;
}

static void rowform_button_check(screendoc_judge *judge, const screendoc_part *button) {
    const json_value_t *event = screendoc_get(screendoc_get(button->value, "action"), "event");
    const json_value_t *context = screendoc_get(event, "context");
    const screendoc_press *press = rowform_press_named(judge->rules, screendoc_text(screendoc_get(event, "name")));
    if (press == NULL || !press->fields || press->lists == 0) return;
    uint32_t count = (uint32_t)press->take_count + press->may_count;
    for (uint32_t bit = 0; bit < count && bit < 32u; bit++) {
        if ((press->lists >> bit & 1u) == 0) continue;
        core_str_t path = screendoc_text(screendoc_get(screendoc_get(context, press->takes[bit]), "@path"));
        rowform_list_payload_check(judge, button, press->takes[bit], path);
    }
}

static void rowform_nested_input_check(screendoc_judge *judge, const screendoc_part *part) {
    if (part->shape == part->table->shape) return;
    const rows_list *list = rowform_list_of_shape(part->table, part->shape);
    if (list == NULL || list->parent != part->table->shape) return;
    if (rowform_list_has_button(judge, part, list)) return;
    screendoc_say(judge, (screendoc_where){.what = "part", .name = part->name},
                  "stands in a nested list that no button of its row sends.");
}

void screendoc_row_forms_judge(screendoc_judge *judge) {
    for (uint32_t index = 0; index < judge->doc->part_count; index++) {
        const screendoc_part *part = &judge->doc->parts[index];
        if (part->scope == SCREENDOC_ROW && screendoc_row_input_kind(part->value)) {
            if (!rows_table_ids(part->table, part->shape)) {
                screendoc_say(judge, (screendoc_where){.what = "part", .name = part->name},
                              "is an input in rows without an \"id\". Add an \"id\" column to the read.");
            }
            rowform_nested_input_check(judge, part);
        }
        if (screendoc_is(part->value, "Button")) rowform_button_check(judge, part);
    }
}
