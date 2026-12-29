#include "lib/view/screenframe/src/screenframe_work.h"

static const char parts_answers[] =
    ",{'id':'_answers','component':'Column','children':{'path':'/~','componentId':'_answer'}},{'id':'_answer','component':'Card','child':'_answer_b'}"
    ",{'id':'_answer_b','component':'Column','align':'start','children':['_answer_h','_answer_t','_answer_s']}"
    ",{'id':'_answer_h','component':'Text','juiVerbatim':true,'text':{'@path':'head'}}"
    ",{'id':'_answer_t','component':'Text','juiVerbatim':true,'text':{'@path':'text'}}"
    ",{'id':'_answer_s','component':'Column','children':{'path':'signin','componentId':'_signin'}}"
    ",{'id':'_signin','component':'Button','child':'_signin_t','action':{'event':{'name':'_signin','context':{}}}}"
    ",{'id':'_signin_t','component':'Text','text':'Sign in again'}";

static const char parts_foot[] =
    ",{'id':'_who','component':'Column','align':'start','children':['_who_t']}"
    ",{'id':'_who_t','component':'Text','variant':'caption','juiVerbatim':true,'text':{'@path':'/_/who'}}";

void frame_answers(core_buf_t *out) {
    frame_put(out, parts_answers, core_str_from_cstr(screendoc_answers));
}

static void parts_tail(frame_work *work, const json_value_t *part, const char *skipped) {
    for (size_t index = 0; index < json_len(part); index++) {
        core_str_t key = json_key_at(part, index);
        if (core_str_eq(key, core_str_from_cstr("id")) || core_str_eq(key, core_str_from_cstr(skipped))) continue;
        core_buf_put_char(work->out, ',');
        frame_put_string(work->out, key);
        core_buf_put_char(work->out, ':');
        frame_put_value(work->out, json_at(part, index));
    }
    core_buf_put_char(work->out, '}');
}

static void parts_one(frame_work *work, const screendoc_part *part) {
    uint32_t source = frame_list_of(work->page->doc, part->value);
    bool list = source < work->page->source_count && (frame_list_more(work, source) || frame_list_head(work, source));
    bool root = core_str_eq(part->name, core_str_from_cstr("root"));
    if (list) {
        frame_list_part(work, part, source);
        frame_put(work->out, ",{'id':'~__rows'", part->name);
        parts_tail(work, part->value, "weight");
        return;
    }
    frame_put(work->out, root ? ",{'id':'_page'" : ",{'id':'~'", part->name);
    parts_tail(work, part->value, "id");
}

static void parts_tab_id(core_buf_t *out, uint32_t index) {
    frame_put(out, "'_go__", (core_str_t){0});
    core_buf_put_u64(out, index);
    core_buf_put_char(out, '"');
}

static void parts_tab(core_buf_t *out, const screenframe_tab *tab, uint32_t index) {
    core_str_t none = {0};
    frame_put(out, ",{'id':", none);
    parts_tab_id(out, index);
    frame_put(out, ",'component':'NavItem','@catalogId':'io.github.simplesoftwareorg.jui.nav.v1','route':", none);
    frame_put_string(out, tab->screen);
    frame_put(out, ",'label':", none);
    frame_put_string(out, tab->title);
    frame_put(out, ",'icon':", none);
    frame_put_string(out, tab->icon);
    frame_put(out, ",'action':{'event':{'name':'_open','context':{'screen':", none);
    frame_put_string(out, tab->screen);
    frame_put(out, "}}}}", none);
}

static void parts_bar(frame_work *work) {
    const screenframe_page *page = work->page;
    frame_put(work->out, ",{'id':'_bar','component':'NavBar','@catalogId':'io.github.simplesoftwareorg.jui.nav.v1','route':{'@path':'/_/route'},'children':[",
              (core_str_t){0});
    for (uint32_t index = 0; index < page->tab_count; index++) {
        if (index > 0) core_buf_put_char(work->out, ',');
        parts_tab_id(work->out, index);
    }
    frame_put(work->out, "]}", (core_str_t){0});
    for (uint32_t index = 0; index < page->tab_count; index++) parts_tab(work->out, &page->tabs[index], index);
}

static void parts_nothing(frame_work *work) {
    core_str_t none = {0};
    frame_begin_words(work, "There is nothing more here for you now.", none);
    if (work->page->advice.len > 0) core_buf_put_char(&work->words, ' ');
    core_buf_put_str(&work->words, work->page->advice);
    frame_put(work->out, ",{'id':'_nothing','component':'Text','juiVerbatim':true,'text':", none);
    frame_put_string(work->out, core_buf_str(&work->words));
    core_buf_put_char(work->out, '}');
}

static void parts_top(frame_work *work, bool bar, bool drawn) {
    core_str_t none = {0};
    frame_put(work->out, bar ? "{'id':'root','component':'Column','children':['_scroll','_bar']}"
                             : "{'id':'root','component':'Column','children':['_scroll']}", none);
    frame_put(work->out, ",{'id':'_scroll','component':'List','weight':1,'children':[", none);
    if (work->page->title.len > 0) frame_put(work->out, "'_head',", none);
    frame_notes_ids(work);
    if (drawn) frame_put(work->out, "'_page',", none);
    if (frame_nothing(work->page)) frame_put(work->out, "'_nothing',", none);
    if (work->page->link_count > 0) frame_put(work->out, "'_links',", none);
    frame_put(work->out, "'_who','_answers']}", none);
}

void frame_parts(frame_work *work) {
    const screenframe_page *page = work->page;
    core_str_t none = {0};
    bool bar = page->tab_count > 1;
    bool drawn = !frame_all_denied(page);
    parts_top(work, bar, drawn);
    frame_head_parts(work);
    frame_notes_parts(work);
    for (uint32_t index = 0; drawn && index < page->doc->part_count; index++) parts_one(work, &page->doc->parts[index]);
    if (frame_nothing(page)) parts_nothing(work);
    frame_links_parts(work);
    frame_put(work->out, parts_foot, none);
    frame_answers(work->out);
    if (bar) parts_bar(work);
}
