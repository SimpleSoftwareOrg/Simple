#include "lib/view/blockpage/rest/blockpage_rest.h"

#include "lib/fmt/jdom/jdom.h"
#include "lib/view/pageaddress/pageaddress.h"
#include "lib/view/screendoc/screendoc.h"
#include "lib/view/screenframe/screenframe_put.h"

static const char blockpage_rest_shared[] =
    ",{'id':'_more','component':'Column','align':'start','children':['_more__n','_more__s']}"
    ",{'id':'_more__t','component':'Text','variant':'caption','juiVerbatim':true,'text':{'@path':'words'}}"
    ",{'id':'_more__s','component':'Column','children':{'path':'note','componentId':'_more__t'}}"
    ",{'id':'_more__n','component':'Column','juiRows':true,'children':{'path':'next','componentId':'_next'}}"
    ",{'id':'_next','component':'Button','variant':'borderless','child':'_next__t','action':{'event':{'name':'_next','context':"
    "{'list':{'@path':'list'},'after':{'@path':'after'}}}}}"
    ",{'id':'_next__t','component':'Text','juiTone':'accent','juiVerbatim':true,'text':{'@path':'words'}}";

void blockpage_rest_parts(core_buf_t *out) {
    frame_put(out, blockpage_rest_shared, (core_str_t){0});
}

uint64_t blockpage_rest_batch(const json_value_t *source_value, uint32_t asked) {
    int64_t wanted = SCREENDOC_ROWS_MAX;
    if (source_value != NULL && !json_get_i64(json_obj_get(source_value, core_str_from_cstr("rows")), &wanted)) wanted = SCREENDOC_ROWS_MAX;
    if (wanted < 1 || wanted > SCREENDOC_ROWS_MAX) wanted = SCREENDOC_ROWS_MAX;
    return asked > 0 && asked < (uint64_t)wanted ? asked : (uint64_t)wanted;
}

void blockpage_rest_button_words(core_buf_t *out, uint64_t left, uint64_t batch, bool known) {
    if (!known) {
        core_buf_put_str(out, core_str_from_cstr("Show the next ones"));
        return;
    }
    if (left == 0) return;
    uint64_t step = batch == 0 || batch > SCREENDOC_ROWS_MAX ? SCREENDOC_ROWS_MAX : batch;
    if (left <= step) {
        core_buf_put_str(out, core_str_from_cstr("Show "));
        core_buf_put_u64(out, left);
        core_buf_put_str(out, core_str_from_cstr(" more"));
        return;
    }
    core_buf_put_str(out, core_str_from_cstr("Show the next "));
    core_buf_put_u64(out, step);
    core_buf_put_str(out, core_str_from_cstr(" of "));
    core_buf_put_u64(out, left);
}

void blockpage_rest_sentence(core_buf_t *out, const screenframe_source *rows, uint64_t left, bool known) {
    if (known) core_buf_put_u64(out, left);
    core_buf_put_str(out, core_str_from_cstr(known ? " more " : "There are more "));
    core_buf_put_str(out, known && left == 1 ? rows->one : rows->many);
    core_buf_put_str(out, core_str_from_cstr(". Ask an owner of the club."));
}

static void blockpage_rest_put_field(core_buf_t *out, const char *key, core_str_t value) {
    frame_put(out, key, (core_str_t){0});
    frame_put_string(out, value);
}

static bool blockpage_rest_goes_on(const blockpage_rest_ask *ask, core_str_t last) {
    bool end = ask->ends_here && json_len(ask->rows->rows) <= ask->shown;
    bool named = ask->first || ask->source.len <= BLOCKPAGE_REST_SOURCE_BYTES;
    return ask->next_answered && pageaddress_row_id_fits(last) && !end && named;
}

static core_str_t blockpage_rest_last(core_buf_t *text, const json_value_t *row) {
    int64_t number = 0;
    core_str_t name = frame_key(row, "id");
    if (name.len > 0 || !json_get_i64(json_obj_get(row, core_str_from_cstr("id")), &number)) return name;
    core_buf_truncate(text, 0);
    return json_write(text, json_obj_get(row, core_str_from_cstr("id"))) ? core_buf_str(text) : name;
}

static uint64_t blockpage_rest_left(const screenframe_source *rows, uint32_t shown) {
    size_t total = json_len(rows->rows);
    uint64_t extra = total > shown ? (uint64_t)(total - shown) : 0;
    return extra <= UINT64_MAX - (uint64_t)rows->rest ? extra + (uint64_t)rows->rest : UINT64_MAX;
}

static void blockpage_rest_head(const blockpage_rest_ask *ask, blockpage_rest_out *out) {
    frame_put(out->data, ",'more':[{'id':'~", ask->key);
    frame_put(out->data, ".~", ask->source);
    blockpage_rest_put_field(out->data, "','words':", core_buf_str(out->words));
}

static void blockpage_rest_emit(const blockpage_rest_ask *ask, blockpage_rest_out *out, core_str_t last) {
    uint64_t left = blockpage_rest_left(ask->rows, ask->shown);
    uint64_t batch = blockpage_rest_batch(ask->source_value, ask->rows->batch);
    bool known = !ask->rows->cut || ask->rows->rest > 0;
    bool next = blockpage_rest_goes_on(ask, last);
    core_buf_truncate(out->words, 0);
    if (next && ask->rows->more.len > 0) core_buf_put_str(out->words, ask->rows->more);
    else if (next) blockpage_rest_button_words(out->words, left, batch, known);
    else blockpage_rest_sentence(out->words, ask->rows, left, known);
    blockpage_rest_head(ask, out);
    if (!next) {
        blockpage_rest_put_field(out->data, ",'note':[{'words':", core_buf_str(out->words));
        frame_put(out->data, "}],'next':[]}]", (core_str_t){0});
        return;
    }
    frame_put(out->data, ",'note':[],'next':[{'id':'press','list':'~'", ask->list);
    blockpage_rest_put_field(out->data, ",'after':", last);
    blockpage_rest_put_field(out->data, ",'words':", core_buf_str(out->words));
    frame_put(out->data, "}]}]", (core_str_t){0});
}

static bool blockpage_rest_says_nothing(const blockpage_rest_ask *ask, core_str_t last) {
    return ask->rows->many.len == 0 && !blockpage_rest_goes_on(ask, last);
}

uint64_t blockpage_rest_write(const blockpage_rest_ask *ask, blockpage_rest_out *out) {
    const screenframe_source *rows = ask->rows;
    if (ask->shown == 0 || (!rows->cut && json_len(rows->rows) <= ask->shown)) {
        frame_put(out->data, ",'more':[]", (core_str_t){0});
        return 0;
    }
    const json_value_t *last_row = ask->shown <= json_len(rows->rows) ? json_at(rows->rows, ask->shown - 1) : NULL;
    core_str_t last = last_row != NULL ? blockpage_rest_last(out->text, last_row) : (core_str_t){0};
    if (blockpage_rest_says_nothing(ask, last)) {
        frame_put(out->data, ",'more':[]", (core_str_t){0});
        return 0;
    }
    blockpage_rest_emit(ask, out, last);
    return BLOCKPAGE_REST_DRAWN;
}
