#include "lib/view/panels/src/panels_internal.h"

#include "lib/base/core/buf.h"
#include "lib/fmt/jw/jw.h"

static const char dock_catalog[] = "\"io.github.simplesoftwareorg.jui.dock.v1\"";
static const char overlay_catalog[] = "\"io.github.simplesoftwareorg.jui.overlay.v1\"";
static const char send_panel[] = "{\"event\":{\"name\":\"layout.change\","
    "\"context\":{\"change\":{\"@path\":\"change\"},\"base\":{\"@path\":\"/dock/revision\"}}}}";
static const char send_undo[] = "{\"event\":{\"name\":\"layout.change\","
    "\"context\":{\"change\":\"undo\",\"base\":{\"@path\":\"/dock/revision\"}}}}";
static const char send_standard[] = "{\"event\":{\"name\":\"layout.change\","
    "\"context\":{\"change\":\"standard\",\"base\":{\"@path\":\"/dock/revision\"}}}}";
static const char send_drag[] = "{\"event\":{\"name\":\"layout.change\","
    "\"context\":{\"change\":{\"@path\":\"/dock/change\"},\"base\":{\"@path\":\"/dock/revision\"}}}}";

typedef struct own_prop {
    const char *label;
    const char *type;
    const char *key;
    const char *json;
} own_prop;

static const own_prop own_props[] = {
    {"root", "Column", "children", "[\"Bar\",\"Dock\"]"},
    {"Bar", "Row", "align", "\"center\""},
    {"Bar", "Row", "children", "[\"Add\",\"Undo\",\"Standard\"]"},
    {"Add", "Popover", "@catalogId", overlay_catalog},
    {"Add", "Popover", "open", "{\"@path\":\"/adding\"}"},
    {"Add", "Popover", "children", "[\"AddTitle\",\"AddCard\"]"},
    {"AddTitle", "Text", "text", "\"Add panel\""},
    {"AddCard", "Card", "child", "\"Closed\""},
    {"Closed", "List", "children", "{\"path\":\"/closed\",\"componentId\":\"ClosedRow\"}"},
    {"ClosedRow", "Button", "child", "\"ClosedTitle\""},
    {"ClosedRow", "Button", "action", send_panel},
    {"ClosedTitle", "Text", "text", "{\"@path\":\"title\"}"},
    {"Undo", "Button", "child", "\"UndoTitle\""},
    {"Undo", "Button", "action", send_undo},
    {"UndoTitle", "Text", "text", "\"Undo\""},
    {"Standard", "Button", "child", "\"StandardTitle\""},
    {"Standard", "Button", "action", send_standard},
    {"StandardTitle", "Text", "text", "\"Back to standard\""},
    {"Mark", "DockMark", "@catalogId", dock_catalog},
    {"Dock", "Dock", "@catalogId", dock_catalog},
    {"Dock", "Dock", "weight", "1"},
    {"Dock", "Dock", "layout", "{\"@path\":\"/dock/layout\"}"},
    {"Dock", "Dock", "change", "{\"@path\":\"/dock/change\"}"},
    {"Dock", "Dock", "action", send_drag},
};

static a2ui_view_rc_t draw_own(panels_work *work) {
    const panels_frame *frame = work->page->frame;
    const char *label = "";
    a2ui_view_rc_t fault = A2UI_VIEW_OK;
    for (size_t index = 0; index < sizeof own_props / sizeof own_props[0] && fault == A2UI_VIEW_OK; index++) {
        const own_prop *own = &own_props[index];
        const char *json = index == 0 && frame != NULL ? frame->children : own->json;
        if (!core_str_eq(core_str_from_cstr(own->label), core_str_from_cstr(label))) {
            fault = a2ui_view_begin_component(work->out, core_str_from_cstr(own->label), core_str_from_cstr(own->type));
        }
        label = own->label;
        if (fault != A2UI_VIEW_OK) return fault;
        fault = a2ui_view_prop_json(work->out, work->scratch, core_str_from_cstr(own->key), core_str_from_cstr(json));
    }
    return fault;
}

static void put_text(json_writer_t *writer, const char *key, const char *text) {
    json_w_key(writer, core_str_from_cstr(key));
    json_w_string(writer, core_str_from_cstr(text));
}

static void put_adding(json_writer_t *writer, const char *name) {
    char bytes[PANELS_ID_MAX];
    core_buf_t line;
    if (!core_buf_init(&line, bytes, sizeof bytes)) return;
    core_buf_put_str(&line, core_str_from_cstr("add "));
    core_buf_put_str(&line, core_str_from_cstr(name));
    json_w_key(writer, core_str_from_cstr("change"));
    json_w_string(writer, core_buf_str(&line));
}

static core_str_t finish(const json_writer_t *writer, const core_buf_t *json) {
    return json_w_done(writer) ? core_buf_str(json) : (core_str_t){0};
}

static core_str_t write_tabs(const panels_page *page, core_buf_t *json) {
    json_writer_t writer;
    const panels_known *known = &page->room->known;
    if (!json_w_init(&writer, json)) return (core_str_t){0};
    json_w_begin_array(&writer);
    for (uint32_t index = 0; index < known->count; index++) {
        const panels_row *row = &page->rows[known->rows[index]];
        json_w_begin_object(&writer);
        put_text(&writer, "value", row->name);
        put_text(&writer, "title", row->title);
        json_w_end_object(&writer);
    }
    json_w_end_array(&writer);
    return finish(&writer, json);
}

static core_str_t write_children(const panels_page *page, core_buf_t *json) {
    json_writer_t writer;
    const panels_known *known = &page->room->known;
    if (!json_w_init(&writer, json)) return (core_str_t){0};
    json_w_begin_array(&writer);
    json_w_string(&writer, core_str_from_cstr("Mark"));
    for (uint32_t index = 0; index < known->count; index++) {
        char bytes[PANELS_ID_MAX];
        core_buf_t label;
        if (!core_buf_init(&label, bytes, sizeof bytes)) continue;
        core_buf_put_str(&label, core_str_from_cstr(page->rows[known->rows[index]].name));
        core_buf_put_char(&label, 'C');
        json_w_string(&writer, core_buf_str(&label));
    }
    json_w_end_array(&writer);
    return finish(&writer, json);
}

static core_str_t write_closed(const panels_page *page, core_buf_t *json) {
    json_writer_t writer;
    if (!json_w_init(&writer, json)) return (core_str_t){0};
    json_w_begin_array(&writer);
    for (uint32_t row = 0; row < page->row_count; row++) {
        if (panels_has(&page->room->open, row)) continue;
        json_w_begin_object(&writer);
        put_text(&writer, "title", page->rows[row].title);
        put_adding(&writer, page->rows[row].name);
        json_w_end_object(&writer);
    }
    json_w_end_array(&writer);
    return finish(&writer, json);
}

typedef core_str_t (*write_fn)(const panels_page *page, core_buf_t *json);

static core_str_t written(panels_work *work, write_fn write) {
    core_buf_t json;
    if (!core_buf_init(&json, work->room->json, sizeof work->room->json)) return (core_str_t){0};
    return write(work->page, &json);
}

static core_str_t write_layout(const panels_page *page, core_buf_t *json) {
    json_writer_t writer;
    if (!json_w_init(&writer, json)) return (core_str_t){0};
    json_w_string(&writer, core_str_from_cstr(page->room->text));
    return finish(&writer, json);
}

static a2ui_view_rc_t put_data(panels_work *work, const char *path, core_str_t json) {
    return a2ui_view_set_data_json(work->out, work->scratch, core_str_from_cstr(path), json);
}

static a2ui_view_rc_t put_prop(panels_work *work, const char *key, write_fn write) {
    return a2ui_view_prop_json(work->out, work->scratch, core_str_from_cstr(key), written(work, write));
}

static a2ui_view_rc_t set_data(panels_work *work) {
    core_str_t revision = core_str_from_cstr("/dock/revision");
    a2ui_view_rc_t fault = put_data(work, "/dock/layout", written(work, write_layout));
    if (fault == A2UI_VIEW_OK) fault = a2ui_view_set_data_i64(work->out, work->scratch, revision, work->page->revision);
    if (fault == A2UI_VIEW_OK) fault = put_data(work, "/closed", written(work, write_closed));
    if (fault == A2UI_VIEW_OK) fault = put_data(work, "/adding", core_str_from_cstr("false"));
    return fault;
}

a2ui_view_rc_t panels_draw_page(panels_work *work) {
    const panels_frame *frame = work->page->frame;
    a2ui_view_rc_t fault;
    a2ui_view_reset(work->out);
    work->components = frame == NULL ? 0 : frame->parts;
    work->drawn = work->components;
    work->crowded = false;
    fault = a2ui_view_set_meta(work->out, core_str_from_cstr("1.0"), work->page->surface_id, work->page->catalog_id);
    if (fault == A2UI_VIEW_OK) fault = draw_own(work);
    if (fault == A2UI_VIEW_OK) fault = put_prop(work, "tabs", write_tabs);
    if (fault == A2UI_VIEW_OK) fault = put_prop(work, "children", write_children);
    if (fault == A2UI_VIEW_OK) fault = set_data(work);
    if (fault == A2UI_VIEW_OK && frame != NULL) fault = frame->draw(frame->context, work->out, work->scratch);
    return fault == A2UI_VIEW_OK ? panels_draw_known(work) : fault;
}
