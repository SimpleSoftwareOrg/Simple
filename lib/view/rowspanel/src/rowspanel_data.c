#include "lib/fmt/jw/jw.h"
#include "lib/view/rowspanel/src/rowspanel_internal.h"

enum { DATA_TEXT = ROWSPANEL_SENTENCE_MAX + 1 };

core_str_t rowspanel_label(const rowspanel_list *list, const rowspanel_row *row) {
    return row->label.len > 0 ? row->label : list->words[row->state];
}

static core_str_t data_done(const json_writer_t *writer, const core_buf_t *json) {
    return json_w_done(writer) ? core_buf_str(json) : (core_str_t){0};
}

static void data_text(json_writer_t *writer, const char *key, core_str_t text, size_t most) {
    char bytes[DATA_TEXT];
    core_buf_t line;
    if (text.len == 0 || !core_buf_init(&line, bytes, sizeof bytes)) return;
    rowspanel_clean(text, most, &line);
    json_w_key(writer, core_str_from_cstr(key));
    json_w_string(writer, core_buf_str(&line));
}

static void data_number(json_writer_t *writer, const char *key, uint32_t number) {
    json_w_key(writer, core_str_from_cstr(key));
    json_w_u64(writer, number);
}

static uint32_t data_share(uint32_t share) {
    return share < ROWSPANEL_SHARE_FULL ? share : ROWSPANEL_SHARE_FULL;
}

static void data_figures(json_writer_t *writer, const rowspanel_row *row) {
    bool share = (row->has & ROWSPANEL_HAS_SHARE) != 0;
    if ((row->has & ROWSPANEL_HAS_COUNT) != 0) data_number(writer, "count", row->count);
    if (share) data_number(writer, "value", data_share(row->share));
    if (share && (row->has & ROWSPANEL_HAS_DUE) != 0) data_number(writer, "due", data_share(row->due));
}

static void data_row(const rowspanel_work *work, json_writer_t *writer, const rowspanel_row *row) {
    rowspanel_look look = rowspanel_row_look(work, row);
    json_w_begin_object(writer);
    data_text(writer, "key", row->key, ROWSPANEL_NAME_MAX);
    data_text(writer, "sign", core_str_from_cstr(look.sign), ROWSPANEL_LABEL_MAX);
    data_text(writer, "tone", core_str_from_cstr(look.tone), ROWSPANEL_LABEL_MAX);
    data_text(writer, "title", row->title.len > 0 ? row->title : row->key, ROWSPANEL_TITLE_MAX);
    data_text(writer, "note", row->note, ROWSPANEL_NOTE_MAX);
    data_text(writer, "label", rowspanel_label(work->list, row), ROWSPANEL_LABEL_MAX);
    data_text(writer, "time", row->time, ROWSPANEL_LABEL_MAX);
    data_figures(writer, row);
    json_w_end_object(writer);
}

core_str_t rowspanel_rows_json(const rowspanel_work *work) {
    json_writer_t writer;
    core_buf_t json;
    if (!core_buf_init(&json, work->room->json, sizeof work->room->json) || !json_w_init(&writer, &json)) return (core_str_t){0};
    json_w_begin_array(&writer);
    for (uint32_t place = 0; place < work->shown; place++) data_row(work, &writer, &work->list->rows[work->room->picked[place]]);
    json_w_end_array(&writer);
    return data_done(&writer, &json);
}

static void data_more_words(const rowspanel_work *work, json_writer_t *writer) {
    char bytes[DATA_TEXT];
    core_buf_t line;
    core_str_t before;
    core_str_t after;
    if (!core_buf_init(&line, bytes, sizeof bytes)) return;
    (void)core_str_split_once(work->list->more, core_str_from_cstr("#"), &before, &after);
    rowspanel_clean(before, ROWSPANEL_NAME_MAX, &line);
    core_buf_put_u64(&line, work->list->total - work->shown);
    rowspanel_clean(after, ROWSPANEL_NAME_MAX, &line);
    json_w_begin_object(writer);
    data_text(writer, "title", core_buf_str(&line), ROWSPANEL_SENTENCE_MAX);
    json_w_end_object(writer);
}

core_str_t rowspanel_more_json(const rowspanel_work *work) {
    json_writer_t writer;
    core_buf_t json;
    if (!core_buf_init(&json, work->room->json, sizeof work->room->json) || !json_w_init(&writer, &json)) return (core_str_t){0};
    json_w_begin_array(&writer);
    if (work->list->total > work->shown) data_more_words(work, &writer);
    json_w_end_array(&writer);
    return data_done(&writer, &json);
}

static core_str_t data_put(const rowspanel_work *work, const core_str_t *pieces, uint32_t count) {
    core_buf_t json;
    if (!core_buf_init(&json, work->room->json, sizeof work->room->json)) return (core_str_t){0};
    for (uint32_t piece = 0; piece < count; piece++) core_buf_put_str(&json, pieces[piece]);
    return core_buf_str(&json);
}

core_str_t rowspanel_action_json(const rowspanel_work *work, core_str_t name, bool with_row) {
    const core_str_t pieces[] = {
        core_str_from_cstr("{\"event\":{\"name\":\""),
        name,
        core_str_from_cstr(with_row ? "\",\"context\":{\"row\":{\"@path\":\"key\"}}}}" : "\"}}"),
    };
    return data_put(work, pieces, sizeof pieces / sizeof *pieces);
}

core_str_t rowspanel_path_json(const rowspanel_work *work, const char *path) {
    const core_str_t pieces[] = {
        core_str_from_cstr("{\"@path\":\"/"),
        core_str_from_cstr(work->pen->panel),
        core_str_from_cstr("C/"),
        core_str_from_cstr(path),
        core_str_from_cstr("\"}"),
    };
    return data_put(work, pieces, sizeof pieces / sizeof *pieces);
}
