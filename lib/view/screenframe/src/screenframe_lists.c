#include "lib/fmt/jw/jw.h"
#include "lib/view/screenframe/src/screenframe_work.h"

static const json_value_t *lists_rows(const frame_work *work, uint32_t index) {
    return json_obj_get(json_obj_get(work->data, work->page->doc->sources[index].name), core_str_from_cstr("rows"));
}

static core_str_t lists_last(const frame_work *work, uint32_t index) {
    uint32_t shown = work->feed.rows[index];
    return shown == 0 ? (core_str_t){0} : frame_key(json_at(lists_rows(work, index), shown - 1), "id");
}

bool frame_list_more(const frame_work *work, uint32_t index) {
    const screenframe_source *source = &work->page->sources[index];
    return frame_state(source) == SCREENFRAME_ROWS && (source->cut || json_len(source->rows) > work->feed.rows[index]);
}

bool frame_list_next(const frame_work *work, uint32_t index) {
    return frame_list_more(work, index) && lists_last(work, index).len > 0;
}

bool frame_list_head(const frame_work *work, uint32_t index) {
    const screenframe_source *source = &work->page->sources[index];
    return frame_state(source) == SCREENFRAME_ROWS && (source->before > 0 || source->gone);
}

uint32_t frame_list_of(const screendoc *doc, const json_value_t *part) {
    core_str_t path = frame_key(json_obj_get(part, core_str_from_cstr("children")), "path");
    core_str_t name = {0};
    core_str_t list = {0};
    if (path.len == 0 || path.ptr[0] != '/') return doc->source_count;
    core_str_split_once((core_str_t){.ptr = path.ptr + 1, .len = path.len - 1}, core_str_from_cstr("/"), &name, &list);
    uint32_t index = core_str_eq(list, core_str_from_cstr("rows")) ? 0 : doc->source_count;
    while (index < doc->source_count && !core_str_eq(doc->sources[index].name, name)) index++;
    return index;
}

static core_str_t lists_more_words(frame_work *work, uint32_t index) {
    const screenframe_source *source = &work->page->sources[index];
    size_t rest = json_len(source->rows) - work->feed.rows[index];
    core_buf_truncate(&work->words, 0);
    if (!source->cut) core_buf_put_u64(&work->words, rest);
    core_buf_put_str(&work->words, core_str_from_cstr(source->cut ? "More " : " more "));
    core_buf_put_str(&work->words, !source->cut && rest == 1 ? source->one : source->many);
    core_buf_put_str(&work->words, core_str_from_cstr(frame_list_next(work, index) ? "." : ". Ask Claude for the whole list."));
    return core_buf_str(&work->words);
}

static core_str_t lists_head_words(frame_work *work, uint32_t index) {
    const screenframe_source *source = &work->page->sources[index];
    core_buf_truncate(&work->words, 0);
    if (source->gone) core_buf_put_str(&work->words, core_str_from_cstr("This list has changed, so it starts at the first one again. "));
    core_buf_put_str(&work->words, core_str_from_cstr("You see "));
    core_buf_put_u64(&work->words, (uint64_t)source->before + 1);
    core_buf_put_str(&work->words, core_str_from_cstr(" to "));
    core_buf_put_u64(&work->words, (uint64_t)source->before + work->feed.rows[index]);
    if (!source->cut) {
        core_buf_put_str(&work->words, core_str_from_cstr(" of "));
        core_buf_put_u64(&work->words, source->before + json_len(source->rows));
    }
    core_buf_put_char(&work->words, '.');
    return core_buf_str(&work->words);
}

void frame_list_words(frame_work *work) {
    for (uint32_t index = 0; index < work->page->source_count; index++) {
        core_str_t name = work->page->doc->sources[index].name;
        if (frame_list_more(work, index)) {
            frame_put(work->out, ",'more_~':", name);
            frame_put_string(work->out, lists_more_words(work, index));
        }
        if (frame_list_next(work, index)) {
            frame_put(work->out, ",'after_~':", name);
            frame_put_string(work->out, lists_last(work, index));
        }
        if (!frame_list_head(work, index)) continue;
        frame_put(work->out, ",'head_~':", name);
        frame_put_string(work->out, lists_head_words(work, index));
    }
}

static void lists_more(frame_work *work, const screendoc_part *part, uint32_t index) {
    core_str_t source = work->page->doc->sources[index].name;
    frame_put(work->out, ",{'id':'_more_~','component':'Card','child':'_more_b_~'}", part->name);
    frame_put(work->out, ",{'id':'_more_b_~','component':'Column','align':'start','children':['_more_t_~'", part->name);
    if (frame_list_next(work, index)) frame_put(work->out, ",'_next_~'", part->name);
    frame_put(work->out, "]},{'id':'_more_t_~','component':'Text','juiVerbatim':true,'text':{'@path':", part->name);
    frame_put(work->out, "'/_/more_~'}}", source);
    if (!frame_list_next(work, index)) return;
    frame_put(work->out, ",{'id':'_next_~','component':'Button','child':'_next_t_~','action':{'event':{'name':'_next','context':{'source':", part->name);
    frame_put(work->out, "'~','after':{'@path':'/_/after_~'}}}}}", source);
    frame_put(work->out, ",{'id':'_next_t_~','component':'Text','text':'Show the next ones'}", part->name);
}

static void lists_head(frame_work *work, const screendoc_part *part, uint32_t index) {
    core_str_t source = work->page->doc->sources[index].name;
    bool first = work->page->sources[index].before > 0;
    frame_put(work->out, ",{'id':'_head_~','component':'Column','align':'start','children':['_head_t_~'", part->name);
    if (first) frame_put(work->out, ",'_first_~'", part->name);
    frame_put(work->out, "]},{'id':'_head_t_~','component':'Text','variant':'caption','juiVerbatim':true,'text':{'@path':", part->name);
    frame_put(work->out, "'/_/head_~'}}", source);
    if (!first) return;
    frame_put(work->out, ",{'id':'_first_~','component':'Button','child':'_first_t_~','action':{'event':{'name':'_first','context':{'source':", part->name);
    frame_put(work->out, "'~'}}}}", source);
    frame_put(work->out, ",{'id':'_first_t_~','component':'Text','text':'Back to the first'}", part->name);
}

void frame_list_part(frame_work *work, const screendoc_part *part, uint32_t index) {
    int64_t weight = 0;
    bool head = frame_list_head(work, index);
    bool more = frame_list_more(work, index);
    bool root = core_str_eq(part->name, core_str_from_cstr("root"));
    frame_put(work->out, root ? ",{'id':'_page','component':'Column'" : ",{'id':'~','component':'Column'", part->name);
    if (json_get_i64(json_obj_get(part->value, core_str_from_cstr("weight")), &weight) && weight > 0) {
        frame_put(work->out, ",'weight':", (core_str_t){0});
        core_buf_put_u64(work->out, (uint64_t)weight);
    }
    frame_put(work->out, ",'children':[", (core_str_t){0});
    if (head) frame_put(work->out, "'_head_~',", part->name);
    frame_put(work->out, "'_rows_~'", part->name);
    if (more) frame_put(work->out, ",'_more_~'", part->name);
    frame_put(work->out, "]}", (core_str_t){0});
    if (head) lists_head(work, part, index);
    if (more) lists_more(work, part, index);
}
