#include <string.h>

#include "lib/view/facelist/src/face_list_internal.h"

static const char face_list_catalog[] = "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json";
static const char *const face_list_head_ids[] = {"h0", "h1", "h2", "h3", "h4", "h5"};
static const char *const face_list_cell_ids[] = {"c0", "c1", "c2", "c3", "c4", "c5"};

static void face_list_key_str(json_writer_t *writer, const char *key, core_str_t value) {
    json_w_key(writer, core_str_from_cstr(key));
    json_w_string(writer, value);
}

static void face_list_key_cstr(json_writer_t *writer, const char *key, const char *value) {
    face_list_key_str(writer, key, core_str_from_cstr(value));
}

static void face_list_key_u64(json_writer_t *writer, const char *key, uint64_t value) {
    json_w_key(writer, core_str_from_cstr(key));
    json_w_u64(writer, value);
}

static void face_list_key_bool(json_writer_t *writer, const char *key, bool value) {
    json_w_key(writer, core_str_from_cstr(key));
    json_w_bool(writer, value);
}

static void face_list_str(json_writer_t *writer, const char *value) {
    json_w_string(writer, core_str_from_cstr(value));
}

static void face_list_path_binding(json_writer_t *writer, const char *key, const char *path) {
    json_w_key(writer, core_str_from_cstr(key));
    json_w_begin_object(writer);
    face_list_key_cstr(writer, "@path", path);
    json_w_end_object(writer);
}

static void face_list_source_path(char room[FACE_LIST_PATH_MAX], core_str_t name, const char *tail, core_str_t *path) {
    size_t tail_len = strlen(tail);
    room[0] = '/';
    memcpy(room + 1, name.ptr, name.len);
    memcpy(room + 1 + name.len, tail, tail_len);
    *path = (core_str_t){.ptr = room, .len = 1 + name.len + tail_len};
}

static face_list_fault face_list_write_source(json_writer_t *writer, const face_list_ask *ask) {
    face_list_fault fault = FACE_LIST_MADE;
    json_w_key(writer, ask->name);
    json_w_begin_object(writer);
    face_list_key_str(writer, "read", ask->read);
    face_list_key_u64(writer, "rows", ask->rows);
    if (ask->arguments.len > 0 && json_w_ok(writer)) {
        json_w_key(writer, core_str_from_cstr("args"));
        fault = face_list_write_args(writer, ask->arguments);
    }
    json_w_end_object(writer);
    return fault;
}

static face_list_fault face_list_write_meta(json_writer_t *writer, const face_list_ask *ask) {
    json_w_key(writer, core_str_from_cstr("metadata"));
    json_w_begin_object(writer);
    json_w_key(writer, core_str_from_cstr("extensions"));
    json_w_begin_object(writer);
    json_w_key(writer, core_str_from_cstr("simple_screen"));
    json_w_begin_object(writer);
    face_list_key_str(writer, "title", ask->title);
    face_list_key_str(writer, "icon", ask->icon);
    json_w_key(writer, core_str_from_cstr("sources"));
    json_w_begin_object(writer);
    face_list_fault fault = face_list_write_source(writer, ask);
    json_w_end_object(writer);
    json_w_end_object(writer);
    json_w_end_object(writer);
    json_w_end_object(writer);
    return fault;
}

static void face_list_write_root(json_writer_t *writer, bool wide) {
    json_w_begin_object(writer);
    face_list_key_cstr(writer, "id", "root");
    face_list_key_cstr(writer, "component", "Column");
    json_w_key(writer, core_str_from_cstr("children"));
    json_w_begin_array(writer);
    face_list_str(writer, "calm");
    if (wide) face_list_str(writer, "head");
    face_list_str(writer, "rows");
    json_w_end_array(writer);
    json_w_end_object(writer);
}

typedef struct face_list_slot {
    const char *part_id;
    const char *tail;
    const char *child;
} face_list_slot;

typedef struct face_list_cell {
    const char *part_id;
    const char *name;
    uint8_t weight;
    bool caption;
    uint8_t reserved[6];
} face_list_cell;

static void face_list_write_template(json_writer_t *writer, core_str_t name, const face_list_slot *slot) {
    char room[FACE_LIST_PATH_MAX];
    core_str_t path;
    face_list_source_path(room, name, slot->tail, &path);
    json_w_begin_object(writer);
    face_list_key_cstr(writer, "id", slot->part_id);
    face_list_key_cstr(writer, "component", "Column");
    json_w_key(writer, core_str_from_cstr("children"));
    json_w_begin_object(writer);
    face_list_key_str(writer, "path", path);
    face_list_key_cstr(writer, "componentId", slot->child);
    json_w_end_object(writer);
    json_w_end_object(writer);
}

static void face_list_write_calm(json_writer_t *writer, core_str_t name) {
    face_list_slot slot = {.part_id = "calm", .tail = "/none", .child = "calm_t"};
    face_list_write_template(writer, name, &slot);
    json_w_begin_object(writer);
    face_list_key_cstr(writer, "id", "calm_t");
    face_list_key_cstr(writer, "component", "Text");
    face_list_key_bool(writer, "juiVerbatim", true);
    face_list_path_binding(writer, "text", "text");
    json_w_end_object(writer);
}

static void face_list_write_head_cell(json_writer_t *writer, const char *part_id, const char *label, uint64_t weight) {
    json_w_begin_object(writer);
    face_list_key_cstr(writer, "id", part_id);
    face_list_key_cstr(writer, "component", "Text");
    face_list_key_cstr(writer, "text", label);
    face_list_key_cstr(writer, "variant", "caption");
    face_list_key_u64(writer, "weight", weight);
    json_w_end_object(writer);
}

static void face_list_write_head(json_writer_t *writer, const face_list_plan *plan, bool opens) {
    json_w_begin_object(writer);
    face_list_key_cstr(writer, "id", "head");
    face_list_key_cstr(writer, "component", "Row");
    json_w_key(writer, core_str_from_cstr("children"));
    json_w_begin_array(writer);
    for (uint32_t index = 0; index < plan->count; index++) face_list_str(writer, face_list_head_ids[index]);
    if (opens) face_list_str(writer, "h_go");
    json_w_end_array(writer);
    json_w_end_object(writer);
    for (uint32_t index = 0; index < plan->count; index++) {
        face_list_write_head_cell(writer, face_list_head_ids[index], plan->columns[index].field->label, plan->columns[index].weight);
    }
    if (opens) face_list_write_head_cell(writer, "h_go", "Open", FACE_LIST_ARROW_WEIGHT);
}

static void face_list_write_open_row(json_writer_t *writer, const char *opens) {
    json_w_begin_object(writer);
    face_list_key_cstr(writer, "id", "row");
    face_list_key_cstr(writer, "component", "Button");
    face_list_key_cstr(writer, "variant", "borderless");
    json_w_key(writer, core_str_from_cstr("action"));
    json_w_begin_object(writer);
    json_w_key(writer, core_str_from_cstr("event"));
    json_w_begin_object(writer);
    face_list_key_cstr(writer, "name", "_go");
    json_w_key(writer, core_str_from_cstr("context"));
    json_w_begin_object(writer);
    face_list_path_binding(writer, "to", opens);
    json_w_end_object(writer);
    json_w_end_object(writer);
    json_w_end_object(writer);
    face_list_key_cstr(writer, "child", "row_r");
    json_w_end_object(writer);
}

static void face_list_write_open_frame(json_writer_t *writer, const char *opens) {
    face_list_write_open_row(writer, opens);
    json_w_begin_object(writer);
    face_list_key_cstr(writer, "id", "row_r");
    face_list_key_cstr(writer, "component", "Row");
    json_w_key(writer, core_str_from_cstr("children"));
    json_w_begin_array(writer);
    face_list_str(writer, "row_in");
    face_list_str(writer, "row_go");
    json_w_end_array(writer);
    json_w_end_object(writer);
    json_w_begin_object(writer);
    face_list_key_cstr(writer, "id", "row_go");
    face_list_key_cstr(writer, "component", "Icon");
    face_list_key_cstr(writer, "name", "arrowForward");
    json_w_end_object(writer);
}

static void face_list_write_cell(json_writer_t *writer, const face_list_cell *cell) {
    json_w_begin_object(writer);
    face_list_key_cstr(writer, "id", cell->part_id);
    face_list_key_cstr(writer, "component", "Text");
    face_list_key_bool(writer, "juiVerbatim", true);
    face_list_path_binding(writer, "text", cell->name);
    if (cell->caption) face_list_key_cstr(writer, "variant", "caption");
    if (cell->weight > 0) face_list_key_u64(writer, "weight", cell->weight);
    json_w_end_object(writer);
}

static void face_list_write_row_go(json_writer_t *writer) {
    json_w_begin_object(writer);
    face_list_key_cstr(writer, "id", "row_go");
    face_list_key_cstr(writer, "component", "Icon");
    face_list_key_cstr(writer, "name", "arrowForward");
    face_list_key_u64(writer, "weight", FACE_LIST_ARROW_WEIGHT);
    json_w_end_object(writer);
}

static void face_list_write_wide_row(json_writer_t *writer, const face_list_plan *plan, bool opens) {
    json_w_begin_object(writer);
    face_list_key_cstr(writer, "id", opens ? "row_r" : "row");
    face_list_key_cstr(writer, "component", "Row");
    json_w_key(writer, core_str_from_cstr("children"));
    json_w_begin_array(writer);
    for (uint32_t index = 0; index < plan->count; index++) face_list_str(writer, face_list_cell_ids[index]);
    if (opens) face_list_str(writer, "row_go");
    json_w_end_array(writer);
    json_w_end_object(writer);
    if (opens) face_list_write_row_go(writer);
    for (uint32_t index = 0; index < plan->count; index++) {
        face_list_cell cell = {.part_id = face_list_cell_ids[index], .name = plan->columns[index].field->name, .weight = plan->columns[index].weight};
        face_list_write_cell(writer, &cell);
    }
}

static void face_list_write_phone_left(json_writer_t *writer, const face_list_plan *plan, bool has_right) {
    uint32_t start = has_right ? FACE_LIST_TOP_MAX : 1;
    json_w_begin_object(writer);
    face_list_key_cstr(writer, "id", "row_l");
    face_list_key_cstr(writer, "component", "Column");
    face_list_key_u64(writer, "weight", 1);
    json_w_key(writer, core_str_from_cstr("children"));
    json_w_begin_array(writer);
    face_list_str(writer, face_list_cell_ids[0]);
    for (uint32_t index = start; index < plan->count; index++) face_list_str(writer, face_list_cell_ids[FACE_LIST_TOP_MAX + index - start]);
    json_w_end_array(writer);
    json_w_end_object(writer);
    face_list_cell first = {.part_id = face_list_cell_ids[0], .name = plan->columns[0].field->name};
    face_list_write_cell(writer, &first);
    for (uint32_t index = start; index < plan->count; index++) {
        face_list_cell extra = {.part_id = face_list_cell_ids[FACE_LIST_TOP_MAX + index - start], .name = plan->columns[index].field->name, .caption = true};
        face_list_write_cell(writer, &extra);
    }
}

static void face_list_write_phone_row(json_writer_t *writer, const face_list_plan *plan, const char *row_name, bool framed) {
    bool has_right = face_list_has_right(plan);
    json_w_begin_object(writer);
    face_list_key_cstr(writer, "id", row_name);
    face_list_key_cstr(writer, "component", "Row");
    face_list_key_cstr(writer, "justify", "spaceBetween");
    json_w_key(writer, core_str_from_cstr("children"));
    json_w_begin_array(writer);
    face_list_str(writer, "row_l");
    if (has_right) face_list_str(writer, face_list_cell_ids[1]);
    json_w_end_array(writer);
    if (framed) face_list_key_u64(writer, "weight", 1);
    json_w_end_object(writer);
    face_list_write_phone_left(writer, plan, has_right);
    face_list_cell right = {.part_id = face_list_cell_ids[1], .name = has_right ? plan->columns[1].field->name : NULL};
    if (has_right) face_list_write_cell(writer, &right);
}

static void face_list_write_wide_parts(json_writer_t *writer, const face_list_ask *ask, const face_list_plan *plan) {
    if (ask->opens != NULL) face_list_write_open_row(writer, ask->opens);
    face_list_write_wide_row(writer, plan, ask->opens != NULL);
}

static void face_list_write_phone_parts(json_writer_t *writer, const face_list_ask *ask, const face_list_plan *plan) {
    const char *row_name = ask->opens != NULL ? "row_in" : "row";
    if (ask->opens != NULL) face_list_write_open_frame(writer, ask->opens);
    face_list_write_phone_row(writer, plan, row_name, ask->opens != NULL);
}

static void face_list_write_parts(json_writer_t *writer, const face_list_ask *ask, const face_list_plan *plan) {
    face_list_slot rows_slot = {.part_id = "rows", .tail = "/rows", .child = "row"};
    json_w_key(writer, core_str_from_cstr("components"));
    json_w_begin_array(writer);
    face_list_write_root(writer, plan->wide);
    face_list_write_calm(writer, ask->name);
    if (plan->wide) face_list_write_head(writer, plan, ask->opens != NULL);
    face_list_write_template(writer, ask->name, &rows_slot);
    if (plan->wide) {
        face_list_write_wide_parts(writer, ask, plan);
    } else {
        face_list_write_phone_parts(writer, ask, plan);
    }
    json_w_end_array(writer);
}

static face_list_fault face_list_finish(json_writer_t *writer, core_buf_t *out, size_t start, face_list_fault fault) {
    if (fault == FACE_LIST_MADE && json_w_done(writer)) return FACE_LIST_MADE;
    core_buf_truncate(out, start);
    if (core_buf_overflow(out)) return FACE_LIST_TOO_LONG;
    return fault == FACE_LIST_MADE ? FACE_LIST_WRONG_ASK : fault;
}

face_list_fault face_list_write(const face_list_ask *ask, core_buf_t *out) {
    face_list_plan plan;
    json_writer_t writer;
    if (ask == NULL || out == NULL) return FACE_LIST_WRONG_ASK;
    face_list_fault fault = face_list_planned(ask, &plan);
    if (fault != FACE_LIST_MADE) return fault;
    size_t start = core_buf_len(out);
    if (core_buf_overflow(out)) return FACE_LIST_TOO_LONG;
    if (!json_w_init(&writer, out)) return FACE_LIST_WRONG_ASK;
    json_w_begin_object(&writer);
    face_list_key_str(&writer, "surfaceId", ask->name);
    face_list_key_cstr(&writer, "catalogId", face_list_catalog);
    fault = face_list_write_meta(&writer, ask);
    if (fault == FACE_LIST_MADE) face_list_write_parts(&writer, ask, &plan);
    json_w_end_object(&writer);
    return face_list_finish(&writer, out, start, fault);
}
