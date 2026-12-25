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

static void data_press(blockpage_work *work, uint32_t source, const char *list) {
    core_buf_t *out = &work->data;
    frame_put(out, ",'~':[{'id':'press','block':'", core_str_from_cstr(list));
    core_buf_put_str(out, work->key);
    frame_put(out, "','source':'~'", work->block->doc->sources[source].name);
}

static void data_head(blockpage_work *work, uint32_t source) {
    const screenframe_source *rows = &work->block->sources[source];
    if (work->feed.rows[source] == 0 || (rows->before == 0 && !rows->gone)) {
        frame_put(&work->data, ",'head':[]", work->key);
        return;
    }
    core_buf_truncate(&work->words, 0);
    frame_place_words(&work->words, rows, work->feed.rows[source]);
    data_words(work, source, "head");
    if (rows->before > 0) {
        data_press(work, source, "first");
        frame_put(&work->data, "}]}]", work->key);
    } else {
        frame_put(&work->data, ",'first':[]}]", work->key);
    }
}

static void data_rest(blockpage_work *work, uint32_t source, core_str_t last) {
    bool next = work->build->page.next_answered && last.len > 0 && (work->block->ends_here >> source & 1) == 0;
    core_buf_truncate(&work->words, 0);
    frame_more_words(&work->words, &work->block->sources[source], work->feed.rows[source], next);
    data_words(work, source, "more");
    if (!next) {
        frame_put(&work->data, ",'next':[]}]", work->key);
        return;
    }
    data_press(work, source, "next");
    frame_put(&work->data, ",'after':", work->key);
    frame_put_string(&work->data, last);
    frame_put(&work->data, "}]}]", work->key);
}

static void data_more(blockpage_work *work, uint32_t source) {
    const screenframe_source *rows = &work->block->sources[source];
    uint32_t shown = work->feed.rows[source];
    if (shown == 0 || (!rows->cut && json_len(rows->rows) <= shown)) {
        frame_put(&work->data, ",'more':[]", work->key);
    } else {
        data_rest(work, source, frame_key(json_at(rows->rows, shown - 1), "id"));
    }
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
    frame_put(&work->data, "],'none':[", work->key);
    if (frame_state(rows) != SCREENFRAME_NONE) return;
    frame_put(&work->data, "{'text':", work->key);
    frame_put_string(&work->data, rows->calm);
    core_buf_put_char(&work->data, '}');
}

static void data_source(blockpage_work *work, uint32_t source) {
    const screenframe_source *rows = &work->block->sources[source];
    screenframe_state state = frame_state(rows);
    core_buf_t *out = &work->data;
    frame_put(out, ",'~':{'rows':[", work->block->doc->sources[source].name);
    size_t from = 0;
    for (uint32_t row = 0; row < work->feed.rows[source]; row++) {
        const json_value_t *one = json_at(rows->rows, row);
        if (row == BLOCKPAGE_ROWS_LEAST) from = core_buf_len(out);
        if (row > 0) core_buf_put_char(out, ',');
        frame_row(out, one, data_pictures(work, one));
    }
    work->rows_text[source] = from == 0 ? 0 : core_buf_len(out) - from;
    data_calm(work, rows);
    frame_put(out, state == SCREENFRAME_ROWS || state == SCREENFRAME_NONE ? "],'may':[{}]" : "],'may':[]", work->key);
    data_head(work, source);
    data_more(work, source);
    core_buf_put_char(out, '}');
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

static void data_around(blockpage_work *work) {
    const blockpage_block *block = work->block;
    core_buf_t *out = &work->data;
    if (!block->self_titled || work->denied) {
        frame_put(out, ",'_title':", work->key);
        data_said(work, "### ", data_title(work), block->fresh && !work->denied ? " \u00b7 New" : "");
    }
    if (!blockpage_says(block->foot) || work->denied) return;
    frame_put(out, ",'_foot':", work->key);
    data_said(work, "", block->foot, "");
}

void blockpage_line_data(blockpage_work *work, core_str_t line, bool open) {
    frame_put(&work->data, "{'_line':", work->key);
    frame_put_string(&work->data, line);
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
    if (work->block->quiet) frame_put(out, work->piece.nothing ? ",'_seen':[]" : ",'_seen':[{}]", work->key);
    for (uint32_t index = 0; !work->denied && index < work->block->source_count; index++) data_source(work, index);
    core_buf_put_char(out, '}');
}
