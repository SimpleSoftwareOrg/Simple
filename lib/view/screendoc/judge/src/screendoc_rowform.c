#include "lib/view/screendoc/judge/src/screendoc_rowform_internal.h"

enum { ROWFORM_OPTION_DIGITS = 9u };

static const rows_list *rowform_list_of_shape(const rows_table *table, uint32_t shape) {
    for (uint32_t index = 0; index < table->list_count; index++) {
        if (table->lists[index].shape == shape) return &table->lists[index];
    }
    return NULL;
}

static bool rowform_has_signin_field(const rows_table *table, uint32_t shape) {
    for (uint32_t index = 0; index < table->column_count; index++) {
        const rows_field *column = &table->columns[index];
        if (column->shape == shape && column->field != ROWS_FIELD_NONE && column->class == ROWS_CLASS_SIGNIN) return true;
    }
    return false;
}

bool screendoc_row_input_kind(const json_value_t *part) {
    return screendoc_is(part, "TextField") || screendoc_is(part, "MoneyInput") || screendoc_is(part, "Select") || screendoc_is(part, "CheckBox");
}

static bool rowform_matches(const json_value_t *part, const rows_field *field) {
    bool numeric = core_str_eq(screendoc_text(screendoc_get(part, "variant")), core_str_from_cstr("number"));
    switch (field->field) {
    case ROWS_FIELD_WORDS: return screendoc_is(part, "TextField") && !numeric;
    case ROWS_FIELD_NUMBER: return (screendoc_is(part, "TextField") && numeric) || screendoc_is(part, "Select");
    case ROWS_FIELD_MONEY: return screendoc_is(part, "MoneyInput");
    case ROWS_FIELD_CHOICE: return screendoc_is(part, "Select");
    case ROWS_FIELD_YES: return screendoc_is(part, "CheckBox");
    default: return false;
    }
}

static bool rowform_option_ok(const rows_field *field, core_str_t value) {
    if (field->field == ROWS_FIELD_CHOICE) return rows_state_known(field, value);
    for (size_t index = 0; index < value.len; index++) {
        unsigned char byte = (unsigned char)value.ptr[index];
        if (byte < '0' || byte > '9') return false;
    }
    return value.len > 0 && value.len <= ROWFORM_OPTION_DIGITS;
}

static bool rowform_select_ok(const screendoc *doc, const json_value_t *part, const rows_field *field) {
    const json_value_t *children = screendoc_get(part, "children");
    if (json_type(children) != JSON_ARRAY || json_len(children) == 0) return false;
    for (size_t index = 0; index < json_len(children); index++) {
        uint32_t place = screendoc_part_named(doc, screendoc_text(json_at(children, index)));
        if (place >= doc->part_count || !screendoc_is(doc->parts[place].value, "SelectOption")) return false;
        core_str_t value = screendoc_text(screendoc_get(doc->parts[place].value, "value"));
        if (!rowform_option_ok(field, value)) return false;
    }
    return true;
}

static void rowform_check_column(const screendoc_spot *spot, const screendoc_column *column) {
    if (!column->known) return;
    if (column->list || column->field == NULL || column->field->field == ROWS_FIELD_NONE) {
        screendoc_say(spot->judge, spot->where, "is not marked as a field column by this read.");
    } else if (column->field->class == ROWS_CLASS_SIGNIN) {
        screendoc_say(spot->judge, spot->where, "a sign-in column cannot be an input field in rows.");
    } else if (!rowform_matches(spot->part->value, column->field)) {
        screendoc_say(spot->judge, spot->where, "this input does not match the kind of the field column.");
    } else if (screendoc_is(spot->part->value, "Select") && !rowform_select_ok(spot->judge->doc, spot->part->value, column->field)) {
        screendoc_say(spot->judge, spot->where,
                      "must list at least one SelectOption, and each SelectOption value must be one of the column's states, or digits for a number.");
    }
}

static bool rowform_path_fits(const screendoc_spot *spot, core_str_t path) {
    if (core_str_starts_with(path, core_str_from_cstr("/form/"))) {
        screendoc_say(spot->judge, spot->where, "stands inside a list, so every row would write the same field. Put the input outside the list.");
        return false;
    }
    if (path.len == 0 || path.ptr[0] == '/') {
        screendoc_say(spot->judge, spot->where, "inside a row, use the relative path of a field column, not a path from the top.");
        return false;
    }
    return true;
}

static bool rowform_depth_fits(const screendoc_spot *spot) {
    if (spot->part->shape == spot->part->table->shape) return true;
    const rows_list *list = rowform_list_of_shape(spot->part->table, spot->part->shape);
    if (list != NULL && list->parent == spot->part->table->shape) return true;
    screendoc_say(spot->judge, spot->where, "inputs stand only in the outer rows or a one-level nested list.");
    return false;
}

void screendoc_row_field_judge(const screendoc_spot *spot, const json_value_t *given) {
    static const char *const binding[] = {"@path"};
    if (!screendoc_row_input_kind(spot->part->value)) {
        screendoc_say(spot->judge, spot->where, "stands inside a list, so every row would write the same field. Put the input outside the list.");
        return;
    }
    if (!screendoc_only(spot->judge, spot->where, given, screendoc_names_text(binding, 1))) return;
    core_str_t path = screendoc_text(screendoc_get(given, "@path"));
    if (!rowform_path_fits(spot, path) || !rowform_depth_fits(spot)) return;
    screendoc_column column = screendoc_column_named(spot, path);
    rowform_check_column(spot, &column);
}

static void rowform_list_shape(const screendoc_spot *spot, const screendoc_column *column, bool nested) {
    uint32_t fields = screendoc_shape_field_count(column->table, column->shape);
    if (fields == 0) {
        screendoc_say(spot->judge, spot->where, nested ? "this list has no columns marked as fields." : "this source has no columns marked as fields.");
    } else if (fields > SCREENDOC_ROW_CELLS_MAX) {
        screendoc_say(spot->judge, spot->where, nested ? "this list has more than 12 field columns." : "this source has more than 12 field columns.");
    } else if (rowform_has_signin_field(column->table, column->shape)) {
        screendoc_say(spot->judge, spot->where, "a sign-in column cannot be an input field in rows.");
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

static void rowform_nested_list(const screendoc_spot *spot, core_str_t path) {
    screendoc_column column = screendoc_column_named(spot, path);
    if (!column.known) return;
    if (!column.list || column.scope != SCREENDOC_ROW) {
        screendoc_say(spot->judge, spot->where, "takes the relative path of a list of this row.");
        return;
    }
    rowform_list_shape(spot, &column, true);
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
    rowform_nested_list(spot, path);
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

static bool rowform_button_sends(const screendoc_rules *rules, const screendoc_part *button, core_str_t target) {
    const json_value_t *event = screendoc_get(screendoc_get(button->value, "action"), "event");
    const json_value_t *context = screendoc_get(event, "context");
    const screendoc_press *press = rowform_press_named(rules, screendoc_text(screendoc_get(event, "name")));
    if (press == NULL || !press->fields || press->lists == 0) return false;
    uint32_t count = (uint32_t)press->take_count + press->may_count;
    for (uint32_t bit = 0; bit < count && bit < ROWFORM_MASK_BITS; bit++) {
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

static void rowform_button_signin_check(screendoc_judge *judge, const screendoc_part *button, const json_value_t *context,
                                        const screendoc_press *press) {
    if (button->scope != SCREENDOC_ROW) return;
    uint32_t count = (uint32_t)press->take_count + press->may_count;
    for (uint32_t bit = 0; bit < count && bit < ROWFORM_MASK_BITS; bit++) {
        if ((press->lists >> bit & 1u) != 0) continue;
        core_str_t key = core_str_from_cstr(press->takes[bit]);
        core_str_t path = screendoc_text(screendoc_get(json_obj_get(context, key), "@path"));
        const rows_field *column = path.len > 0 && path.ptr[0] != '/' ? rows_table_column(button->table, button->shape, path) : NULL;
        if (column == NULL || column->class != ROWS_CLASS_SIGNIN) continue;
        screendoc_where where = {.what = "part", .name = button->name, .setting = key};
        screendoc_say(judge, where, "a sign-in column cannot be sent by a button in rows.");
    }
}

static uint64_t rowform_button_lists_bytes(const screendoc_judge *judge, const screendoc_part *button, const json_value_t *context,
                                           const screendoc_press *press) {
    uint64_t total = rowform_add_sat(SCREENDOC_PAYLOAD_ENVELOPE, screendoc_context_extra_bytes(judge->doc, button, context, press));
    uint32_t count = (uint32_t)press->take_count + press->may_count;
    for (uint32_t bit = 0; bit < count && bit < ROWFORM_MASK_BITS; bit++) {
        if ((press->lists >> bit & 1u) == 0) continue;
        core_str_t key = core_str_from_cstr(press->takes[bit]);
        core_str_t path = screendoc_text(screendoc_get(json_obj_get(context, key), "@path"));
        if (path.len == 0) continue;
        total = rowform_add_sat(total, rowform_add_sat(key.len + ROWFORM_MEMBER_OVERHEAD, rowform_list_entry_bytes(judge, button, path)));
    }
    return total;
}

static void rowform_button_check(screendoc_judge *judge, const screendoc_part *button) {
    const json_value_t *event = screendoc_get(screendoc_get(button->value, "action"), "event");
    const json_value_t *context = screendoc_get(event, "context");
    const screendoc_press *press = rowform_press_named(judge->rules, screendoc_text(screendoc_get(event, "name")));
    if (press == NULL || !press->fields) return;
    rowform_button_signin_check(judge, button, context, press);
    if (press->lists == 0) return;
    if (rowform_button_lists_bytes(judge, button, context, press) <= SCREENDOC_PAYLOAD_MAX) return;
    screendoc_say(judge, (screendoc_where){.what = "part", .name = button->name},
                  "this button could send more than 16384 bytes in one press. Lower rows or shorten field limits.");
}

static core_str_t rowform_input_path(const screendoc_part *part) {
    return screendoc_text(screendoc_get(screendoc_get(part->value, "value"), "@path"));
}

static bool rowform_duplicate_input(const screendoc *doc, uint32_t place) {
    const screendoc_part *part = &doc->parts[place];
    core_str_t path = rowform_input_path(part);
    if (path.len == 0 || path.ptr[0] == '/') return false;
    for (uint32_t earlier = 0; earlier < place; earlier++) {
        const screendoc_part *other = &doc->parts[earlier];
        if (other->scope != SCREENDOC_ROW || !screendoc_row_input_kind(other->value)) continue;
        if (other->source != part->source || other->shape != part->shape) continue;
        if (core_str_eq(rowform_input_path(other), path)) return true;
    }
    return false;
}

static void rowform_input_shape_check(screendoc_judge *judge, const screendoc_part *part) {
    const screendoc_source *source = &judge->doc->sources[part->source];
    bool nested = part->shape != part->table->shape;
    const rows_list *list = nested ? rowform_list_of_shape(part->table, part->shape) : NULL;
    uint32_t rows_most = nested ? screendoc_list_rows_most(list) : screendoc_source_rows_most(source);
    screendoc_row_cap cap = {.shape = part->shape, .rows_most = rows_most, .columns = source->shown.columns,
                             .column_words = SCREENDOC_COLUMNS_MAX / SCREENDOC_MARK_BITS};
    screendoc_where where = {.what = "part", .name = part->name};
    if (screendoc_shape_field_count(part->table, part->shape) > SCREENDOC_ROW_CELLS_MAX) {
        screendoc_say(judge, where, nested ? "this list has more than 12 field columns." : "this source has more than 12 field columns.");
    } else if (rowform_has_signin_field(part->table, part->shape)) {
        screendoc_say(judge, where, "a sign-in column cannot be an input field in rows.");
    } else if (screendoc_shape_payload_bytes(part->table, &cap) > SCREENDOC_PAYLOAD_MAX) {
        screendoc_say(judge, where, nested ? "this list could send more than 16384 bytes in one press. Lower rows or shorten field limits."
                                           : "this source could send more than 16384 bytes in one press. Lower rows or shorten field limits.");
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
            if (rowform_duplicate_input(judge->doc, index)) {
                screendoc_say(judge, (screendoc_where){.what = "part", .name = part->name},
                              "is a second input for the same column in this row.");
            }
            rowform_input_shape_check(judge, part);
            rowform_nested_input_check(judge, part);
        }
        if (screendoc_is(part->value, "Button")) rowform_button_check(judge, part);
    }
}
