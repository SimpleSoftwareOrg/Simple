#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/view/blockpage/blockpage.h"
#include "lib/view/pageblocks/bound/src/pageblocks_bound_internal.h"

enum { BIND_WORD_BITS = 64, BIND_PRESS_BITS = 32 };

typedef struct bind_work {
    pageblocks_bound *bound;
    const screenblock_drawn *drawn;
    screendoc_rules documents;
    core_arena_t *arena;
    core_arena_t *kept;
    core_buf_t *why;
    screendoc *doc;
} bind_work;

static bool bind_refuse(const bind_work *work, const char *words) {
    if (work->why == NULL) return false;
    if (core_buf_len(work->why) > 0) core_buf_put_char(work->why, ' ');
    core_buf_put_str(work->why, core_str_from_cstr(words));
    return false;
}

static bool bind_say(const bind_work *work, uint32_t place, const char *words) {
    if (work->why == NULL) return false;
    if (core_buf_len(work->why) > 0) core_buf_put_char(work->why, ' ');
    core_buf_put_str(work->why, core_str_from_cstr("sources["));
    core_buf_put_u64(work->why, place);
    core_buf_put_str(work->why, core_str_from_cstr("]: "));
    core_buf_put_str(work->why, core_str_from_cstr(words));
    return false;
}

bool pageblocks_joined(const pageblocks_bound *bound) {
    return bound->part->drawn->join != NULL;
}

uint32_t pageblocks_shown(const pageblocks_part *part) {
    return part->drawn->join != NULL ? 1 : part->drawn->source_count;
}

const rows_table *pageblocks_table(const pageblocks_bound *bound, uint32_t place) {
    const screenblock_drawn *drawn = bound->part->drawn;
    return drawn->join != NULL ? drawn->joined : drawn->sources[place].look->thing;
}

static bool bind_same(const char *one, const char *other) {
    return core_str_eq(core_str_from_cstr(one), core_str_from_cstr(other));
}

static bool bind_shows(const uint64_t *columns, uint32_t index) {
    return index < ROWS_BOUND_COLUMNS && (columns[index / BIND_WORD_BITS] >> (index % BIND_WORD_BITS) & 1) != 0;
}

static bool bind_document(bind_work *work) {
    core_buf_t reasons;
    core_str_t text = core_str_from_cstr(work->drawn->document);
    char *said = core_arena_alloc(work->arena, SCREENDOC_REASONS_BYTES, 1);
    screendoc_input input = {.text = text, .screen = core_str_from_cstr(work->drawn->name), .rules = &work->documents, .arena = work->kept,
                             .scraps = work->arena};
    if (text.len > PAGEBLOCKS_DOCUMENT_BYTES) return bind_refuse(work, "document: is longer than 32768 bytes.");
    work->doc = core_arena_alloc(work->kept, sizeof *work->doc, _Alignof(screendoc));
    if (said == NULL || work->doc == NULL || !core_buf_init(&reasons, said, SCREENDOC_REASONS_BYTES)) return false;
    if (screendoc_check(work->doc, &input, &reasons) && work->doc->part_count <= PAGEBLOCKS_DOCUMENT_PARTS) return true;
    return bind_refuse(work, core_buf_cstr(&reasons));
}

static bool bind_also(const bind_work *work, uint32_t place, const rows_field *column) {
    const face_source *source = &work->drawn->sources[place];
    if (work->drawn->join != NULL) return bind_same(column->name, "id");
    for (uint32_t index = 0; index < source->also_count; index++) {
        if (face_column_named(source->look->thing, core_str_from_cstr(source->also[index])) == column) return true;
    }
    return false;
}

static bool bind_columns(bind_work *work, uint32_t place) {
    const rows_table *table = pageblocks_table(work->bound, place);
    const screendoc_source *shown = &work->doc->sources[place];
    uint64_t *columns = work->bound->sources[place].columns;
    if (!rows_table_told(table)) return false;
    for (uint32_t index = 0; index < table->column_count; index++) {
        const rows_field *column = &table->columns[index];
        if (!screendoc_shows_column(shown, index) && !bind_also(work, place, column)) continue;
        if (index >= ROWS_BOUND_COLUMNS || (column->kind == ROWS_COLUMN_LINK && column->thing == NULL)) return false;
        columns[index / BIND_WORD_BITS] |= UINT64_C(1) << (index % BIND_WORD_BITS);
    }
    return true;
}

static bool bind_shape_has(const rows_table *table, const uint64_t *columns, uint16_t shape) {
    for (uint32_t index = 0; index < table->column_count; index++) {
        if (table->columns[index].shape == shape && bind_shows(columns, index)) return true;
    }
    return false;
}

static bool bind_lists(const bind_work *work, uint32_t place) {
    const rows_table *table = pageblocks_table(work->bound, place);
    for (uint32_t index = 0; index < table->list_count; index++) {
        if (!screendoc_shows_list(&work->doc->sources[place], index)) continue;
        if (!bind_shape_has(table, work->bound->sources[place].columns, table->lists[index].shape)) return false;
    }
    return true;
}

static bool bind_sends_ids(bind_work *work, uint32_t place, uint32_t shape) {
    const rows_table *table = pageblocks_table(work->bound, place);
    rows_table sent = *table;
    rows_field *kept = core_arena_alloc(work->arena, table->column_count * sizeof *kept, _Alignof(rows_field));
    if (kept == NULL) return false;
    sent.columns = kept;
    sent.column_count = 0;
    for (uint32_t index = 0; index < table->column_count; index++) {
        if (!bind_shows(work->bound->sources[place].columns, index)) continue;
        if (bind_same(table->columns[index].name, "id") && table->columns[index].class != ROWS_CLASS_OPEN) return false;
        kept[sent.column_count] = table->columns[index];
        sent.column_count++;
    }
    return rows_table_ids(&sent, shape);
}

static bool bind_only_leads(const screendoc_part *part) {
    const json_value_t *action = json_obj_get(part->value, core_str_from_cstr("action"));
    const json_value_t *event = json_obj_get(action, core_str_from_cstr("event"));
    core_str_t name = {0};
    return json_get_str(json_obj_get(event, core_str_from_cstr("name")), &name) && core_str_eq(name, core_str_from_cstr("_go"));
}

typedef struct bind_form {
    const rows_table *table;
    const screendoc_press *press;
    const uint64_t *columns;
    uint32_t shape;
    uint32_t classes;
    uint64_t list_bytes;
} bind_form;

static bool bind_row_field(bind_form *form, uint32_t field, core_str_t path) {
    const rows_field *column = rows_table_column(form->table, form->shape, path);
    if (field >= BIND_PRESS_BITS || column == NULL || column->rank != ROWS_RANK_ALWAYS) return false;
    if (column->class == ROWS_CLASS_SIGNIN || !pageblocks_row_kind_fits(form->press, field, column->kind)) return false;
    form->classes |= UINT32_C(1) << column->class;
    return true;
}

static bool bind_form_entry(bind_form *form, core_str_t key, const json_value_t *given) {
    uint32_t field = 0;
    core_str_t path = {0};
    if (!pageblocks_field_place(form->press, key, &field)) return false;
    if (json_type(given) != JSON_OBJECT) return true;
    if (json_len(given) != 1 || !json_get_str(json_obj_get(given, core_str_from_cstr("@path")), &path)) return false;
    if (core_str_starts_with(path, core_str_from_cstr("/form/"))) return true;
    if (field >= BIND_PRESS_BITS || (form->press->lists & (UINT32_C(1) << field)) == 0) return bind_row_field(form, field, path);
    pageblocks_row_list info = {.table = form->table, .columns = form->columns, .shape = form->shape, .classes = form->classes};
    uint64_t bytes = 0;
    if (((form->press->money | form->press->days | form->press->ids) & (UINT32_C(1) << field)) != 0 || !pageblocks_row_list_ok(&info, path, &bytes)) {
        return false;
    }
    uint64_t add = bytes > SCREENDOC_PAYLOAD_MAX ? SCREENDOC_PAYLOAD_MAX + 1u : bytes + key.len + 4u;
    form->list_bytes = form->list_bytes > SCREENDOC_PAYLOAD_MAX ? form->list_bytes : form->list_bytes + add;
    form->classes = info.classes;
    return true;
}

static bool bind_asked_form(bind_work *work, uint32_t place, const screendoc_part *part) {
    const json_value_t *event = json_obj_get(json_obj_get(part->value, core_str_from_cstr("action")), core_str_from_cstr("event"));
    const json_value_t *context = json_obj_get(event, core_str_from_cstr("context"));
    core_str_t name = {0};
    if (!json_get_str(json_obj_get(event, core_str_from_cstr("name")), &name)) return false;
    const screendoc_press *press = pageblocks_press_named(&work->documents, name);
    if (press == NULL || !press->fields || press->at_once != NULL || (context != NULL && json_type(context) != JSON_OBJECT)) return false;
    bind_form form = {.table = pageblocks_table(work->bound, place), .press = press, .columns = work->bound->sources[place].columns, .shape = part->shape};
    for (size_t index = 0; index < json_len(context); index++) {
        if (!bind_form_entry(&form, json_key_at(context, index), json_at(context, index))) return false;
    }
    if (press->lists != 0 && pageblocks_row_context_total(work->doc, part, press, form.list_bytes) > SCREENDOC_PAYLOAD_MAX) return false;
    work->bound->sources[place].classes |= form.classes;
    return true;
}

static bool bind_row_button(bind_work *work, uint32_t place, const screendoc_part *part) {
    if (pageblocks_row_button_lists(&work->documents, part) && !bind_asked_form(work, place, part)) return false;
    if (!pageblocks_row_button_no_signin(&work->documents, pageblocks_table(work->bound, place), part)) return false;
    if (bind_sends_ids(work, place, part->shape)) {
        work->bound->sources[place].pressed = true;
        return true;
    }
    return bind_only_leads(part) || bind_asked_form(work, place, part);
}

static bool bind_buttons(bind_work *work, uint32_t place) {
    for (uint32_t index = 0; index < work->doc->part_count; index++) {
        const screendoc_part *part = &work->doc->parts[index];
        if (part->source != place || part->scope != SCREENDOC_ROW) continue;
        if (screendoc_row_input_kind(part->value)) {
            if (!pageblocks_row_input_ok(work->doc, part, work->bound->sources[place].columns)) return false;
            if (bind_sends_ids(work, place, part->shape)) work->bound->sources[place].pressed = true;
            else if (!pageblocks_nested_input_bound(work->doc, &work->documents, part, work->bound->sources[place].columns)) return false;
            continue;
        }
        if (screendoc_is(part->value, "Button") && !bind_row_button(work, place, part)) return false;
    }
    return true;
}

static uint32_t bind_source_named(const screendoc *doc, core_str_t name) {
    uint32_t place = 0;
    while (place < doc->source_count && !core_str_eq(doc->sources[place].name, name)) place++;
    return place;
}

static bool bind_list_source(bind_work *work, core_str_t path, uint64_t *bytes) {
    core_str_t name = {0};
    core_str_t list = {0};
    if (path.len == 0 || path.ptr[0] != '/') return false;
    core_str_halve((core_str_t){.ptr = path.ptr + 1, .len = path.len - 1}, core_str_from_cstr("/"), &name, &list);
    uint32_t place = bind_source_named(work->doc, name);
    if (place >= work->doc->source_count || !core_str_eq(list, core_str_from_cstr("rows"))) return false;
    const rows_table *table = pageblocks_table(work->bound, place);
    if (!bind_sends_ids(work, place, table->shape)) return false;
    work->bound->sources[place].pressed = true;
    uint32_t rows_most = screendoc_source_rows_most(&work->doc->sources[place]);
    uint64_t total = screendoc_row_payload_bytes(table, work->bound->sources[place].columns, ROWS_BOUND_WORDS, rows_most);
    *bytes = total > SCREENDOC_PAYLOAD_ENVELOPE ? total - SCREENDOC_PAYLOAD_ENVELOPE : 0u;
    return total <= SCREENDOC_PAYLOAD_MAX;
}

static bool bind_press_lists(bind_work *work, const screendoc_press *press, const json_value_t *context, uint64_t *lists_bytes) {
    core_str_t path = {0};
    for (uint32_t bit = 0; bit < (uint32_t)press->take_count + press->may_count && bit < BIND_PRESS_BITS; bit++) {
        if ((press->lists >> bit & 1u) == 0) continue;
        core_str_t key = core_str_from_cstr(press->takes[bit]);
        const json_value_t *given = json_obj_get(context, key);
        if (given == NULL && bit >= press->take_count) continue;
        uint64_t bytes = 0u;
        if (!json_get_str(json_obj_get(given, core_str_from_cstr("@path")), &path) || !bind_list_source(work, path, &bytes)) return false;
        *lists_bytes += bytes + key.len + 4u;
    }
    return true;
}

static bool bind_list_button(bind_work *work, const screendoc_part *part) {
    const json_value_t *event = json_obj_get(json_obj_get(part->value, core_str_from_cstr("action")), core_str_from_cstr("event"));
    const json_value_t *context = json_obj_get(event, core_str_from_cstr("context"));
    core_str_t name = {0};
    if (!json_get_str(json_obj_get(event, core_str_from_cstr("name")), &name)) return true;
    const screendoc_press *press = pageblocks_press_named(&work->documents, name);
    if (press == NULL || !press->fields || press->lists == 0) return true;
    uint64_t lists_bytes = 0u;
    if (!bind_press_lists(work, press, context, &lists_bytes)) return false;
    return pageblocks_row_context_total(work->doc, part, press, lists_bytes) <= SCREENDOC_PAYLOAD_MAX;
}

static bool bind_list_buttons(bind_work *work) {
    for (uint32_t index = 0; index < work->doc->part_count; index++) {
        const screendoc_part *part = &work->doc->parts[index];
        if (part->scope == SCREENDOC_TOP && screendoc_is(part->value, "Button") && !bind_list_button(work, part)) {
            return bind_refuse(work, "list button: its source needs an open id column and must fit in 16384 bytes.");
        }
    }
    return true;
}

static bool bind_first(const bind_work *work, uint32_t place) {
    for (uint32_t earlier = 0; earlier < place; earlier++) {
        if (work->bound->part->words[earlier].many != NULL) return false;
    }
    return true;
}

static bool bind_words(const bind_work *work, uint32_t place) {
    const pageblocks_words *words = &work->bound->part->words[place];
    const json_value_t *source = work->doc->sources[place].value;
    int64_t rows = 0;
    if (words->name == NULL || words->area == NULL || words->calm == NULL) return false;
    if (json_obj_get(source, core_str_from_cstr("hide")) != NULL || json_obj_get(source, core_str_from_cstr("only")) != NULL) return false;
    if (words->many == NULL) return json_get_i64(json_obj_get(source, core_str_from_cstr("rows")), &rows) && rows == 1;
    return words->one != NULL && (bind_first(work, place) || work->doc->sources[place].name.len <= BLOCKPAGE_SOURCE_BYTES);
}

static const face_argument *bind_argument(const face_look *look, core_str_t name) {
    for (uint32_t index = 0; index < look->argument_count; index++) {
        if (core_str_eq(core_str_from_cstr(look->arguments[index].name), name)) return &look->arguments[index];
    }
    return NULL;
}

static const screendoc_parameter *bind_known(const bind_work *work, core_str_t name) {
    for (uint32_t index = 0; index < work->documents.parameter_count; index++) {
        if (core_str_eq(core_str_from_cstr(work->documents.parameters[index].name), name)) return &work->documents.parameters[index];
    }
    return NULL;
}

static const char *bind_parameter(const bind_work *work, const json_value_t *given) {
    core_str_t name = {0};
    if (!json_get_str(json_obj_get(given, core_str_from_cstr("param")), &name)) return NULL;
    const screendoc_parameter *known = bind_known(work, name);
    return known != NULL ? known->name : NULL;
}

static bool bind_value(pageblocks_bound_source *bound, pageblocks_given *given, const json_value_t *value, uint16_t *used) {
    core_buf_t out;
    core_str_t words = {0};
    int64_t number = 0;
    given->from = *used;
    if (given->parameter != NULL) return true;
    if (!core_buf_init(&out, bound->text + *used, sizeof bound->text - *used)) return false;
    if (json_get_i64(value, &number)) {
        if (!json_write(&out, value)) return false;
    } else if (json_get_str(value, &words)) {
        core_buf_put_str(&out, words);
    } else {
        return false;
    }
    uint16_t len = 0;
    if (core_buf_overflow(&out) || !core_narrow_u16(core_buf_len(&out), &len)) return false;
    given->bytes = len;
    return core_narrow_u16((uint64_t)*used + len, used);
}

static bool bind_given(bind_work *work, uint32_t place) {
    const face_source *source = &work->drawn->sources[place];
    pageblocks_bound_source *bound = &work->bound->sources[place];
    const json_value_t *args = json_obj_get(work->doc->sources[place].value, core_str_from_cstr("args"));
    uint16_t used = 0;
    if (json_len(args) > PAGEBLOCKS_GIVEN) return false;
    for (size_t index = 0; index < json_len(args); index++) {
        const face_argument *argument = bind_argument(source->look, json_key_at(args, index));
        pageblocks_given *given = &bound->given[index];
        if (argument == NULL) return false;
        *given = (pageblocks_given){.name = argument->name, .kind = argument->kind, .parameter = bind_parameter(work, json_at(args, index))};
        if (!bind_value(bound, given, json_at(args, index), &used)) return false;
        if (given->parameter != NULL && !pageblocks_setting_fits(work->bound->part, given->parameter, argument)) return false;
        bound->given_count++;
    }
    return true;
}

static bool bind_fixed(pageblocks_bound_source *bound, pageblocks_given *given, const char *fixed, uint16_t *used) {
    size_t bytes = strlen(fixed);
    uint16_t added = 0;
    if (bytes > sizeof bound->text - *used || !core_narrow_u16(bytes, &added)) return false;
    memcpy(bound->text + *used, fixed, bytes);
    given->from = *used;
    given->bytes = added;
    return core_narrow_u16((uint64_t)*used + added, used);
}

static bool bind_asked(const bind_work *work, const face_argument *argument, const char *parameter, pageblocks_given *given) {
    const screendoc_parameter *known = bind_known(work, core_str_from_cstr(parameter));
    if (known == NULL || known->kind != argument->kind) return false;
    given->parameter = known->name;
    return pageblocks_setting_fits(work->bound->part, known->name, argument);
}

static bool bind_given_joined(bind_work *work, uint32_t place) {
    const face_source *source = &work->drawn->sources[place];
    pageblocks_bound_source *bound = &work->bound->sources[place];
    uint16_t used = 0;
    if (source->given_count > PAGEBLOCKS_GIVEN) return false;
    for (uint32_t index = 0; index < source->given_count; index++) {
        const face_given *asked = &source->given[index];
        const face_argument *argument = bind_argument(source->look, core_str_from_cstr(asked->argument));
        pageblocks_given *given = &bound->given[index];
        if (argument == NULL) return false;
        *given = (pageblocks_given){.name = argument->name, .kind = argument->kind};
        if (asked->fixed != NULL && !bind_fixed(bound, given, asked->fixed, &used)) return false;
        if (asked->fixed == NULL && !bind_asked(work, argument, asked->parameter, given)) return false;
        bound->given_count++;
    }
    return true;
}

static uint32_t bind_times_given(const bind_work *work, uint32_t place, const char *name) {
    const face_source *source = &work->drawn->sources[place];
    const pageblocks_bound_source *bound = &work->bound->sources[place];
    uint32_t times = 0;
    for (uint32_t index = 0; index < bound->given_count; index++) times += bound->given[index].name == name ? 1 : 0;
    for (uint32_t index = 0; index < source->from_count; index++) {
        times += bind_same(source->from[index].argument, name) ? 1 : 0;
    }
    return times;
}

static bool bind_arguments_once(const bind_work *work, uint32_t place) {
    const face_look *look = work->drawn->sources[place].look;
    for (uint32_t index = 0; index < look->argument_count; index++) {
        uint32_t times = bind_times_given(work, place, look->arguments[index].name);
        if (times > 1 || (times == 0 && look->arguments[index].required)) return false;
    }
    return true;
}

static void bind_all_classes(uint32_t *classes, const rows_table *table) {
    for (uint32_t index = 0; index < table->column_count; index++) *classes |= UINT32_C(1) << table->columns[index].class;
}

static void bind_classes(const bind_work *work, uint32_t place) {
    const screenblock_drawn *drawn = work->drawn;
    const face_source *source = &drawn->sources[place];
    uint32_t *classes = &work->bound->sources[place].classes;
    if (drawn->join != NULL) {
        bind_all_classes(classes, source->look->thing);
        bind_all_classes(classes, drawn->joined);
    }
    for (uint32_t index = 0; index < source->from_count * place; index++) {
        const face_from *from = &source->from[index / place];
        const face_source *earlier = &drawn->sources[index % place];
        if (!bind_same(earlier->name, from->source)) continue;
        const rows_field *column = face_column_named(earlier->look->thing, core_str_from_cstr(from->column));
        if (column != NULL) *classes |= UINT32_C(1) << column->class;
    }
}

static bool bind_look(bind_work *work, uint32_t place) {
    const face_source *source = &work->drawn->sources[place];
    if (source->look->class == FACE_NEVER || !rows_table_told(source->look->thing)) return bind_say(work, place, "its read may not stand on a page.");
    if (source->from_count > PAGEBLOCKS_HANDED) return bind_say(work, place, "'from' holds at most two values.");
    if (work->drawn->join == NULL && source->given_count > 0) return bind_say(work, place, "'given' is only for a block with a 'join'.");
    if (!(work->drawn->join == NULL ? bind_given(work, place) : bind_given_joined(work, place))) {
        return bind_say(work, place, "an argument is none of its read, or its value does not fit.");
    }
    bind_classes(work, place);
    return bind_arguments_once(work, place) || bind_say(work, place, "an argument that its read needs is missing, or one is given twice.");
}

static bool bind_shown(bind_work *work, uint32_t place) {
    const screendoc_source *shown = &work->doc->sources[place];
    const char *name = work->drawn->join != NULL ? NULL : work->drawn->sources[place].name;
    if (name != NULL && !core_str_eq(shown->name, core_str_from_cstr(name))) return false;
    if (shown->read->table != pageblocks_table(work->bound, place)) return bind_say(work, place, "its read gives other rows here.");
    if (!bind_words(work, place)) return bind_say(work, place, "'words' need name, area and calm, and for more than one row also one and many.");
    if (!bind_columns(work, place)) return bind_say(work, place, "a column it shows cannot stand on a page.");
    if (!bind_lists(work, place)) return bind_say(work, place, "a list is drawn of which no column is shown.");
    return bind_buttons(work, place) || bind_say(work, place, "its rows have no id, so a button in them may only lead somewhere, "
                                                              "or ask with a form and always-filled columns of matching kind.");
}

static bool bind_all(bind_work *work) {
    uint32_t shown = work->drawn->join != NULL ? 1 : work->drawn->source_count;
    if (!bind_document(work) || work->doc->source_count != shown) return false;
    for (uint32_t place = 0; place < work->drawn->source_count; place++) {
        if (!bind_look(work, place)) return false;
    }
    for (uint32_t place = 0; place < shown; place++) {
        if (!bind_shown(work, place)) return false;
    }
    return bind_list_buttons(work);
}

static bool bind_part_whole(const pageblocks_part *part) {
    if (part == NULL || part->drawn == NULL || !pageblocks_settings_sound(part)) return false;
    const screenblock_drawn *drawn = part->drawn;
    if (drawn->document == NULL || drawn->name == NULL || (part->words == NULL && drawn->source_count > 0)) return false;
    if (drawn->join == NULL) return drawn->joined == NULL;
    return drawn->joined != NULL && drawn->source_count > 0;
}

static bool bind_need(const bind_work *work, const screenblock_need *need, const screenblock_rights *rights) {
    screenblock_need least = {0};
    if (rights == NULL) return true;
    if (screenblock_need_derive(work->drawn, work->doc, rights, &least) != SCREENBLOCK_SOUND) {
        return bind_refuse(work, "need: who may see this cannot be told from its reads.");
    }
    return screenblock_need_covers(need, &least) || bind_refuse(work, "need: asks for less than the reads of the block do.");
}

static core_arena_t *bind_room(const pageblocks_binding *binding) {
    return binding->kept == NULL ? binding->arena : binding->kept;
}

static void bind_done(const bind_work *work, bool good) {
    if (!good) work->bound->part = NULL;
    if (good && work->kept != work->arena) work->bound->doc = work->doc;
}

bool pageblocks_bind_why(pageblocks_bound *bound, const pageblocks_part *part, const screenblock_need *need, const pageblocks_binding *binding) {
    const char *name = NULL;
    memset(bound, 0, sizeof *bound);
    if (!bind_part_whole(part) || binding->documents == NULL || binding->arena == NULL) return false;
    bind_work work = {.bound = bound, .drawn = part->drawn, .arena = binding->arena, .why = binding->why, .kept = bind_room(binding)};
    if (face_sources_check(part->drawn->sources, part->drawn->source_count, &name) != FACE_SOUND) {
        return bind_refuse(&work, "sources: 'from' or 'also' names a source or column that is not there.");
    }
    size_t mark = core_arena_mark(binding->arena);
    bound->part = part;
    bool good = pageblocks_documents(&work.documents, part, binding->documents, work.kept) && bind_all(&work) &&
                bind_need(&work, need, binding->rights);
    bind_done(&work, core_arena_reset_to(binding->arena, mark) && good);
    return bound->part != NULL;
}

bool pageblocks_bind(pageblocks_bound *bound, const pageblocks_part *part, const screendoc_rules *documents, core_arena_t *arena) {
    const pageblocks_binding binding = {.documents = documents, .arena = arena};
    return pageblocks_bind_why(bound, part, NULL, &binding);
}
