#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/view/pressfields/src/pressfields_internal.h"

static const form_sentence ROWS_FILL = {"Please fill this in."};
static const form_sentence ROWS_KIND = {"This cannot stand here."};
static const form_sentence ROWS_MANY = {"Too many rows."};
static const form_sentence ROWS_FEW = {"Too few rows."};
static const form_sentence ROWS_TWICE = {"This row stands twice."};
static const form_sentence ROWS_GONE = {"This row is not on the page any more."};
static const form_sentence ROWS_LONG = {"This value is too long."};

static const json_value_t *rows_get(const json_value_t *value, const char *key) {
    return json_obj_get(value, core_str_from_cstr(key));
}

static bool rows_is_str(const json_value_t *value, const char *word) {
    core_str_t text = {0};
    return json_get_str(value, &text) && core_str_eq(text, core_str_from_cstr(word));
}

static const pressfields_hint *rows_cell_hint(const pressfields_action *action, core_str_t field, core_str_t cell) {
    for (uint32_t index = 0; index < action->hint_count; index++) {
        const pressfields_hint *hint = &action->hints[index];
        if (hint->cell == NULL) continue;
        if (core_str_eq(field, core_str_from_cstr(hint->argument)) && core_str_eq(cell, core_str_from_cstr(hint->cell))) return hint;
    }
    return NULL;
}

static bool rows_find_id_name(const pressfields_action *action, core_str_t field, core_str_t *id_name) {
    bool found = false;
    *id_name = core_str_from_cstr("id");
    for (uint32_t index = 0; index < action->hint_count; index++) {
        const pressfields_hint *hint = &action->hints[index];
        if (hint->cell == NULL || (hint->flags & PRESSFIELDS_HINT_ROW_ID) == 0) continue;
        if (!core_str_eq(field, core_str_from_cstr(hint->argument))) continue;
        if (found) return false;
        *id_name = core_str_from_cstr(hint->cell);
        found = true;
    }
    return true;
}

static bool rows_collect_ignored(pressfields_cells *cells, const json_value_t *props, const pressfields_action *action, core_str_t field) {
    for (size_t index = 0; index < action->hint_count; index++) {
        const pressfields_hint *hint = &action->hints[index];
        if (hint->cell == NULL || hint->kind != PRESSFIELDS_NOT_HERE || (hint->flags & PRESSFIELDS_HINT_DISPLAY) == 0) continue;
        if (!core_str_eq(field, core_str_from_cstr(hint->argument))) continue;
        if (rows_get(props, hint->cell) != NULL) continue;
        if (cells->ignored_count >= PRESSFIELDS_IGNORED_MAX) return false;
        cells->ignored[cells->ignored_count] = core_str_from_cstr(hint->cell);
        cells->ignored_count++;
    }
    return true;
}

static bool rows_required(const json_value_t *item, core_str_t name) {
    const json_value_t *list = rows_get(item, "required");
    core_str_t one = {0};
    for (size_t index = 0; index < json_len(list); index++) {
        if (json_get_str(json_at(list, index), &one) && core_str_eq(one, name)) return true;
    }
    return false;
}

static bool rows_bounds(pressfields_cells *cells, const json_value_t *property) {
    const json_value_t *high = rows_get(property, "maxItems");
    const json_value_t *low = rows_get(property, "minItems");
    int64_t limit = PRESSFIELDS_ROWS_MAX;
    int64_t least = 0;
    if (high != NULL && (!json_get_i64(high, &limit) || limit < 1 || limit > PRESSFIELDS_ROWS_MAX)) return false;
    if (low != NULL && (!json_get_i64(low, &least) || least < 0 || least > limit)) return false;
    return core_narrow_u32((uint64_t)limit, &cells->row_limit) && core_narrow_u32((uint64_t)least, &cells->min_rows);
}

static bool rows_id_sound(const pressfields_field *cell) {
    bool kind = cell->kind == PRESSFIELDS_WORDS || cell->kind == PRESSFIELDS_NUMBER;
    return kind && cell->filled == PRESSFIELDS_PERSON;
}

static bool rows_cell_sound(const pressfields_field *cell) {
    if (cell->kind == PRESSFIELDS_ROWS || cell->filled != PRESSFIELDS_PERSON) return false;
    return cell->kind != PRESSFIELDS_NOT_HERE || !cell->required;
}

typedef struct rows_cell_spec {
    pressfields_cells *cells;
    const json_value_t *schema;
    const pressfields_action *action;
    core_str_t field_name;
    core_str_t id_name;
} rows_cell_spec;

static bool rows_add_cell(rows_cell_spec *spec, core_str_t name, const json_value_t *prop) {
    bool is_id = core_str_eq(name, spec->id_name);
    if (!is_id && spec->cells->count >= PRESSFIELDS_CELLS_MAX) return false;
    pressfields_field *cell = is_id ? &spec->cells->row_id : &spec->cells->items[spec->cells->count];
    cell->name = name;
    cell->required = is_id || rows_required(spec->schema, name);
    if (!pressfields_describe_one(cell, prop, rows_cell_hint(spec->action, spec->field_name, name))) return false;
    if (is_id) return rows_id_sound(cell);
    if (!rows_cell_sound(cell)) return false;
    spec->cells->count++;
    return true;
}

static bool rows_keep_flag(const pressfields_action *action, core_str_t field) {
    for (uint32_t index = 0; index < action->hint_count; index++) {
        const pressfields_hint *hint = &action->hints[index];
        if (hint->cell == NULL && core_str_eq(field, core_str_from_cstr(hint->argument))) return (hint->flags & PRESSFIELDS_HINT_KEEP_ROW) != 0;
    }
    return false;
}

bool pressfields_describe_rows(pressfields_field *field, const json_value_t *property, const pressfields_action *action, core_arena_t *arena) {
    const json_value_t *item = rows_get(property, "items");
    const json_value_t *props = rows_get(item, "properties");
    pressfields_cells *cells = core_arena_alloc(arena, sizeof *cells, _Alignof(pressfields_cells));
    rows_cell_spec spec = {.cells = cells, .schema = item, .action = action, .field_name = field->name};
    if (cells == NULL || !rows_is_str(rows_get(item, "type"), "object") || json_type(props) != JSON_OBJECT) return false;
    memset(cells, 0, sizeof *cells);
    if (!rows_bounds(cells, property) || !rows_find_id_name(action, field->name, &spec.id_name)) return false;
    if (json_obj_get(props, spec.id_name) == NULL) return false;
    for (size_t index = 0; index < json_len(props); index++) {
        if (!rows_add_cell(&spec, json_key_at(props, index), json_at(props, index))) return false;
    }
    if (!rows_collect_ignored(cells, props, action, field->name)) return false;
    cells->keep_row = rows_keep_flag(action, field->name);
    field->cells = cells;
    return cells->row_id.name.len > 0;
}

const pressfields_field *pressfields_cell_named(const pressfields_field *field, core_str_t name) {
    const pressfields_cells *cells = field->cells;
    if (cells == NULL) return NULL;
    if (core_str_eq(cells->row_id.name, name)) return &cells->row_id;
    for (uint32_t index = 0; index < cells->count && index < PRESSFIELDS_CELLS_MAX; index++) {
        if (core_str_eq(cells->items[index].name, name)) return &cells->items[index];
    }
    return NULL;
}

static bool rows_cell_ignored(const pressfields_cells *cells, core_str_t name) {
    for (uint32_t index = 0; index < cells->ignored_count && index < PRESSFIELDS_IGNORED_MAX; index++) {
        if (core_str_eq(cells->ignored[index], name)) return true;
    }
    return false;
}

static bool rows_object_known(const pressfields_field *field, const json_value_t *row) {
    if (json_type(row) != JSON_OBJECT) return true;
    for (size_t index = 0; index < json_len(row); index++) {
        core_str_t key = json_key_at(row, index);
        if (core_str_eq(key, core_str_from_cstr("id")) || rows_cell_ignored(field->cells, key)) continue;
        const pressfields_field *cell = pressfields_cell_named(field, key);
        if (cell == NULL || cell->filled == PRESSFIELDS_SERVER || cell->kind == PRESSFIELDS_NOT_HERE) return false;
    }
    return true;
}

bool pressfields_rows_known(const pressfields_field *field, const json_value_t *value) {
    if (value == NULL || json_type(value) == JSON_NULL) return true;
    if (json_type(value) != JSON_ARRAY) return true;
    for (size_t index = 0; index < json_len(value); index++) {
        if (!rows_object_known(field, json_at(value, index))) return false;
    }
    return true;
}

static bool rows_value_empty(const json_value_t *value) {
    core_str_t text = {0};
    return pressfields_is_empty(value) || (json_get_str(value, &text) && text.len == 0);
}

static const json_value_t *rows_id_value(const pressfields_cells *cells, const json_value_t *row) {
    const json_value_t *value = rows_get(row, "id");
    return value != NULL ? value : json_obj_get(row, cells->row_id.name);
}

static bool rows_number_kind(uint8_t kind) {
    return kind == PRESSFIELDS_NUMBER || kind == PRESSFIELDS_DECIMAL || kind == PRESSFIELDS_MONEY;
}

static bool rows_typed_number_bad(const pressfields_field *cell, const json_value_t *value) {
    bool single = cell->kind == PRESSFIELDS_CHOICE && json_type(value) == JSON_ARRAY && json_len(value) == 1;
    const json_value_t *one = single ? json_at(value, 0) : value;
    return json_type(one) == JSON_NUMBER && !rows_number_kind(cell->kind);
}

static void rows_note_row_said(pressfields_faults *faults, pressfields_row_spot spot, form_sentence *said) {
    if (core_str_eq(core_str_from_cstr(said->text), core_str_from_cstr(ROWS_LONG.text))) {
        pressfields_row_say(said, spot.row, "This value is too long for row ");
    }
    pressfields_note_at(faults, spot, said);
}

typedef struct rows_parse_out {
    core_buf_t *trial;
    core_buf_t *clean;
    form_sentence *said;
} rows_parse_out;

__attribute__((noinline)) static form_rc rows_parse(const pressfields_field *cell, const json_value_t *value, rows_parse_out *out) {
    pressfields_typed typed;
    json_writer_t writer;
    *out->said = ROWS_KIND;
    if (rows_typed_number_bad(cell, value)) return FORM_FAULT;
    pressfields_typed_of(cell, value, &typed);
    if (!typed.sound) return FORM_FAULT;
    json_w_start(&writer, out->trial);
    out->said->text[0] = '\0';
    pressfields_put put = {.writer = &writer, .clean = out->clean, .said = out->said};
    form_rc status = typed.text.len == 0 && !cell->required ? FORM_EMPTY : pressfields_value(cell, typed.text, &put);
    if (status == FORM_READ && !json_w_done(&writer)) {
        *out->said = ROWS_LONG;
        return FORM_FAULT;
    }
    if (status == FORM_FAULT && out->said->text[0] == '\0') *out->said = ROWS_KIND;
    return status;
}

static bool rows_parse_id(const pressfields_field *cell, const json_value_t *value, rows_parse_out *out) {
    *out->said = ROWS_FILL;
    if (rows_value_empty(value)) return false;
    return rows_parse(cell, value, out) == FORM_READ && !core_buf_overflow(out->trial);
}

static bool rows_parse_work_id(const pressfields_cells *cells, const json_value_t *row, pressfields_work *work, bool is_sent) {
    core_buf_t trial;
    core_buf_t clean;
    if (is_sent) {
        core_buf_start(&trial, work->sent_trial, sizeof work->sent_trial);
        core_buf_start(&clean, work->sent_clean, sizeof work->sent_clean);
    } else {
        core_buf_start(&trial, work->row_id, sizeof work->row_id);
        core_buf_start(&clean, work->clean, sizeof work->clean);
    }
    rows_parse_out out = {.trial = &trial, .clean = &clean, .said = &work->said};
    return rows_parse_id(&cells->row_id, rows_id_value(cells, row), &out);
}

static const json_value_t *rows_find_sent(const pressfields_field *field, const json_value_t *sent, core_str_t id_json, pressfields_work *work) {
    const json_value_t *list = json_obj_get(sent, field->name);
    if (json_type(list) != JSON_ARRAY) return NULL;
    for (size_t index = 0; index < json_len(list); index++) {
        const json_value_t *row = json_at(list, index);
        if (!rows_parse_work_id(field->cells, row, work, true)) continue;
        if (core_str_eq(core_str_from_cstr(work->sent_trial), id_json)) return row;
    }
    return NULL;
}

static bool rows_id_seen(const pressfields_work *work, uint32_t seen, core_str_t id_json) {
    for (uint32_t index = 0; index < seen; index++) {
        if (core_str_eq(core_str_from_cstr(work->row_ids[index]), id_json)) return true;
    }
    return false;
}

typedef struct rows_ctx {
    const pressfields_field *field;
    const json_value_t *row;
    const json_value_t *sent_row;
    core_buf_t *arguments;
    pressfields_faults *faults;
    uint32_t row_index;
    uint32_t changed;
    bool valid;
    uint8_t reserved[3];
} rows_ctx;

__attribute__((noinline)) static bool rows_matches_sent(const pressfields_field *cell, const json_value_t *sent_val, core_str_t trial_str,
                                                      pressfields_work *work) {
    core_buf_t sent_trial;
    core_buf_t sent_clean;
    if (sent_val == NULL || rows_value_empty(sent_val)) return false;
    core_buf_start(&sent_trial, work->sent_trial, sizeof work->sent_trial);
    core_buf_start(&sent_clean, work->sent_clean, sizeof work->sent_clean);
    rows_parse_out out = {.trial = &sent_trial, .clean = &sent_clean, .said = &work->said};
    return rows_parse(cell, sent_val, &out) == FORM_READ && core_str_eq(core_buf_str(&sent_trial), trial_str);
}

static void rows_cell_empty(rows_ctx *ctx, const pressfields_field *cell, const json_value_t *sent_val, pressfields_row_spot spot) {
    bool same_empty = ctx->sent_row != NULL && rows_value_empty(sent_val);
    if (!same_empty && cell->required) {
        pressfields_note_at(ctx->faults, spot, &ROWS_FILL);
        ctx->valid = false;
    }
}

static form_rc rows_cell_parse(pressfields_work *work, const pressfields_field *cell, const json_value_t *val, core_buf_t *trial) {
    core_buf_t clean;
    core_buf_start(trial, work->trial, sizeof work->trial);
    core_buf_start(&clean, work->clean, sizeof work->clean);
    rows_parse_out out = {.trial = trial, .clean = &clean, .said = &work->said};
    return rows_parse(cell, val, &out);
}

static void rows_cell_emit(rows_ctx *ctx, const pressfields_field *cell, const json_value_t *sent_val, const core_buf_t *trial) {
    if (ctx->sent_row != NULL && rows_matches_sent(cell, sent_val, core_buf_str(trial), &ctx->faults->work)) return;
    pressfields_put_key(ctx->arguments, cell->name, true);
    core_buf_put_str(ctx->arguments, core_buf_str(trial));
    ctx->changed++;
}

__attribute__((noinline)) static void rows_cell_one(rows_ctx *ctx, const pressfields_field *cell) {
    pressfields_work *work = &ctx->faults->work;
    pressfields_row_spot spot = {.field = ctx->field->name, .cell = cell->name, .row = ctx->row_index, .has_row = true};
    const json_value_t *val = json_obj_get(ctx->row, cell->name);
    const json_value_t *sent_val = json_obj_get(ctx->sent_row, cell->name);
    if (rows_value_empty(val)) {
        rows_cell_empty(ctx, cell, sent_val, spot);
        return;
    }
    core_buf_t trial;
    form_rc status = rows_cell_parse(work, cell, val, &trial);
    if (status == FORM_EMPTY) return;
    if (status != FORM_READ) {
        rows_note_row_said(ctx->faults, spot, &work->said);
        ctx->valid = false;
        return;
    }
    rows_cell_emit(ctx, cell, sent_val, &trial);
}

static bool rows_id_prepare(rows_ctx *ctx, uint32_t *seen_ids) {
    pressfields_work *work = &ctx->faults->work;
    pressfields_row_spot spot = {.field = ctx->field->name, .cell = ctx->field->cells->row_id.name, .row = ctx->row_index, .has_row = true};
    if (!rows_parse_work_id(ctx->field->cells, ctx->row, work, false)) {
        rows_note_row_said(ctx->faults, spot, &work->said);
        return false;
    }
    core_str_t id_str = core_str_from_cstr(work->row_id);
    if (rows_id_seen(work, *seen_ids, id_str)) {
        pressfields_note_at(ctx->faults, spot, &ROWS_TWICE);
        return false;
    }
    memcpy(work->row_ids[*seen_ids], work->row_id, id_str.len + 1u);
    (*seen_ids)++;
    return true;
}

static bool rows_put_cells(rows_ctx *ctx, bool comma) {
    size_t mark = core_buf_len(ctx->arguments);
    if (comma) core_buf_put_char(ctx->arguments, ',');
    core_buf_put_char(ctx->arguments, '{');
    pressfields_put_key(ctx->arguments, ctx->field->cells->row_id.name, false);
    core_buf_put_str(ctx->arguments, core_str_from_cstr(ctx->faults->work.row_id));
    ctx->changed = 0;
    ctx->valid = true;
    for (uint32_t index = 0; index < ctx->field->cells->count; index++) rows_cell_one(ctx, &ctx->field->cells->items[index]);
    if (!ctx->valid || (ctx->changed == 0 && !ctx->field->cells->keep_row)) {
        core_buf_truncate(ctx->arguments, mark);
        return false;
    }
    core_buf_put_char(ctx->arguments, '}');
    return true;
}

__attribute__((noinline)) static void rows_one(rows_ctx *ctx, const json_value_t *sent, uint32_t *seen_ids, uint32_t *emitted) {
    pressfields_work *work = &ctx->faults->work;
    if (json_type(ctx->row) != JSON_OBJECT) {
        pressfields_note_at(ctx->faults, (pressfields_row_spot){.field = ctx->field->name, .row = ctx->row_index, .has_row = true}, &ROWS_KIND);
        return;
    }
    if (!rows_id_prepare(ctx, seen_ids)) return;
    core_str_t id_str = core_str_from_cstr(work->row_id);
    ctx->sent_row = sent == NULL ? NULL : rows_find_sent(ctx->field, sent, id_str, work);
    if (sent != NULL && ctx->sent_row == NULL) {
        pressfields_row_spot spot = {.field = ctx->field->name, .cell = ctx->field->cells->row_id.name, .row = ctx->row_index, .has_row = true};
        pressfields_note_at(ctx->faults, spot, &ROWS_GONE);
        return;
    }
    if (rows_put_cells(ctx, *emitted > 0)) (*emitted)++;
}

static bool rows_count_check(const pressfields_field *field, size_t count, pressfields_faults *faults, uint32_t *row_count) {
    pressfields_row_spot spot = {.field = field->name};
    *row_count = 0;
    if (count == 0 && field->cells->min_rows == 0) {
        if (field->required) pressfields_note_at(faults, spot, &ROWS_FILL);
        return !field->required;
    }
    if (count > field->cells->row_limit || !core_narrow_u32(count, row_count)) {
        pressfields_note_at(faults, spot, &ROWS_MANY);
        return false;
    }
    if (count < field->cells->min_rows) {
        pressfields_note_at(faults, spot, &ROWS_FEW);
        return false;
    }
    return true;
}

static bool rows_empty_check(const pressfields_field *field, const json_value_t *value, pressfields_faults *faults, uint32_t *row_count) {
    pressfields_row_spot spot = {.field = field->name};
    *row_count = 0;
    if (value == NULL || json_type(value) == JSON_NULL) {
        if (field->required) pressfields_note_at(faults, spot, &ROWS_FILL);
        return !field->required;
    }
    if (json_type(value) != JSON_ARRAY) {
        pressfields_note_at(faults, spot, &ROWS_KIND);
        return false;
    }
    return rows_count_check(field, json_len(value), faults, row_count);
}

void pressfields_rows_read(const pressfields_field *field, const pressfields_given *given, core_buf_t *arguments, pressfields_faults *faults) {
    const json_value_t *value = json_obj_get(given->fields, field->name);
    uint32_t row_count = 0;
    if (!rows_empty_check(field, value, faults, &row_count) || row_count == 0) return;
    pressfields_put_key(arguments, field->name, core_buf_len(arguments) > 1);
    core_buf_put_char(arguments, '[');
    uint32_t seen_ids = 0;
    uint32_t emitted = 0;
    for (uint32_t index = 0; index < row_count; index++) {
        rows_ctx ctx = {.field = field, .row = json_at(value, index), .arguments = arguments, .faults = faults, .row_index = index};
        rows_one(&ctx, given->sent, &seen_ids, &emitted);
    }
    core_buf_put_char(arguments, ']');
    if (emitted == 0 && faults->count == 0 && field->cells->min_rows > 0) {
        pressfields_note_at(faults, (pressfields_row_spot){.field = field->name}, &ROWS_FILL);
    }
}
