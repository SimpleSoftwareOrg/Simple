#include "lib/view/blockpage/src/blockpage_internal.h"
#include "lib/view/pageaddress/pageaddress.h"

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

static bool data_goes_on(const blockpage_work *work, uint32_t source, core_str_t last) {
    core_str_t name = work->block->doc->sources[source].name;
    bool end = (work->block->ends_here >> source & 1) != 0 && json_len(work->block->sources[source].rows) <= work->feed.rows[source];
    bool named = data_first(work, source) || name.len <= BLOCKPAGE_SOURCE_BYTES;
    return work->build->page.next_answered && pageaddress_row_id_fits(last) && !end && named;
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
    if (rows->before == 0) {
        frame_put(&work->data, ",'first':[]}]", work->key);
        return;
    }
    data_press(work, source, "first");
    frame_put(&work->data, "}]}]", work->key);
}

static void data_next_words(core_buf_t *out, uint64_t count, bool known) {
    core_buf_put_str(out, core_str_from_cstr(!known || count > SCREENDOC_ROWS_MAX ? "Show the next 40" : "Show "));
    if (!known || count > SCREENDOC_ROWS_MAX) return;
    core_buf_put_u64(out, count);
    core_buf_put_str(out, core_str_from_cstr(" more"));
}

static void data_more_words(blockpage_work *work, uint32_t source, bool next) {
    const screenframe_source *rows = &work->block->sources[source];
    uint64_t count = json_len(rows->rows) - work->feed.rows[source] + (uint64_t)rows->rest;
    bool known = !rows->cut || rows->rest > 0;
    core_buf_truncate(&work->words, 0);
    if (next) {
        data_next_words(&work->words, count, known);
        return;
    }
    if (known) core_buf_put_u64(&work->words, count);
    core_buf_put_str(&work->words, core_str_from_cstr(known ? " more " : "There are more "));
    core_buf_put_str(&work->words, known && count == 1 ? rows->one : rows->many);
    core_buf_put_str(&work->words, core_str_from_cstr(". Ask Claude for the whole list."));
}

static void data_put_field(core_buf_t *out, const char *key, core_str_t value) {
    frame_put(out, key, (core_str_t){0});
    frame_put_string(out, value);
}

static void data_rest(blockpage_work *work, uint32_t source, core_str_t last) {
    bool next = data_goes_on(work, source, last);
    data_more_words(work, source, next);
    data_words(work, source, "more");
    if (!next) {
        data_put_field(&work->data, ",'note':[{'words':", core_buf_str(&work->words));
        frame_put(&work->data, "}],'next':[]}]", work->key);
        return;
    }
    frame_put(&work->data, ",'note':[]", work->key);
    data_press(work, source, "next");
    data_put_field(&work->data, ",'after':", last);
    data_put_field(&work->data, ",'words':", core_buf_str(&work->words));
    frame_put(&work->data, "}]}]", work->key);
}

static core_str_t data_last(blockpage_work *work, const json_value_t *row) {
    int64_t number = 0;
    core_str_t name = frame_key(row, "id");
    if (name.len > 0 || !json_get_i64(json_obj_get(row, core_str_from_cstr("id")), &number)) return name;
    core_buf_truncate(&work->text, 0);
    (void)json_write(&work->text, json_obj_get(row, core_str_from_cstr("id")));
    return core_buf_str(&work->text);
}

static void data_more(blockpage_work *work, uint32_t source) {
    const screenframe_source *rows = &work->block->sources[source];
    uint32_t shown = work->feed.rows[source];
    if (shown == 0 || (!rows->cut && json_len(rows->rows) <= shown)) frame_put(&work->data, ",'more':[]", work->key);
    else data_rest(work, source, data_last(work, json_at(rows->rows, shown - 1)));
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
    data_put_field(&work->data, "{'text':", rows->calm);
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

static void blockpage_data_count(blockpage_work *work) {
    core_buf_t *out = &work->data;
    uint64_t count = 0;
    bool cut = false;
    if (work->block->source_count > 0 && frame_state(&work->block->sources[0]) == SCREENFRAME_ROWS) {
        count = json_len(work->block->sources[0].rows);
        cut = work->block->sources[0].cut;
    }
    frame_put(out, ",'_count':'", work->key);
    if (count > 0) core_buf_put_u64(out, count);
    if (count > 0 && cut) core_buf_put_char(out, '+');
    core_buf_put_char(out, '"');
}

static void data_around(blockpage_work *work) {
    const blockpage_block *block = work->block;
    core_buf_t *out = &work->data;
    if (!block->self_titled || work->denied) {
        frame_put(out, ",'_title':", work->key);
        data_said(work, "### ", data_title(work), block->fresh && !work->denied ? " \u00b7 New" : "");
        if (block->counts && !work->denied) blockpage_data_count(work);
    }
    if (!blockpage_says(block->foot) || work->denied) return;
    frame_put(out, ",'_foot':", work->key);
    data_said(work, "", block->foot, "");
}

static void data_rule(blockpage_work *work) {
    bool stands = false;
    if (!blockpage_rule_waits(work)) return;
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
