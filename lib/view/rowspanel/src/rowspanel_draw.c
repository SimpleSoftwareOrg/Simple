#include "lib/view/rowspanel/src/rowspanel_internal.h"

enum { DRAW_SPOKEN = ROWSPANEL_TITLE_MAX + ROWSPANEL_SENTENCE_MAX + 4, DRAW_NUMBER = 16, DRAW_FRAME = 4 };

static const char draw_state_row[] = "\"io.github.simplesoftwareorg.jui.work.v1\"";
static const char draw_grid[] = "\"io.github.simplesoftwareorg.jui.table.v1\"";

typedef struct draw_prop {
    const char *key;
    const char *json;
} draw_prop;

static const draw_prop draw_row_props[] = {
    {"sign", "{\"@path\":\"sign\"}"},   {"tone", "{\"@path\":\"tone\"}"},   {"title", "{\"@path\":\"title\"}"},
    {"note", "{\"@path\":\"note\"}"},   {"label", "{\"@path\":\"label\"}"}, {"time", "{\"@path\":\"time\"}"},
    {"count", "{\"@path\":\"count\"}"}, {"value", "{\"@path\":\"value\"}"}, {"due", "{\"@path\":\"due\"}"},
};

static const char *const draw_fields[] = {
    [ROWSPANEL_TITLE] = "title",
    [ROWSPANEL_NOTE] = "note",
    [ROWSPANEL_LABEL] = "label",
    [ROWSPANEL_TIME] = "time",
    [ROWSPANEL_COUNT] = "count",
};

static const char *const draw_parts[ROWSPANEL_COLUMNS_MAX] = {"c0", "c1", "c2", "c3", "c4"};
static const char *const draw_columns[ROWSPANEL_COLUMNS_MAX + 1] = {"", "c0", "c0 c1", "c0 c1 c2", "c0 c1 c2 c3", "c0 c1 c2 c3 c4"};

static core_str_t draw_sentence(const rowspanel_work *work) {
    if (work->old) return work->list->unknown;
    return work->list->total == 0 ? work->list->empty : work->list->says;
}

static core_str_t draw_table_empty(const rowspanel_work *work) {
    return work->old ? work->list->unknown : (work->shown == 0 ? work->list->empty : work->list->says);
}

static void draw_words(const rowspanel_work *work, const char *key, core_str_t before, core_str_t sentence) {
    char bytes[DRAW_SPOKEN];
    core_buf_t line;
    if (!core_buf_init(&line, bytes, sizeof bytes)) return;
    rowspanel_clean(before, ROWSPANEL_TITLE_MAX, &line);
    if (before.len > 0) core_buf_put_str(&line, core_str_from_cstr(": "));
    rowspanel_clean(sentence, ROWSPANEL_SENTENCE_MAX, &line);
    panels_text(work->pen, key, core_buf_str(&line));
}

static void draw_head(const rowspanel_work *work, const char *part) {
    rowspanel_look look = rowspanel_head_look(work);
    char bytes[DRAW_NUMBER];
    core_buf_t number;
    panels_part(work->pen, part, "StateRow");
    panels_prop(work->pen, "@catalogId", draw_state_row);
    panels_text(work->pen, "sign", core_str_from_cstr(look.sign));
    if (look.tone[0] != '\0') panels_text(work->pen, "tone", core_str_from_cstr(look.tone));
    draw_words(work, "title", (core_str_t){0}, draw_sentence(work));
    draw_words(work, "spoken", work->list->title, draw_sentence(work));
    if (work->old || work->list->total == 0 || !core_buf_init(&number, bytes, sizeof bytes)) return;
    core_buf_put_u64(&number, work->list->total);
    panels_prop(work->pen, "count", core_buf_cstr(&number));
}

static void draw_action(const rowspanel_work *work, core_str_t name, bool with_row) {
    core_str_t json = rowspanel_action_json(work, name, with_row);
    panels_prop(work->pen, "action", json.ptr);
}

static uint32_t draw_list(const rowspanel_work *work) {
    panels_part(work->pen, "body", "Column");
    panels_list(work->pen, "rows", "row");
    panels_part(work->pen, "row", "StateRow");
    panels_prop(work->pen, "@catalogId", draw_state_row);
    for (size_t index = 0; index < sizeof draw_row_props / sizeof *draw_row_props; index++) {
        panels_prop(work->pen, draw_row_props[index].key, draw_row_props[index].json);
    }
    if (work->list->open.len > 0) draw_action(work, work->list->open, true);
    return work->shown;
}

static void draw_column(const rowspanel_work *work, uint32_t index) {
    const rowspanel_column *column = &work->list->columns[index];
    char bytes[ROWSPANEL_TITLE_MAX + 1];
    core_buf_t title;
    panels_part(work->pen, draw_parts[index], "DataColumn");
    panels_prop(work->pen, "@catalogId", draw_grid);
    panels_text(work->pen, "field", core_str_from_cstr(draw_fields[column->field]));
    if (core_buf_init(&title, bytes, sizeof bytes)) {
        rowspanel_clean(column->title, ROWSPANEL_TITLE_MAX, &title);
        panels_text(work->pen, "title", core_buf_str(&title));
    }
    panels_text(work->pen, "type", core_str_from_cstr(column->field == ROWSPANEL_COUNT ? "number" : "text"));
}

static uint32_t draw_table(const rowspanel_work *work) {
    panels_part(work->pen, "body", "DataGrid");
    panels_prop(work->pen, "@catalogId", draw_grid);
    panels_prop(work->pen, "rows", rowspanel_path_json(work, "rows").ptr);
    panels_prop(work->pen, "sort", rowspanel_path_json(work, "sort").ptr);
    panels_text(work->pen, "rowKey", core_str_from_cstr("key"));
    draw_words(work, "emptyText", (core_str_t){0}, draw_table_empty(work));
    panels_children(work->pen, draw_columns[work->list->column_count]);
    for (uint32_t index = 0; index < work->list->column_count; index++) draw_column(work, index);
    panels_data(work->pen, "sort", core_str_from_cstr("\"\""));
    return work->list->column_count;
}

static uint32_t draw_more(const rowspanel_work *work) {
    panels_part(work->pen, "more", "Column");
    panels_list(work->pen, "more", "more_row");
    panels_part(work->pen, "more_row", "StateRow");
    panels_prop(work->pen, "@catalogId", draw_state_row);
    panels_prop(work->pen, "title", "{\"@path\":\"title\"}");
    draw_action(work, work->list->all, false);
    panels_data(work->pen, "rows", rowspanel_rows_json(work));
    panels_data(work->pen, "more", rowspanel_more_json(work));
    return work->list->total > work->shown ? 1 : 0;
}

uint32_t rowspanel_draw(panels_pen *pen, const rowspanel_list *list, rowspanel_room *room) {
    rowspanel_work work = {.pen = pen, .list = list, .room = room};
    uint32_t parts = DRAW_FRAME;
    if (pen->fault != A2UI_VIEW_OK) return 0;
    if (!rowspanel_sound(list)) {
        pen->fault = A2UI_VIEW_BAD_ARG;
        return 0;
    }
    work.old = rowspanel_is_old(&list->news);
    work.shown = rowspanel_pick(list, room->picked);
    if (list->form == ROWSPANEL_LINE) {
        draw_head(&work, "");
        return 1;
    }
    panels_part(pen, "", "Column");
    panels_children(pen, "head body more");
    draw_head(&work, "head");
    parts += list->form == ROWSPANEL_LIST ? draw_list(&work) : draw_table(&work);
    return parts + draw_more(&work);
}
