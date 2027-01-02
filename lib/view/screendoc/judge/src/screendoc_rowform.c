#include "lib/view/screendoc/judge/screendoc_judge.h"

enum { ROWFORM_CAP_OVER = SCREENDOC_PAYLOAD_MAX + 1u, ROWFORM_DATETIME_BYTES = 32u, ROWFORM_CONTROL_LIMIT = 0x20u, ROWFORM_ESC_BYTES = 6u,
       ROWFORM_OPTION_DIGITS = 9u };

static uint64_t rowform_add_sat(uint64_t left, uint64_t right) {
    return right > ROWFORM_CAP_OVER || left > ROWFORM_CAP_OVER - right ? ROWFORM_CAP_OVER : left + right;
}

static uint64_t rowform_mul_sat(uint64_t left, uint64_t right) {
    if (left == 0 || right == 0) return 0;
    return left > ROWFORM_CAP_OVER / right ? ROWFORM_CAP_OVER : left * right;
}

static bool rowform_shown(const uint64_t *columns, uint32_t column_words, uint32_t index) {
    uint32_t word = index / SCREENDOC_MARK_BITS;
    return word < column_words && (columns[word] >> (index % SCREENDOC_MARK_BITS) & 1u) != 0;
}

static bool rowform_display_words(const rows_field *column) {
    return column->kind == ROWS_COLUMN_WORDS && column->field == ROWS_FIELD_NONE && column->whole == 0;
}

static uint64_t rowform_str_bytes(core_str_t text) {
    uint64_t total = 2u;
    for (size_t index = 0; index < text.len; index++) {
        unsigned char byte = (unsigned char)text.ptr[index];
        uint64_t add = byte < ROWFORM_CONTROL_LIMIT ? ROWFORM_ESC_BYTES : (byte == '"' || byte == '\\' ? 2u : 1u);
        total = rowform_add_sat(total, add);
    }
    return total;
}

static uint64_t rowform_literal_bytes(const json_value_t *value) {
    core_str_t text = {0};
    json_type_t kind = json_type(value);
    if (kind == JSON_STRING) return json_get_str(value, &text) ? rowform_str_bytes(text) : 2u;
    if (kind == JSON_NUMBER) return json_number_text(value, &text) ? text.len : 17u;
    if (kind == JSON_BOOL) return 5u;
    return kind == JSON_NULL ? 4u : 0u;
}

static uint64_t rowform_state_bytes(const char *states) {
    core_str_t left = core_str_from_cstr(states);
    core_str_t word = {0};
    uint64_t longest = 2u;
    while (rows_state_next(&left, &word)) {
        uint64_t size = rowform_str_bytes(word);
        if (size > longest) longest = size;
    }
    return longest;
}

static uint64_t rowform_words_bytes(const rows_field *column) {
    if (column->whole != 0) return SCREENDOC_WHOLE_BYTES + 2u;
    if (column->field == ROWS_FIELD_WORDS) return rowform_add_sat(rowform_mul_sat(column->field_bytes, ROWFORM_ESC_BYTES), 2u);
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

static bool rowform_has_signin_field(const rows_table *table, uint32_t shape) {
    for (uint32_t index = 0; index < table->column_count; index++) {
        const rows_field *column = &table->columns[index];
        if (column->shape == shape && column->field != ROWS_FIELD_NONE && column->class == ROWS_CLASS_SIGNIN) return true;
    }
    return false;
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
        uint64_t entry = rowform_add_sat(core_str_from_cstr(column->name).len + 4u, rowform_value_bytes(column));
        per_row = rowform_add_sat(per_row, entry);
    }
    return rowform_add_sat(SCREENDOC_PAYLOAD_ENVELOPE, rowform_mul_sat(cap->rows_most, per_row));
}

uint64_t screendoc_row_payload_bytes(const rows_table *table, const uint64_t *columns, uint32_t column_words, uint32_t rows_most) {
    screendoc_row_cap cap = {.shape = table->shape, .rows_most = rows_most, .columns = columns, .column_words = column_words};
    return screendoc_shape_payload_bytes(table, &cap);
}

static uint64_t rowform_select_bytes(const screendoc *doc, const json_value_t *part) {
    const json_value_t *children = screendoc_get(part, "children");
    uint64_t longest = 2u;
    for (size_t index = 0; json_type(children) == JSON_ARRAY && index < json_len(children); index++) {
        uint32_t place = screendoc_part_named(doc, screendoc_text(json_at(children, index)));
        if (place >= doc->part_count) continue;
        uint64_t size = rowform_str_bytes(screendoc_text(screendoc_get(doc->parts[place].value, "value")));
        if (size > longest) longest = size;
    }
    return longest;
}

static uint64_t rowform_form_input_bytes(const screendoc *doc, core_str_t path) {
    uint64_t words_max = (uint64_t)ROWS_FIELD_WORDS_MAX * ROWFORM_ESC_BYTES + 2u;
    for (uint32_t index = 0; index < doc->part_count; index++) {
        const json_value_t *part = doc->parts[index].value;
        if (!core_str_eq(screendoc_text(screendoc_get(screendoc_get(part, "value"), "@path")), path)) continue;
        if (screendoc_is(part, "CheckBox")) return 5u;
        if (screendoc_is(part, "MoneyInput")) return 17u;
        if (screendoc_is(part, "DateTimeInput")) return ROWFORM_DATETIME_BYTES;
        if (screendoc_is(part, "Select")) return rowform_select_bytes(doc, part);
        bool numeric = core_str_eq(screendoc_text(screendoc_get(part, "variant")), core_str_from_cstr("number"));
        return numeric ? 17u : words_max;
    }
    return words_max;
}

static uint64_t rowform_context_path_bytes(const screendoc *doc, const screendoc_part *button, core_str_t path) {
    if (core_str_starts_with(path, core_str_from_cstr("/form/"))) return rowform_form_input_bytes(doc, path);
    if (screendoc_page_fact(path)) return ROWFORM_DATETIME_BYTES;
    if (button->scope != SCREENDOC_ROW) return 0u;
    const rows_field *column = rows_table_column(button->table, button->shape, path);
    if (column == NULL) return 0u;
    if (rowform_display_words(column)) return (uint64_t)SCREENDOC_DISPLAY_WORDS_BYTES * ROWFORM_ESC_BYTES + 2u;
    return rowform_value_bytes(column);
}

uint64_t screendoc_context_extra_bytes(const screendoc *doc, const screendoc_part *button, const json_value_t *context,
                                       const screendoc_press *press) {
    uint64_t total = 0u;
    uint32_t count = (uint32_t)press->take_count + press->may_count;
    for (uint32_t bit = 0; bit < count && bit < 32u; bit++) {
        if ((press->lists >> bit & 1u) != 0) continue;
        core_str_t key = core_str_from_cstr(press->takes[bit]);
        const json_value_t *given = json_obj_get(context, key);
        if (given == NULL) continue;
        uint64_t value = json_type(given) == JSON_OBJECT ? rowform_context_path_bytes(doc, button, screendoc_text(screendoc_get(given, "@path")))
                                                         : rowform_literal_bytes(given);
        total = rowform_add_sat(total, rowform_add_sat(key.len + 4u, value));
    }
    return total;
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
        if (value.ptr[index] < '0' || value.ptr[index] > '9') return false;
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
        screendoc_say(spot->judge, spot->where, "must list at least one SelectOption, and each SelectOption value must be one of the column's states, or digits for a number.");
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

static uint64_t rowform_source_bytes(const screendoc_judge *judge, core_str_t path) {
    if (path.len == 0 || path.ptr[0] != '/') return 0u;
    core_str_t name = {.ptr = path.ptr + 1, .len = path.len - 1};
    core_str_t list = {0};
    core_str_halve(name, core_str_from_cstr("/"), &name, &list);
    const screendoc_source *source = screendoc_source_named(judge->doc, name);
    if (source == NULL || source->read == NULL || !core_str_eq(list, core_str_from_cstr("rows"))) return 0u;
    uint64_t size = screendoc_row_payload_bytes(source->read->table, source->shown.columns, SCREENDOC_COLUMNS_MAX / SCREENDOC_MARK_BITS,
                                                screendoc_source_rows_most(source));
    return size > SCREENDOC_PAYLOAD_ENVELOPE ? size - SCREENDOC_PAYLOAD_ENVELOPE : 0u;
}

static uint64_t rowform_list_entry_bytes(const screendoc_judge *judge, const screendoc_part *button, core_str_t path) {
    if (button->scope == SCREENDOC_TOP) return rowform_source_bytes(judge, path);
    if (button->scope != SCREENDOC_ROW || button->shape != button->table->shape || path.len == 0 || path.ptr[0] == '/') return 0u;
    const rows_list *list = rows_table_list(button->table, button->shape, path);
    if (list == NULL) return 0u;
    const screendoc_source *source = &judge->doc->sources[button->source];
    screendoc_row_cap cap = {.shape = list->shape, .rows_most = screendoc_list_rows_most(list), .columns = source->shown.columns,
                             .column_words = SCREENDOC_COLUMNS_MAX / SCREENDOC_MARK_BITS};
    uint64_t size = screendoc_shape_payload_bytes(button->table, &cap);
    return size > SCREENDOC_PAYLOAD_ENVELOPE ? size - SCREENDOC_PAYLOAD_ENVELOPE : 0u;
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

static void rowform_button_signin_check(screendoc_judge *judge, const screendoc_part *button, const json_value_t *context,
                                        const screendoc_press *press) {
    if (button->scope != SCREENDOC_ROW) return;
    uint32_t count = (uint32_t)press->take_count + press->may_count;
    for (uint32_t bit = 0; bit < count && bit < 32u; bit++) {
        if ((press->lists >> bit & 1u) != 0) continue;
        core_str_t key = core_str_from_cstr(press->takes[bit]);
        core_str_t path = screendoc_text(screendoc_get(json_obj_get(context, key), "@path"));
        const rows_field *column = path.len > 0 && path.ptr[0] != '/' ? rows_table_column(button->table, button->shape, path) : NULL;
        if (column == NULL || column->class != ROWS_CLASS_SIGNIN) continue;
        screendoc_where where = {.what = "part", .name = button->name, .setting = key};
        screendoc_say(judge, where, "a sign-in column cannot be sent by a button in rows.");
    }
}

static void rowform_button_check(screendoc_judge *judge, const screendoc_part *button) {
    const json_value_t *event = screendoc_get(screendoc_get(button->value, "action"), "event");
    const json_value_t *context = screendoc_get(event, "context");
    const screendoc_press *press = rowform_press_named(judge->rules, screendoc_text(screendoc_get(event, "name")));
    if (press == NULL || !press->fields) return;
    rowform_button_signin_check(judge, button, context, press);
    if (press->lists == 0) return;
    uint64_t total = rowform_add_sat(SCREENDOC_PAYLOAD_ENVELOPE, screendoc_context_extra_bytes(judge->doc, button, context, press));
    uint32_t count = (uint32_t)press->take_count + press->may_count;
    for (uint32_t bit = 0; bit < count && bit < 32u; bit++) {
        if ((press->lists >> bit & 1u) == 0) continue;
        core_str_t key = core_str_from_cstr(press->takes[bit]);
        core_str_t path = screendoc_text(screendoc_get(json_obj_get(context, key), "@path"));
        if (path.len == 0) continue;
        total = rowform_add_sat(total, rowform_add_sat(key.len + 4u, rowform_list_entry_bytes(judge, button, path)));
    }
    if (total <= SCREENDOC_PAYLOAD_MAX) return;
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
