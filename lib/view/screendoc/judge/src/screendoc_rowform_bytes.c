#include "lib/base/core/narrow.h"
#include "lib/view/screendoc/judge/src/screendoc_rowform_internal.h"

enum {
    ROWFORM_DATETIME_BYTES = 32u,
    ROWFORM_CONTROL_LIMIT = 0x20u,
    ROWFORM_ESC_BYTES = 6u,
    ROWFORM_QUOTE_BYTES = 2u,
    ROWFORM_PLAIN_BYTES = 1u,
    ROWFORM_NUMBER_BYTES = 17u,
    ROWFORM_BOOL_BYTES = 5u,
    ROWFORM_NULL_BYTES = 4u,
    ROWFORM_DAY_CLOCK_BYTES = 10u,
    ROWFORM_IDENTITY_BYTES = 66u,
    ROWFORM_OBJECT_OVERHEAD = 3u
};

uint64_t rowform_add_sat(uint64_t left, uint64_t right) {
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
    uint64_t total = ROWFORM_QUOTE_BYTES;
    for (size_t index = 0; index < text.len; index++) {
        unsigned char byte = (unsigned char)text.ptr[index];
        uint64_t add = byte < ROWFORM_CONTROL_LIMIT ? ROWFORM_ESC_BYTES : (byte == '"' || byte == '\\' ? ROWFORM_QUOTE_BYTES : ROWFORM_PLAIN_BYTES);
        total = rowform_add_sat(total, add);
    }
    return total;
}

static uint64_t rowform_literal_bytes(const json_value_t *value) {
    core_str_t text = {0};
    json_type_t kind = json_type(value);
    if (kind == JSON_STRING) return json_get_str(value, &text) ? rowform_str_bytes(text) : ROWFORM_QUOTE_BYTES;
    if (kind == JSON_NUMBER) return json_number_text(value, &text) ? text.len : ROWFORM_NUMBER_BYTES;
    if (kind == JSON_BOOL) return ROWFORM_BOOL_BYTES;
    return kind == JSON_NULL ? ROWFORM_NULL_BYTES : 0u;
}

static uint64_t rowform_state_bytes(const char *states) {
    core_str_t left = core_str_from_cstr(states);
    core_str_t word = {0};
    uint64_t longest = ROWFORM_QUOTE_BYTES;
    while (rows_state_next(&left, &word)) {
        uint64_t size = rowform_str_bytes(word);
        if (size > longest) longest = size;
    }
    return longest;
}

static uint64_t rowform_words_bytes(const rows_field *column) {
    if (column->whole != 0) return SCREENDOC_WHOLE_BYTES + ROWFORM_QUOTE_BYTES;
    if (column->field == ROWS_FIELD_WORDS) return rowform_add_sat(rowform_mul_sat(column->field_bytes, ROWFORM_ESC_BYTES), ROWFORM_QUOTE_BYTES);
    return SCREENDOC_DISPLAY_WORDS_BYTES + ROWFORM_QUOTE_BYTES;
}

static uint64_t rowform_value_bytes(const rows_field *column) {
    switch (column->kind) {
    case ROWS_COLUMN_SWITCH: return ROWFORM_BOOL_BYTES;
    case ROWS_COLUMN_MONEY:
    case ROWS_COLUMN_NUMBER:
    case ROWS_COLUMN_MOMENT: return ROWFORM_NUMBER_BYTES;
    case ROWS_COLUMN_DAY:
    case ROWS_COLUMN_CLOCK: return ROWFORM_DAY_CLOCK_BYTES;
    case ROWS_COLUMN_STATE: return rowform_state_bytes(column->states);
    case ROWS_COLUMN_IDENTITY: return ROWFORM_IDENTITY_BYTES;
    case ROWS_COLUMN_WORDS: return rowform_words_bytes(column);
    default: return ROWFORM_IDENTITY_BYTES;
    }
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

static bool rowform_rows_limit(int64_t rows, uint32_t *out) {
    if (rows < 1 || rows > SCREENDOC_ROWS_MAX) return false;
    return core_narrow_u32((uint64_t)rows, out);
}

uint32_t screendoc_source_rows_most(const screendoc_source *source) {
    int64_t rows = 0;
    uint32_t limit = 0;
    if (json_get_i64(screendoc_get(source->value, "rows"), &rows) && rowform_rows_limit(rows, &limit)) return limit;
    return SCREENDOC_ROWS_MAX;
}

uint64_t screendoc_shape_payload_bytes(const rows_table *table, const screendoc_row_cap *cap) {
    uint64_t per_row = ROWFORM_OBJECT_OVERHEAD;
    for (uint32_t index = 0; index < table->column_count; index++) {
        const rows_field *column = &table->columns[index];
        bool is_id = core_str_eq(core_str_from_cstr(column->name), core_str_from_cstr("id"));
        if (column->shape != cap->shape) continue;
        if (!is_id && column->field == ROWS_FIELD_NONE && !rowform_shown(cap->columns, cap->column_words, index)) continue;
        uint64_t entry = rowform_add_sat(core_str_from_cstr(column->name).len + ROWFORM_MEMBER_OVERHEAD, rowform_value_bytes(column));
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
    uint64_t longest = ROWFORM_QUOTE_BYTES;
    for (size_t index = 0; json_type(children) == JSON_ARRAY && index < json_len(children); index++) {
        uint32_t place = screendoc_part_named(doc, screendoc_text(json_at(children, index)));
        if (place >= doc->part_count) continue;
        uint64_t size = rowform_str_bytes(screendoc_text(screendoc_get(doc->parts[place].value, "value")));
        if (size > longest) longest = size;
    }
    return longest;
}

static uint64_t rowform_form_input_bytes(const screendoc *doc, core_str_t path) {
    uint64_t words_max = (uint64_t)ROWS_FIELD_WORDS_MAX * ROWFORM_ESC_BYTES + ROWFORM_QUOTE_BYTES;
    for (uint32_t index = 0; index < doc->part_count; index++) {
        const json_value_t *part = doc->parts[index].value;
        if (!core_str_eq(screendoc_text(screendoc_get(screendoc_get(part, "value"), "@path")), path)) continue;
        if (screendoc_is(part, "CheckBox")) return ROWFORM_BOOL_BYTES;
        if (screendoc_is(part, "MoneyInput")) return ROWFORM_NUMBER_BYTES;
        if (screendoc_is(part, "DateTimeInput")) return ROWFORM_DATETIME_BYTES;
        if (screendoc_is(part, "Select")) return rowform_select_bytes(doc, part);
        bool numeric = core_str_eq(screendoc_text(screendoc_get(part, "variant")), core_str_from_cstr("number"));
        return numeric ? ROWFORM_NUMBER_BYTES : words_max;
    }
    return words_max;
}

static uint64_t rowform_context_path_bytes(const screendoc *doc, const screendoc_part *button, core_str_t path) {
    if (core_str_starts_with(path, core_str_from_cstr("/form/"))) return rowform_form_input_bytes(doc, path);
    if (screendoc_page_fact(path)) return ROWFORM_DATETIME_BYTES;
    if (button->scope != SCREENDOC_ROW) return 0u;
    const rows_field *column = rows_table_column(button->table, button->shape, path);
    if (column == NULL) return 0u;
    if (rowform_display_words(column)) return (uint64_t)SCREENDOC_DISPLAY_WORDS_BYTES * ROWFORM_ESC_BYTES + ROWFORM_QUOTE_BYTES;
    return rowform_value_bytes(column);
}

uint64_t screendoc_context_extra_bytes(const screendoc *doc, const screendoc_part *button, const json_value_t *context,
                                       const screendoc_press *press) {
    uint64_t total = 0u;
    uint32_t count = (uint32_t)press->take_count + press->may_count;
    for (uint32_t bit = 0; bit < count && bit < ROWFORM_MASK_BITS; bit++) {
        if ((press->lists >> bit & 1u) != 0) continue;
        core_str_t key = core_str_from_cstr(press->takes[bit]);
        const json_value_t *given = json_obj_get(context, key);
        if (given == NULL) continue;
        uint64_t value = json_type(given) == JSON_OBJECT ? rowform_context_path_bytes(doc, button, screendoc_text(screendoc_get(given, "@path")))
                                                         : rowform_literal_bytes(given);
        total = rowform_add_sat(total, rowform_add_sat(key.len + ROWFORM_MEMBER_OVERHEAD, value));
    }
    return total;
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

uint64_t rowform_list_entry_bytes(const screendoc_judge *judge, const screendoc_part *button, core_str_t path) {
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
