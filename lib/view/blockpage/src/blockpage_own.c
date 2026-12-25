#include "lib/view/blockpage/src/blockpage_internal.h"

static const char own_shared[] =
    ",{'id':'_state','component':'Text','juiVerbatim':true,'text':{'@path':'text'}}"
    ",{'id':'_more','component':'Column','align':'start','children':['_more__t','_more__n']}"
    ",{'id':'_more__t','component':'Text','variant':'caption','juiVerbatim':true,'text':{'@path':'words'}}"
    ",{'id':'_more__n','component':'Column','children':{'path':'next','componentId':'_next'}}"
    ",{'id':'_next','component':'Button','child':'_next__t','action':{'event':{'name':'_next','context':"
    "{'block':{'@path':'block'},'source':{'@path':'source'},'after':{'@path':'after'}}}}},{'id':'_next__t','component':'Text','text':'Show the next ones'}"
    ",{'id':'_place','component':'Column','align':'start','children':['_more__t','_place__n']}"
    ",{'id':'_place__n','component':'Column','children':{'path':'first','componentId':'_first'}}"
    ",{'id':'_first','component':'Button','child':'_first__t','action':{'event':{'name':'_first','context':"
    "{'block':{'@path':'block'},'source':{'@path':'source'}}}}},{'id':'_first__t','component':'Text','text':'Back to the first'}";

static const char own_foot[] =
    ",{'id':'_who','component':'Text','variant':'caption','juiVerbatim':true,'text':{'@path':'/_/who'}}"
    ",{'id':'_left','component':'Column','children':[]},{'id':'_right','component':'Column','children':[]}";

static bool own_quiet(const blockpage *build) {
    for (uint32_t index = 0; index < build->count; index++) {
        if (build->pieces[index].quiet) return true;
    }
    return false;
}

static void own_root(blockpage_work *work) {
    const blockpage *build = work->build;
    core_buf_t *out = &work->parts;
    core_str_t none = {0};
    bool menu = blockpage_has_menu(build);
    if (menu && build->page.wide >= BLOCKPAGE_NARROW_BELOW) {
        frame_put(out, ",{'id':'root','component':'Row','align':'stretch','children':['_side','_middle']}", none);
    } else {
        frame_put(out, ",{'id':'root','component':'Column','children':['_middle'", none);
        if (menu) frame_put(out, ",'_menu'", none);
        if (build->has_body && build->body_foot) frame_put(out, ",'c_foot'", none);
        frame_put(out, "]}", none);
    }
    frame_put(out, ",{'id':'_middle','component':'Row','weight':1,'children':['_left','_scroll','_right']}", none);
}

static void own_scroll(blockpage_work *work) {
    const blockpage *build = work->build;
    core_buf_t *out = &work->parts;
    core_str_t none = {0};
    frame_put(out, ",{'id':'_scroll','component':'List','weight':1,'children':['_head','_notes'", none);
    for (uint32_t index = 0; !build->has_body && index < build->count; index++) {
        frame_put(out, ",'_~'", (core_str_t){.ptr = build->pieces[index].key, .len = build->pieces[index].key_bytes});
    }
    if (build->has_body) frame_put(out, ",'c_body'", none);
    if (own_quiet(build)) frame_put(out, ",'_quiet'", none);
    frame_put(out, ",'_who','_answers']}", none);
}

static void own_parts(blockpage_work *work) {
    core_str_t none = {0};
    own_root(work);
    own_scroll(work);
    blockpage_head_parts(work);
    blockpage_notes_parts(work);
    if (!work->build->has_body) frame_put(&work->parts, own_shared, none);
    if (own_quiet(work->build)) {
        frame_put(&work->parts, ",{'id':'_quiet','component':'Column','children':{'path':'/_/quiet','componentId':'_state'}}", none);
    }
    if (blockpage_has_menu(work->build)) blockpage_menu_parts(work);
    frame_put(&work->parts, own_foot, none);
    frame_answers(&work->parts);
}

static void own_nothing(blockpage_work *work) {
    const blockpage *build = work->build;
    core_buf_truncate(&work->words, 0);
    for (uint32_t index = 0; index < build->count; index++) {
        const blockpage_piece *piece = &build->pieces[index];
        if (!piece->nothing) continue;
        core_buf_put_str(&work->words, core_str_from_cstr(core_buf_len(&work->words) == 0 ? "Nothing now: " : ", "));
        core_buf_put_str(&work->words, (core_str_t){.ptr = piece->title, .len = piece->title_bytes});
    }
    frame_put(&work->data, ",'quiet':[", (core_str_t){0});
    if (core_buf_len(&work->words) > 0) {
        core_buf_put_char(&work->words, '.');
        frame_put(&work->data, "{'text':", (core_str_t){0});
        frame_put_string(&work->data, core_buf_str(&work->words));
        core_buf_put_char(&work->data, '}');
        work->extra++;
    }
    core_buf_put_char(&work->data, ']');
}

static core_str_t own_from(const blockpage_work *work, size_t from) {
    core_str_t all = core_buf_str(&work->data);
    return (core_str_t){.ptr = all.ptr + from, .len = all.len - from};
}

static void own_data(blockpage_work *work) {
    core_buf_t *out = &work->data;
    core_str_t none = {0};
    frame_put(out, "{'_':", none);
    size_t from = core_buf_len(out);
    core_buf_put_char(out, '{');
    blockpage_head_words(work);
    blockpage_menu_words(work);
    blockpage_notes_words(work);
    own_nothing(work);
    core_buf_put_char(out, '}');
    work->top = own_from(work, from);
    frame_put(out, ",'nav':", none);
    from = core_buf_len(out);
    frame_put(out, "{'route':", none);
    frame_put_string(out, work->build->page.route);
    core_buf_put_char(out, '}');
    work->route = own_from(work, from);
    frame_put(out, ",'~':[]}", core_str_from_cstr(screendoc_answers));
}

bool blockpage_own(blockpage_work *work) {
    blockpage *build = work->build;
    own_parts(work);
    own_data(work);
    if (!blockpage_good(work) || !blockpage_weigh_parts(work) || !blockpage_weigh_data(work, 0)) return false;
    work->piece.all.cost[BLOCKPAGE_DRAWN] = work->piece.all.cost[BLOCKPAGE_COMPONENTS] + work->extra;
    build->own.all = work->piece.all;
    return true;
}
