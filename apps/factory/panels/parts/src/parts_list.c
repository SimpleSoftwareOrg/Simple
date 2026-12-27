#include "apps/factory/panels/parts/src/parts_internal.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/jw/jw.h"

enum { LIST_NOTE = 256, LIST_JSON = PANELS_JSON_MAX - LIST_NOTE, LIST_KEY = 24, LIST_MORE = 32 };

static void list_word(json_writer_t *writer, const char *key, core_str_t word) {
    json_w_key(writer, core_str_from_cstr(key));
    json_w_string(writer, word);
}

static void list_key(json_writer_t *writer, uint64_t key) {
    char bytes[LIST_KEY];
    core_buf_t number;
    if (!core_buf_init(&number, bytes, sizeof bytes)) return;
    core_buf_put_u64(&number, key);
    list_word(writer, "id", core_buf_str(&number));
}

static bool list_row(json_writer_t *writer, const parts_rows *list, uint32_t index, char bytes[LIST_NOTE]) {
    core_buf_t note;
    parts_row row = {0};
    const parts_look *look;
    if (!core_buf_init(&note, bytes, LIST_NOTE)) return false;
    list->fill(list->facts, index, &row, &note);
    if (core_buf_len(&note) == 0 || core_buf_overflow(&note)) return false;
    look = parts_look_of(row.state);
    json_w_begin_object(writer);
    list_key(writer, row.key);
    list_word(writer, "title", row.title.len == 0 ? core_str_from_cstr("No title") : row.title);
    list_word(writer, "note", core_buf_str(&note));
    list_word(writer, "state", core_str_from_cstr(look->word));
    if (look->tone[0] != '\0') list_word(writer, "tone", core_str_from_cstr(look->tone));
    json_w_end_object(writer);
    return true;
}

static void list_data(panels_pen *pen, const parts_rows *list) {
    json_writer_t writer;
    core_buf_t json;
    if (pen->fault != A2UI_VIEW_OK) return;
    if (!core_buf_init(&json, pen->room->json, LIST_JSON) || !json_w_init(&writer, &json)) return;
    json_w_begin_array(&writer);
    for (uint32_t index = 0; index < list->count; index++) {
        if (!list_row(&writer, list, index, pen->room->json + LIST_JSON)) (void)parts_fail(pen);
    }
    json_w_end_array(&writer);
    if (!json_w_done(&writer)) (void)parts_fail(pen);
    panels_data(pen, "rows", core_buf_str(&json));
}

static void list_text(panels_pen *pen, const char *part, const char *path, const char *look) {
    panels_part(pen, part, "Text");
    panels_prop(pen, "text", path);
    panels_prop(pen, "juiVerbatim", "true");
    if (look[0] != '\0') panels_text(pen, "variant", core_str_from_cstr(look));
}

static void list_template(panels_pen *pen, const char *open) {
    const parts_press press = {.word = open};
    panels_part(pen, "row", "Button");
    panels_child(pen, "row_in");
    panels_text(pen, "variant", core_str_from_cstr("borderless"));
    parts_action(pen, &press, true);
    panels_part(pen, "row_in", "Row");
    panels_children(pen, "row_words row_state");
    panels_text(pen, "align", core_str_from_cstr("center"));
    panels_part(pen, "row_words", "Column");
    panels_children(pen, "row_title row_note");
    panels_prop(pen, "weight", "1");
    list_text(pen, "row_title", "{\"@path\":\"title\"}", "");
    list_text(pen, "row_note", "{\"@path\":\"note\"}", "caption");
    list_text(pen, "row_state", "{\"@path\":\"state\"}", "caption");
    panels_prop(pen, "juiTone", "{\"@path\":\"tone\"}");
}

static void list_more(panels_pen *pen, uint32_t more) {
    char bytes[LIST_MORE];
    core_buf_t line;
    if (!core_buf_init(&line, bytes, sizeof bytes)) return;
    if (more > 0) {
        core_buf_put_u64(&line, more);
        core_buf_put_str(&line, core_str_from_cstr(" more"));
    }
    parts_words(pen, "more", core_buf_str(&line), "caption");
}

uint32_t parts_list(panels_pen *pen, const parts_rows *list) {
    if (list->count > PANEL_LIST_MOST || list->total < list->count) return parts_fail(pen);
    panels_part(pen, "rows", "Column");
    panels_list(pen, "rows", "row");
    list_template(pen, list->open);
    list_more(pen, list->total - list->count);
    list_data(pen, list);
    return PARTS_LIST_FRAME + list->count * PARTS_LIST_ROW;
}
