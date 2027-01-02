#include "lib/view/pageblocks/bound/src/pageblocks_bound_internal.h"

enum { BIND_ROWS_BITS = 64 };

static bool bind_rows_shows(const uint64_t *columns, uint32_t index) {
    return index < ROWS_BOUND_COLUMNS && (columns[index / BIND_ROWS_BITS] >> (index % BIND_ROWS_BITS) & 1u) != 0;
}

static bool bind_rows_id_ok(const rows_table *table, const uint64_t *columns, uint32_t shape, uint32_t *classes) {
    for (uint32_t index = 0; index < table->column_count; index++) {
        const rows_field *column = &table->columns[index];
        if (column->shape != shape || !core_str_eq(core_str_from_cstr(column->name), core_str_from_cstr("id"))) continue;
        if (!bind_rows_shows(columns, index) || column->kind != ROWS_COLUMN_IDENTITY) return false;
        if (column->rank != ROWS_RANK_ALWAYS || column->class == ROWS_CLASS_SIGNIN) return false;
        *classes |= UINT32_C(1) << column->class;
        return true;
    }
    return false;
}

const screendoc_press *pageblocks_press_named(const screendoc_rules *rules, core_str_t name) {
    for (uint32_t index = 0; index < rules->press_count; index++) {
        if (core_str_eq(name, core_str_from_cstr(rules->presses[index].name))) return &rules->presses[index];
    }
    return NULL;
}

bool pageblocks_field_place(const screendoc_press *press, core_str_t name, uint32_t *field) {
    uint32_t count = (uint32_t)press->take_count + press->may_count;
    for (uint32_t index = 0; index < count; index++) {
        if (!core_str_eq(name, core_str_from_cstr(press->takes[index]))) continue;
        *field = index;
        return true;
    }
    return false;
}

bool pageblocks_row_kind_fits(const screendoc_press *press, uint32_t field, uint8_t kind) {
    uint32_t bit = UINT32_C(1) << field;
    if (kind == ROWS_COLUMN_DAY) return (press->days & bit) != 0 && ((press->money | press->ids | press->lists) & bit) == 0;
    if (kind == ROWS_COLUMN_IDENTITY) return (press->ids & bit) != 0 && ((press->money | press->days | press->lists) & bit) == 0;
    return false;
}

static const screendoc_press *bind_rows_press(const screendoc_rules *rules, const json_value_t *event) {
    core_str_t name = {0};
    if (!json_get_str(json_obj_get(event, core_str_from_cstr("name")), &name)) return NULL;
    return pageblocks_press_named(rules, name);
}

static const screendoc_press *bind_rows_field_press(const screendoc_rules *rules, const json_value_t *event, const json_value_t **context) {
    const screendoc_press *press = bind_rows_press(rules, event);
    *context = json_obj_get(event, core_str_from_cstr("context"));
    if (press == NULL || !press->fields || press->at_once != NULL) return NULL;
    return press;
}

const screendoc_press *pageblocks_asked_press(const screendoc_rules *rules, const screendoc_part *part, const json_value_t **context) {
    const json_value_t *event = json_obj_get(json_obj_get(part->value, core_str_from_cstr("action")), core_str_from_cstr("event"));
    const screendoc_press *press = bind_rows_field_press(rules, event, context);
    if (press == NULL || (*context != NULL && json_type(*context) != JSON_OBJECT)) return NULL;
    return press;
}

static bool bind_row_field(pageblocks_bind_form *form, uint32_t field, core_str_t path) {
    const rows_field *column = rows_table_column(form->table, form->shape, path);
    if (field >= BIND_PRESS_BITS || column == NULL || column->rank != ROWS_RANK_ALWAYS) return false;
    if (column->class == ROWS_CLASS_SIGNIN || !pageblocks_row_kind_fits(form->press, field, column->kind)) return false;
    form->classes |= UINT32_C(1) << column->class;
    return true;
}

static bool bind_form_list(pageblocks_bind_form *form, core_str_t key, uint32_t field, core_str_t path) {
    pageblocks_row_list info = {.table = form->table, .columns = form->columns, .shape = form->shape, .classes = form->classes};
    uint32_t non_list = form->press->money | form->press->days | form->press->ids;
    uint64_t bytes = 0;
    if ((non_list & (UINT32_C(1) << field)) != 0 || !pageblocks_row_list_ok(&info, path, &bytes)) return false;
    uint64_t add = bytes > SCREENDOC_PAYLOAD_MAX ? SCREENDOC_PAYLOAD_MAX + 1u : bytes + key.len + BIND_MEMBER_OVERHEAD;
    form->list_bytes = form->list_bytes > SCREENDOC_PAYLOAD_MAX ? form->list_bytes : form->list_bytes + add;
    form->classes = info.classes;
    return true;
}

bool pageblocks_form_entry(pageblocks_bind_form *form, core_str_t key, const json_value_t *given) {
    uint32_t field = 0;
    core_str_t path = {0};
    if (!pageblocks_field_place(form->press, key, &field)) return false;
    if (json_type(given) != JSON_OBJECT) return true;
    if (json_len(given) != 1 || !json_get_str(json_obj_get(given, core_str_from_cstr("@path")), &path)) return false;
    if (core_str_starts_with(path, core_str_from_cstr("/form/"))) return true;
    if (field >= BIND_PRESS_BITS || (form->press->lists & (UINT32_C(1) << field)) == 0) return bind_row_field(form, field, path);
    return bind_form_list(form, key, field, path);
}

static bool bind_rows_take_path(const json_value_t *context, const char *take, core_str_t *path) {
    return json_get_str(json_obj_get(json_obj_get(context, core_str_from_cstr(take)), core_str_from_cstr("@path")), path);
}

static bool bind_rows_list_is_shape(const rows_table *table, core_str_t path, uint32_t target) {
    const rows_list *list = rows_table_list(table, table->shape, path);
    return list != NULL && list->shape == target;
}

static bool bind_rows_sends_shape(const screendoc_rules *rules, const screendoc_part *button, const rows_table *table, uint32_t target) {
    const json_value_t *event = json_obj_get(json_obj_get(button->value, core_str_from_cstr("action")), core_str_from_cstr("event"));
    const json_value_t *context = NULL;
    const screendoc_press *press = bind_rows_field_press(rules, event, &context);
    core_str_t path = {0};
    if (press == NULL || press->lists == 0) return false;
    uint32_t count = (uint32_t)press->take_count + press->may_count;
    for (uint32_t bit = 0; bit < count && bit < BIND_PRESS_BITS; bit++) {
        if ((press->lists >> bit & 1u) == 0 || !bind_rows_take_path(context, press->takes[bit], &path)) continue;
        if (bind_rows_list_is_shape(table, path, target)) return true;
    }
    return false;
}

static const rows_list *bind_rows_list_of_shape(const rows_table *table, uint32_t shape) {
    for (uint32_t index = 0; index < table->list_count; index++) {
        if (table->lists[index].shape == shape) return &table->lists[index];
    }
    return NULL;
}

static bool bind_rows_has_signin_field(const rows_table *table, uint32_t shape) {
    for (uint32_t index = 0; index < table->column_count; index++) {
        const rows_field *column = &table->columns[index];
        if (column->shape == shape && column->field != ROWS_FIELD_NONE && column->class == ROWS_CLASS_SIGNIN) return true;
    }
    return false;
}

bool pageblocks_row_list_ok(pageblocks_row_list *info, core_str_t path, uint64_t *bytes) {
    if (info->shape != info->table->shape) return false;
    const rows_list *list = rows_table_list(info->table, info->shape, path);
    if (list == NULL || screendoc_shape_field_count(info->table, list->shape) > SCREENDOC_ROW_CELLS_MAX) return false;
    if (bind_rows_has_signin_field(info->table, list->shape)) return false;
    if (!bind_rows_id_ok(info->table, info->columns, info->table->shape, &info->classes)) return false;
    if (!bind_rows_id_ok(info->table, info->columns, list->shape, &info->classes)) return false;
    screendoc_row_cap cap = {.shape = list->shape, .rows_most = screendoc_list_rows_most(list), .columns = info->columns,
                             .column_words = ROWS_BOUND_WORDS};
    uint64_t total = screendoc_shape_payload_bytes(info->table, &cap);
    *bytes = total > SCREENDOC_PAYLOAD_ENVELOPE ? total - SCREENDOC_PAYLOAD_ENVELOPE : 0u;
    return total <= SCREENDOC_PAYLOAD_MAX;
}

bool pageblocks_row_input_ok(const screendoc *doc, const screendoc_part *input, const uint64_t *columns) {
    if (screendoc_shape_field_count(input->table, input->shape) > SCREENDOC_ROW_CELLS_MAX) return false;
    if (bind_rows_has_signin_field(input->table, input->shape)) return false;
    bool nested = input->shape != input->table->shape;
    const rows_list *list = nested ? bind_rows_list_of_shape(input->table, input->shape) : NULL;
    uint32_t rows_most = nested ? screendoc_list_rows_most(list) : screendoc_source_rows_most(&doc->sources[input->source]);
    screendoc_row_cap cap = {.shape = input->shape, .rows_most = rows_most, .columns = columns, .column_words = ROWS_BOUND_WORDS};
    return screendoc_shape_payload_bytes(input->table, &cap) <= SCREENDOC_PAYLOAD_MAX;
}

static bool bind_rows_is_signin(const rows_table *table, uint32_t shape, core_str_t path) {
    if (path.len == 0 || path.ptr[0] == '/') return false;
    const rows_field *column = rows_table_column(table, shape, path);
    return column != NULL && column->class == ROWS_CLASS_SIGNIN;
}

bool pageblocks_row_button_no_signin(const screendoc_rules *rules, const rows_table *table, const screendoc_part *button) {
    const json_value_t *event = json_obj_get(json_obj_get(button->value, core_str_from_cstr("action")), core_str_from_cstr("event"));
    const json_value_t *context = NULL;
    const screendoc_press *press = bind_rows_field_press(rules, event, &context);
    core_str_t path = {0};
    if (press == NULL) return true;
    uint32_t count = (uint32_t)press->take_count + press->may_count;
    for (uint32_t bit = 0; bit < count && bit < BIND_PRESS_BITS; bit++) {
        if ((press->lists >> bit & 1u) != 0 || !bind_rows_take_path(context, press->takes[bit], &path)) continue;
        if (bind_rows_is_signin(table, button->shape, path)) return false;
    }
    return true;
}

uint64_t pageblocks_row_context_total(const screendoc *doc, const screendoc_part *button, const screendoc_press *press, uint64_t lists_bytes) {
    const json_value_t *event = json_obj_get(json_obj_get(button->value, core_str_from_cstr("action")), core_str_from_cstr("event"));
    const json_value_t *context = json_obj_get(event, core_str_from_cstr("context"));
    uint64_t extra = screendoc_context_extra_bytes(doc, button, context, press);
    uint64_t cap = SCREENDOC_PAYLOAD_MAX + 1u;
    if (lists_bytes >= cap || extra >= cap || lists_bytes + extra > cap - SCREENDOC_PAYLOAD_ENVELOPE) return cap;
    return SCREENDOC_PAYLOAD_ENVELOPE + lists_bytes + extra;
}

bool pageblocks_row_button_lists(const screendoc_rules *rules, const screendoc_part *part) {
    const json_value_t *event = json_obj_get(json_obj_get(part->value, core_str_from_cstr("action")), core_str_from_cstr("event"));
    const screendoc_press *press = bind_rows_press(rules, event);
    return press != NULL && press->fields && press->at_once == NULL && press->lists != 0;
}

bool pageblocks_nested_input_bound(const screendoc *doc, const screendoc_rules *rules, const screendoc_part *input, const uint64_t *columns) {
    if (input->shape == input->table->shape) return false;
    uint32_t classes = 0;
    if (!bind_rows_id_ok(input->table, columns, input->table->shape, &classes)) return false;
    if (!bind_rows_id_ok(input->table, columns, input->shape, &classes)) return false;
    for (uint32_t index = 0; index < doc->part_count; index++) {
        const screendoc_part *part = &doc->parts[index];
        if (part->source != input->source || part->scope != SCREENDOC_ROW || part->shape != input->table->shape) continue;
        if (!screendoc_is(part->value, "Button")) continue;
        if (bind_rows_sends_shape(rules, part, input->table, input->shape)) return true;
    }
    return false;
}
