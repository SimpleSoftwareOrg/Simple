#include "lib/view/screenframe/src/screenframe_work.h"

enum { DATA_LARGE_COST = 2 };

uint32_t frame_picture_cost(const screendoc *doc) {
    for (uint32_t index = 0; index < doc->part_count; index++) {
        if (core_str_eq(frame_key(doc->parts[index].value, "variant"), core_str_from_cstr("largeFeature"))) return DATA_LARGE_COST;
    }
    return 1;
}

bool frame_has_pictures(const json_value_t *row) {
    return json_len(json_obj_get(row, core_str_from_cstr("pictures"))) > 0;
}

static bool data_pictures(frame_work *work, const json_value_t *row) {
    uint32_t cost = frame_picture_cost(work->page->doc);
    if (work->data == NULL || !frame_has_pictures(row)) return true;
    if (work->pictures + cost > SCREENFRAME_PICTURES_MAX) return false;
    work->pictures += cost;
    return true;
}

void frame_row(core_buf_t *out, const json_value_t *row, bool pictures) {
    core_buf_put_char(out, '{');
    for (size_t index = 0; index < json_len(row); index++) {
        core_str_t key = json_key_at(row, index);
        if (index > 0) core_buf_put_char(out, ',');
        frame_put_string(out, key);
        core_buf_put_char(out, ':');
        if (!pictures && core_str_eq(key, core_str_from_cstr("pictures"))) {
            frame_put(out, "[]", key);
        } else if (!pictures && core_str_eq(key, core_str_from_cstr("picture_note"))) {
            frame_put(out, "[{'text':'Its picture is shown when you open it.'}]", key);
        } else {
            frame_put_value(out, json_at(row, index));
        }
    }
    core_buf_put_char(out, '}');
}

static void data_source(frame_work *work, uint32_t index) {
    const screenframe_source *source = &work->page->sources[index];
    screenframe_state state = frame_state(source);
    uint32_t shown = work->feed.rows[index];
    frame_put(work->out, ",'~':{'rows':[", work->page->doc->sources[index].name);
    for (uint32_t row = 0; row < shown && row < json_len(source->rows); row++) {
        if (row > 0) core_buf_put_char(work->out, ',');
        const json_value_t *one = json_at(source->rows, row);
        frame_row(work->out, one, data_pictures(work, one));
    }
    frame_put(work->out, "],'none':[", (core_str_t){0});
    if (state == SCREENFRAME_NONE) {
        frame_put(work->out, "{'text':", (core_str_t){0});
        frame_put_string(work->out, source->calm);
        core_buf_put_char(work->out, '}');
    }
    frame_put(work->out, state == SCREENFRAME_ROWS || state == SCREENFRAME_NONE ? "],'may':[{}]}" : "],'may':[]}", (core_str_t){0});
}

void frame_data(frame_work *work) {
    const screenframe_page *page = work->page;
    work->pictures = 0;
    frame_put(work->out, "{'_':{'route':", (core_str_t){0});
    frame_put_string(work->out, page->screen);
    frame_put(work->out, ",'who':", (core_str_t){0});
    frame_put_string(work->out, frame_words(work, "Signed in as ~", page->person));
    frame_head_words(work);
    if (work->data != NULL) {
        frame_notes_words(work);
        frame_list_words(work);
    }
    frame_put(work->out, "},'~':[]", core_str_from_cstr(screendoc_answers));
    for (uint32_t index = 0; index < page->source_count; index++) data_source(work, index);
    core_buf_put_char(work->out, '}');
}
