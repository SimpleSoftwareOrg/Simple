#include "lib/view/facelist/src/face_detail_internal.h"

static const char face_detail_catalog[] = "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json";
static const char face_detail_not_shown[] = "not shown";
static const char *const face_detail_fact_ids[] = {"f0", "f1", "f2", "f3", "f4", "f5", "f6", "f7", "f8", "f9", "f10", "f11"};
static const char *const face_detail_key_ids[] = {"k0", "k1", "k2", "k3", "k4", "k5", "k6", "k7", "k8", "k9", "k10", "k11"};
static const char *const face_detail_val_ids[] = {"v0", "v1", "v2", "v3", "v4", "v5", "v6", "v7", "v8", "v9", "v10", "v11"};
static const char *const face_detail_title_ids[] = {"t0", "t1", "t2"};
static const char *const face_detail_list_ids[] = {"l0", "l1", "l2"};
static const char *const face_detail_none_ids[] = {"n0", "n1", "n2"};
static const char *const face_detail_btn_ids[] = {"b0", "b1", "b2"};
static const char *const face_detail_outer_ids[] = {"o0", "o1", "o2"};
static const char *const face_detail_arrow_ids[] = {"a0", "a1", "a2"};
static const char *const face_detail_row_ids[] = {"r0", "r1", "r2"};
static const char *const face_detail_col_ids[] = {"c0", "c1", "c2"};
static const char *const face_detail_cell_ids[FACE_DETAIL_LISTS_MAX][FACE_DETAIL_PICK_MAX] = {
    {"d00", "d01", "d02", "d03"},
    {"d10", "d11", "d12", "d13"},
    {"d20", "d21", "d22", "d23"},
};

typedef struct face_detail_cell {
    const char *part_id;
    const char *path;
    bool caption;
    uint8_t reserved[7];
} face_detail_cell;

static void face_detail_write_root(json_writer_t *writer) {
    json_w_begin_object(writer);
    face_list_key_cstr(writer, "id", "root");
    face_list_key_cstr(writer, "component", "Column");
    json_w_key(writer, core_str_from_cstr("children"));
    json_w_begin_array(writer);
    face_list_str(writer, "calm");
    face_list_str(writer, "rows");
    json_w_end_array(writer);
    json_w_end_object(writer);
}

static void face_detail_write_thing_col(json_writer_t *writer, const face_detail_ask *ask, const face_detail_summary *summary) {
    json_w_begin_object(writer);
    face_list_key_cstr(writer, "id", "row");
    face_list_key_cstr(writer, "component", "Column");
    json_w_key(writer, core_str_from_cstr("children"));
    json_w_begin_array(writer);
    if (summary->headline != NULL) face_list_str(writer, "hl");
    for (uint32_t index = 0; index < summary->facts.count; index++) face_list_str(writer, face_detail_fact_ids[index]);
    for (uint32_t index = 0; index < ask->list_count; index++) {
        face_detail_list_pick pick;
        face_detail_pick_list(ask, index, &pick);
        face_list_str(writer, face_detail_title_ids[index]);
        face_list_str(writer, pick.open ? face_detail_list_ids[index] : face_detail_none_ids[index]);
    }
    json_w_end_array(writer);
    json_w_end_object(writer);
}

static void face_detail_write_headline(json_writer_t *writer, const rows_field *headline) {
    json_w_begin_object(writer);
    face_list_key_cstr(writer, "id", "hl");
    face_list_key_cstr(writer, "component", "Text");
    face_list_key_bool(writer, "juiVerbatim", true);
    face_list_path_binding(writer, "text", headline->name);
    json_w_end_object(writer);
}

static void face_detail_write_fact_value(json_writer_t *writer, uint32_t index, const rows_field *field, bool closed) {
    json_w_begin_object(writer);
    face_list_key_cstr(writer, "id", face_detail_val_ids[index]);
    face_list_key_cstr(writer, "component", "Text");
    if (closed) {
        face_list_key_cstr(writer, "text", face_detail_not_shown);
    } else {
        face_list_key_bool(writer, "juiVerbatim", true);
        face_list_path_binding(writer, "text", field->name);
    }
    face_list_key_u64(writer, "weight", 2);
    json_w_end_object(writer);
}

static void face_detail_write_fact(json_writer_t *writer, uint32_t index, const rows_field *field, bool closed) {
    json_w_begin_object(writer);
    face_list_key_cstr(writer, "id", face_detail_fact_ids[index]);
    face_list_key_cstr(writer, "component", "Row");
    json_w_key(writer, core_str_from_cstr("children"));
    json_w_begin_array(writer);
    face_list_str(writer, face_detail_key_ids[index]);
    face_list_str(writer, face_detail_val_ids[index]);
    json_w_end_array(writer);
    json_w_end_object(writer);
    json_w_begin_object(writer);
    face_list_key_cstr(writer, "id", face_detail_key_ids[index]);
    face_list_key_cstr(writer, "component", "Text");
    face_list_key_cstr(writer, "text", field->label);
    face_list_key_cstr(writer, "variant", "caption");
    face_list_key_u64(writer, "weight", 1);
    json_w_end_object(writer);
    face_detail_write_fact_value(writer, index, field, closed);
}

static void face_detail_write_cell(json_writer_t *writer, const face_detail_cell *cell) {
    json_w_begin_object(writer);
    face_list_key_cstr(writer, "id", cell->part_id);
    face_list_key_cstr(writer, "component", "Text");
    face_list_key_bool(writer, "juiVerbatim", true);
    face_list_path_binding(writer, "text", cell->path);
    if (cell->caption) face_list_key_cstr(writer, "variant", "caption");
    json_w_end_object(writer);
}

static void face_detail_write_open_frame(json_writer_t *writer, uint32_t slot, const char *opens) {
    json_w_begin_object(writer);
    face_list_key_cstr(writer, "id", face_detail_btn_ids[slot]);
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
    face_list_key_cstr(writer, "child", face_detail_outer_ids[slot]);
    json_w_end_object(writer);
}

static void face_detail_write_outer_row(json_writer_t *writer, uint32_t slot) {
    json_w_begin_object(writer);
    face_list_key_cstr(writer, "id", face_detail_outer_ids[slot]);
    face_list_key_cstr(writer, "component", "Row");
    json_w_key(writer, core_str_from_cstr("children"));
    json_w_begin_array(writer);
    face_list_str(writer, face_detail_row_ids[slot]);
    face_list_str(writer, face_detail_arrow_ids[slot]);
    json_w_end_array(writer);
    json_w_end_object(writer);
    json_w_begin_object(writer);
    face_list_key_cstr(writer, "id", face_detail_arrow_ids[slot]);
    face_list_key_cstr(writer, "component", "Icon");
    face_list_key_cstr(writer, "name", "arrowForward");
    json_w_end_object(writer);
}

static void face_detail_write_left_items(json_writer_t *writer, const face_detail_list_pick *pick, uint32_t slot, uint32_t start) {
    face_detail_cell first = {.part_id = face_detail_cell_ids[slot][0], .path = pick->columns[0]->name};
    face_detail_write_cell(writer, &first);
    for (uint32_t index = start; index < pick->count; index++) {
        uint32_t cell_index = FACE_LIST_TOP_MAX + index - start;
        face_detail_cell extra = {.part_id = face_detail_cell_ids[slot][cell_index], .path = pick->columns[index]->name, .caption = true};
        face_detail_write_cell(writer, &extra);
    }
}

static void face_detail_write_left_col(json_writer_t *writer, const face_detail_list_pick *pick, uint32_t slot) {
    uint32_t start = pick->has_right ? FACE_LIST_TOP_MAX : 1;
    json_w_begin_object(writer);
    face_list_key_cstr(writer, "id", face_detail_col_ids[slot]);
    face_list_key_cstr(writer, "component", "Column");
    face_list_key_u64(writer, "weight", 1);
    json_w_key(writer, core_str_from_cstr("children"));
    json_w_begin_array(writer);
    face_list_str(writer, face_detail_cell_ids[slot][0]);
    for (uint32_t index = start; index < pick->count; index++) {
        face_list_str(writer, face_detail_cell_ids[slot][FACE_LIST_TOP_MAX + index - start]);
    }
    json_w_end_array(writer);
    json_w_end_object(writer);
    face_detail_write_left_items(writer, pick, slot, start);
}

static void face_detail_write_list_row(json_writer_t *writer, const face_detail_list_pick *pick, uint32_t slot) {
    json_w_begin_object(writer);
    face_list_key_cstr(writer, "id", face_detail_row_ids[slot]);
    face_list_key_cstr(writer, "component", "Row");
    face_list_key_cstr(writer, "justify", "spaceBetween");
    json_w_key(writer, core_str_from_cstr("children"));
    json_w_begin_array(writer);
    face_list_str(writer, face_detail_col_ids[slot]);
    if (pick->has_right) face_list_str(writer, face_detail_cell_ids[slot][1]);
    json_w_end_array(writer);
    if (pick->link != NULL) face_list_key_u64(writer, "weight", 1);
    json_w_end_object(writer);
    face_detail_write_left_col(writer, pick, slot);
    if (pick->has_right) {
        face_detail_cell right = {.part_id = face_detail_cell_ids[slot][1], .path = pick->columns[1]->name};
        face_detail_write_cell(writer, &right);
    }
}

static void face_detail_write_list_title(json_writer_t *writer, core_str_t title, uint32_t slot) {
    json_w_begin_object(writer);
    face_list_key_cstr(writer, "id", face_detail_title_ids[slot]);
    face_list_key_cstr(writer, "component", "Text");
    face_list_key_str(writer, "text", title);
    json_w_end_object(writer);
}

static void face_detail_write_list(json_writer_t *writer, const face_detail_list_pick *pick, core_str_t title, uint32_t slot) {
    face_detail_write_list_title(writer, title, slot);
    if (!pick->open) {
        json_w_begin_object(writer);
        face_list_key_cstr(writer, "id", face_detail_none_ids[slot]);
        face_list_key_cstr(writer, "component", "Text");
        face_list_key_cstr(writer, "text", face_detail_not_shown);
        json_w_end_object(writer);
        return;
    }
    const char *child = pick->link != NULL ? face_detail_btn_ids[slot] : face_detail_row_ids[slot];
    face_list_write_template(writer, face_detail_list_ids[slot], core_str_from_cstr(pick->list->name), child);
    if (pick->link != NULL) {
        face_detail_write_open_frame(writer, slot, pick->link->name);
        face_detail_write_outer_row(writer, slot);
    }
    face_detail_write_list_row(writer, pick, slot);
}

static void face_detail_write_frame(json_writer_t *writer, const face_detail_ask *ask, const face_detail_summary *summary) {
    char room[FACE_LIST_PATH_MAX];
    core_str_t path;
    face_list_source_path(room, ask->name, "/rows", &path);
    face_detail_write_root(writer);
    face_list_write_calm(writer, ask->name);
    face_list_write_template(writer, "rows", path, "row");
    face_detail_write_thing_col(writer, ask, summary);
}

static void face_detail_write_parts(json_writer_t *writer, const face_detail_ask *ask, const face_detail_summary *summary) {
    json_w_key(writer, core_str_from_cstr("components"));
    json_w_begin_array(writer);
    face_detail_write_frame(writer, ask, summary);
    if (summary->headline != NULL) face_detail_write_headline(writer, summary->headline);
    for (uint32_t index = 0; index < summary->facts.count; index++) {
        bool closed = ((summary->facts.closed >> index) & 1U) != 0;
        face_detail_write_fact(writer, index, summary->facts.facts[index], closed);
    }
    for (uint32_t index = 0; index < ask->list_count; index++) {
        face_detail_list_pick pick;
        face_detail_pick_list(ask, index, &pick);
        face_detail_write_list(writer, &pick, ask->lists[index].title, index);
    }
    json_w_end_array(writer);
}

face_list_fault face_detail_emit(const face_detail_ask *ask, const face_detail_summary *summary, core_buf_t *out, size_t start) {
    json_writer_t writer;
    face_list_meta meta = face_detail_ask_meta(ask);
    if (!json_w_init(&writer, out)) return FACE_LIST_WRONG_ASK;
    json_w_begin_object(&writer);
    face_list_key_str(&writer, "surfaceId", ask->name);
    face_list_key_cstr(&writer, "catalogId", face_detail_catalog);
    face_list_fault fault = face_list_write_meta(&writer, &meta);
    if (fault == FACE_LIST_MADE) face_detail_write_parts(&writer, ask, summary);
    json_w_end_object(&writer);
    return face_list_write_finish(&writer, out, start, fault);
}
