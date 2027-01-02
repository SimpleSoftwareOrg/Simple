#include "lib/view/blockpage/rest/blockpage_rest.h"
#include "lib/view/blockpage/src/blockpage_internal.h"

enum { DATA_ROW_DRAWN = 5 };

static void data_words(blockpage_work *work, uint32_t source, const char *list) {
    core_buf_t *out = &work->data;
    frame_put(out, ",'~':[{'id':'", core_str_from_cstr(list));
    core_buf_put_str(out, work->key);
    frame_put(out, ".~','words':", work->block->doc->sources[source].name);
    frame_put_string(out, core_buf_str(&work->words));
    work->extra += DATA_ROW_DRAWN;
}

static bool data_first(const blockpage_work *work, uint32_t source) {
    for (uint32_t earlier = 0; earlier < source; earlier++) {
        if (work->block->sources[earlier].many.len > 0) return false;
    }
    return true;
}

static void data_press(blockpage_work *work, uint32_t source, const char *list) {
    core_buf_t *out = &work->data;
    frame_put(out, ",'~':[{'id':'press','list':'", core_str_from_cstr(list));
    blockpage_list_name(out, work->key, work->block->doc->sources[source].name, data_first(work, source));
    core_buf_put_char(out, '"');
}

bool blockpage_one_row(const screendoc_source *source) {
    int64_t most = 0;
    return json_get_i64(json_obj_get(source->value, core_str_from_cstr("rows")), &most) && most == 1;
}

static void data_place(blockpage_work *work, uint32_t source) {
    const screenframe_source *rows = &work->block->sources[source];
    core_buf_truncate(&work->words, 0);
    frame_place_words(&work->words, rows, work->feed.rows[source]);
    data_words(work, source, "head");
    if (rows->before == 0) {
        frame_put(&work->data, ",'first':[]}]", work->key);
        return;
    }
    data_press(work, source, "first");
    frame_put(&work->data, "}]}]", work->key);
}

static void data_head(blockpage_work *work, uint32_t source) {
    const screenframe_source *rows = &work->block->sources[source];
    bool one = blockpage_one_row(&work->block->doc->sources[source]);
    if (work->feed.rows[source] == 0 || (rows->before == 0 && (one || !rows->gone))) {
        frame_put(&work->data, ",'head':[]", work->key);
        return;
    }
    if (!one) {
        data_place(work, source);
        return;
    }
    data_press(work, source, "head");
    frame_put(&work->data, "}]", work->key);
}

static void data_more(blockpage_work *work, uint32_t source) {
    char list_bytes[BLOCKPAGE_LIST_BYTES];
    core_buf_t list;
    core_str_t name = work->block->doc->sources[source].name;
    bool first = data_first(work, source);
    CORE_BUF_START(&list, list_bytes);
    blockpage_list_name(&list, work->key, name, first);
    blockpage_rest_ask ask = {.rows = &work->block->sources[source], .source_value = work->block->doc->sources[source].value,
                              .key = work->key, .source = name, .list = core_buf_str(&list), .shown = work->feed.rows[source],
                              .next_answered = work->build->page.next_answered, .ends_here = (work->block->ends_here >> source & 1) != 0,
                              .first = first};
    blockpage_rest_out out = {.data = &work->data, .words = &work->words, .text = &work->text};
    work->extra += blockpage_rest_write(&ask, &out);
}

static bool data_pictures(blockpage_work *work, const json_value_t *row) {
    uint32_t cost = frame_picture_cost(work->block->doc);
    if (!frame_has_pictures(row)) return true;
    if (work->pictures + cost > SCREENFRAME_PICTURES_MAX) return false;
    work->pictures += cost;
    work->piece.pictures += cost;
    return true;
}

static void data_calm(blockpage_work *work, const screenframe_source *rows) {
    screenframe_state state = frame_state(rows);
    frame_put(&work->data, "],'none':[", work->key);
    if (state == SCREENFRAME_NONE) {
        frame_put(&work->data, "{'text':", work->key);
        frame_put_string(&work->data, rows->calm);
        core_buf_put_char(&work->data, '}');
    }
    frame_put(&work->data, state == SCREENFRAME_ROWS || state == SCREENFRAME_NONE ? "],'may':[{}]" : "],'may':[]", work->key);
}

static void data_mark(blockpage_work *work, uint32_t source) {
    work->rows_text[source] = core_buf_len(&work->data);
    work->rows_charts[source] = work->charts;
}

static void data_rows(blockpage_work *work, uint32_t source) {
    uint32_t count = work->feed.rows[source];
    work->chart.source = source;
    for (uint32_t row = 0; row < count; row++) {
        const json_value_t *one = json_at(work->block->sources[source].rows, row);
        if (row == BLOCKPAGE_ROWS_LEAST) data_mark(work, source);
        if (row > 0) core_buf_put_char(&work->data, ',');
        frame_row(&work->data, one, data_pictures(work, one));
        screenchart_row(&work->chart, one, &work->charts);
    }
    if (count <= BLOCKPAGE_ROWS_LEAST) data_mark(work, source);
    work->rows_text[source] = core_buf_len(&work->data) - work->rows_text[source];
    work->rows_charts[source].spoken = work->charts.spoken - work->rows_charts[source].spoken;
    work->rows_charts[source].drawn = work->charts.drawn - work->rows_charts[source].drawn;
}

static void data_source(blockpage_work *work, uint32_t source) {
    frame_put(&work->data, ",'~':{'rows':[", work->block->doc->sources[source].name);
    data_rows(work, source);
    data_calm(work, &work->block->sources[source]);
    data_head(work, source);
    data_more(work, source);
    core_buf_put_char(&work->data, '}');
}

static void data_state(blockpage_work *work) {
    core_buf_t *out = &work->data;
    blockpage_next(out);
    frame_put(out, "{'text':", work->key);
    frame_put_string(out, core_buf_str(&work->words));
    core_buf_put_char(out, '}');
    work->extra++;
}

static void data_states(blockpage_work *work) {
    for (uint32_t index = 0; index < work->block->source_count; index++) {
        core_buf_truncate(&work->words, 0);
        if (frame_source_words(&work->words, &work->view, index)) data_state(work);
    }
    if (work->denied || !blockpage_says(work->block->missing)) return;
    core_buf_truncate(&work->words, 0);
    blockpage_clean(&work->words, work->block->missing, BLOCKPAGE_WORDS_BYTES);
    data_state(work);
}

static void data_said(blockpage_work *work, const char *before, core_str_t words, const char *after) {
    core_buf_truncate(&work->words, 0);
    core_buf_put_str(&work->words, core_str_from_cstr(before));
    blockpage_clean(&work->words, words, BLOCKPAGE_WORDS_BYTES);
    core_buf_put_str(&work->words, core_str_from_cstr(after));
    frame_put_string(&work->data, core_buf_str(&work->words));
}

static core_str_t data_title(const blockpage_work *work) {
    return (core_str_t){.ptr = work->piece.title, .len = work->piece.title_bytes};
}

static void blockpage_data_count(blockpage_work *work) {
    core_buf_t *out = &work->data;
    uint64_t count = 0;
    bool cut = false;
    if (work->block->source_count > 0 && frame_state(&work->block->sources[0]) == SCREENFRAME_ROWS) {
        count = json_len(work->block->sources[0].rows);
        if (count > 0) count += work->block->sources[0].before;
        cut = work->block->sources[0].cut;
    }
    frame_put(out, ",'_count':'", work->key);
    if (count > 0) core_buf_put_u64(out, count);
    if (count > 0 && cut) core_buf_put_char(out, '+');
    core_buf_put_char(out, '"');
}

static void data_title_part(blockpage_work *work, bool leads) {
    const blockpage_block *block = work->block;
    if (block->self_titled && !work->denied) return;
    frame_put(&work->data, ",'_title':", work->key);
    data_said(work, "### ", data_title(work), work->denied ? "" : blockpage_mark_tail(block->mark));
    if (block->counts && !work->denied && !leads) blockpage_data_count(work);
}

static void data_around(blockpage_work *work) {
    const blockpage_block *block = work->block;
    bool leads = !work->denied && blockpage_lead_active(block);
    data_title_part(work, leads);
    if (leads) blockpage_lead_data(work);
    if (!blockpage_says(block->foot) || work->denied) return;
    frame_put(&work->data, ",'_foot':", work->key);
    data_said(work, "", block->foot, "");
}

static void data_rule(blockpage_work *work) {
    bool stands = false;
    if (!blockpage_ruled(work) || !blockpage_rule_waits(work)) return;
    for (uint32_t index = 0; index < work->index; index++) stands = stands || work->build->pieces[index].nothing == 0;
    frame_put(&work->data, stands ? ",'_rule':[{}]" : ",'_rule':[]", work->key);
}

void blockpage_line_data(blockpage_work *work, core_str_t line, bool open) {
    frame_put(&work->data, "{'_line':", work->key);
    frame_put_string(&work->data, line);
    data_rule(work);
    if (open) {
        frame_put(&work->data, ",'_open':", work->key);
        data_said(work, "Open ", data_title(work), "");
    }
    core_buf_put_char(&work->data, '}');
}

void blockpage_block_data(blockpage_work *work) {
    core_buf_t *out = &work->data;
    frame_put(out, "{'_state':[", work->key);
    data_states(work);
    core_buf_put_char(out, ']');
    data_around(work);
    data_rule(work);
    if (work->block->quiet != 0) frame_put(out, work->piece.nothing != 0 ? ",'_seen':[]" : ",'_seen':[{}]", work->key);
    for (uint32_t index = 0; !work->denied && index < work->block->source_count; index++) data_source(work, index);
    core_buf_put_char(out, '}');
}
