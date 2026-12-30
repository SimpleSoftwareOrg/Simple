#include "lib/view/blockpage/columns/blockpage_columns.h"
#include "lib/view/blockpage/rest/blockpage_rest.h"
#include "lib/view/blockpage/src/blockpage_internal.h"

_Static_assert(BLOCKPAGE_COLUMNS_BLOCKS == BLOCKPAGE_BLOCKS, "a name for every block of a page");

static const core_str_t own_none = {0};
static const char own_shared[] =
    ",{'id':'_place','component':'Column','align':'start','children':['_more__t','_place__n']}"
    ",{'id':'_place__n','component':'Column','children':{'path':'first','componentId':'_first'}}"
    ",{'id':'_first','component':'Button','child':'_first__t','action':{'event':{'name':'_first','context':"
    "{'list':{'@path':'list'}}}}},{'id':'_first__t','component':'Text','text':'Back to the first'}";

static const char own_foot[] =
    ",{'id':'_state','component':'Text','juiVerbatim':true,'text':{'@path':'text'}}"
    ",{'id':'_quiet','component':'Column','children':{'path':'/_/quiet','componentId':'_state'}}";

static const char own_who[] =
    ",{'id':'_who','component':'Text','variant':'caption','juiTone':'quiet','juiVerbatim':true,'text':{'@path':'/_/who'}}";

static const char own_wide_try[] =
    ",{'id':'root','component':'Column','children':['_try','_try__list','_wide']},{'id':'_wide','component':'Row','weight':1";

static uint32_t own_spare(const blockpage *build, uint32_t most) {
    uint32_t room = build->page.wide;
    if (build->has_body) return 0;
    if (blockpage_has_side(build)) room -= BLOCKPAGE_SIDE;
    return room > most ? (room - most) / BLOCKPAGE_ROOM_STEP : 0;
}

static bool own_reaches_the_edges(const blockpage *build, uint32_t most) {
    return !blockpage_has_side(build) && own_spare(build, most) == 0;
}

static void own_root(blockpage_work *work, uint32_t most) {
    const blockpage *build = work->build;
    core_buf_t *out = &work->parts;
    bool edges = own_reaches_the_edges(build, most);
    bool tries = build->page.strip != NULL;
    if (blockpage_has_side(build)) {
        frame_put(out, tries ? own_wide_try : ",{'id':'root','component':'Row'", own_none);
        frame_put(out, ",'align':'stretch','children':['_side','_middle']}", own_none);
    } else {
        frame_put(out, ",{'id':'root','component':'Column','children':[", own_none);
        frame_put(out, edges ? "'_scroll'" : "'_middle'", own_none);
        if (tries) frame_put(out, ",'_try__list','_try'", own_none);
        if (blockpage_has_menu(build)) frame_put(out, ",'_menu'", own_none);
        if (build->has_body && build->body_foot) frame_put(out, ",'c_foot'", own_none);
        frame_put(out, "]}", own_none);
    }
    if (edges) return;
    frame_put(out, ",{'id':'_middle','component':'Row','weight':1,'children':['_scroll','_beside']}", own_none);
}

static blockpage_columns own_columns(const blockpage *build) {
    blockpage_columns columns = {.count = build->has_body ? 0 : build->count, .asked = blockpage_pair_asked(build)};
    for (uint32_t index = 0; index < columns.count; index++) {
        const blockpage_piece *piece = &build->pieces[index];
        columns.keys[index] = (core_str_t){.ptr = piece->key, .len = piece->key_bytes};
        columns.beside |= (piece->beside ? 1U : 0U) << index;
        columns.aside |= (piece->aside ? 1U : 0U) << index;
        columns.empty |= (piece->nothing != 0 ? 1U : 0U) << index;
    }
    return columns;
}

static void own_beside(blockpage_work *work, uint32_t most) {
    uint32_t spare = own_spare(work->build, most);
    if (own_reaches_the_edges(work->build, most)) return;
    frame_put(&work->parts, ",{'id':'_beside','component':'Column','children':[]", own_none);
    if (spare > 0) frame_put(&work->parts, ",'weight':", own_none);
    if (spare > 0) core_buf_put_u64(&work->parts, spare);
    core_buf_put_char(&work->parts, '}');
}

static void own_scroll(blockpage_work *work, const blockpage_columns *columns, uint32_t most) {
    const blockpage *build = work->build;
    core_buf_t *out = &work->parts;
    frame_put(out, ",{'id':'_scroll','component':'List','weight':", own_none);
    core_buf_put_u64(out, own_spare(build, most) > 0 ? most / BLOCKPAGE_ROOM_STEP : 1);
    frame_put(out, ",'children':['_head','_notes'", own_none);
    if (blockpage_lists_pages(build)) frame_put(out, ",'_pages'", own_none);
    blockpage_columns_names(out, columns);
    if (build->has_body) frame_put(out, ",'c_body'", own_none);
    if (blockpage_has_ways(build)) frame_put(out, ",'_ways'", own_none);
    frame_put(out, blockpage_names_who(build) && !blockpage_has_side(build) ? ",'_quiet','_who','_answers']}" : ",'_quiet','_answers']}", own_none);
}

static void own_tail_parts(blockpage_work *work) {
    if (blockpage_has_ways(work->build)) blockpage_ways_parts(work);
    if (blockpage_has_menu(work->build)) blockpage_menu_parts(work);
    if (blockpage_lists_pages(work->build)) blockpage_pages_parts(work);
    if (work->build->page.strip != NULL) blockpage_strip_parts(&work->parts, work->build->page.strip, work->build->page.wide);
    frame_put(&work->parts, own_foot, own_none);
    if (blockpage_names_who(work->build)) frame_put(&work->parts, own_who, own_none);
    frame_answers(&work->parts);
}

static void own_parts(blockpage_work *work) {
    blockpage_columns columns = own_columns(work->build);
    uint32_t most = blockpage_room_one(&work->build->page);
    if (blockpage_columns_two(&columns)) most = blockpage_columns_thirds(&columns) ? BLOCKPAGE_ROOM_THIRDS : BLOCKPAGE_ROOM_PAIR;
    own_root(work, most);
    own_scroll(work, &columns, most);
    blockpage_columns_parts(&work->parts, &columns);
    own_beside(work, most);
    blockpage_head_parts(work);
    blockpage_notes_parts(work);
    if (!work->build->has_body) {
        blockpage_rest_parts(&work->parts);
        frame_put(&work->parts, own_shared, own_none);
    }
    own_tail_parts(work);
}

static void own_sentence(blockpage_work *work) {
    if (core_buf_len(&work->words) == 0) return;
    blockpage_next(&work->data);
    frame_put(&work->data, "{'text':", own_none);
    frame_put_string(&work->data, core_buf_str(&work->words));
    core_buf_put_char(&work->data, '}');
    core_buf_truncate(&work->words, 0);
    work->extra++;
}

static void own_nothing(blockpage_work *work) {
    for (uint32_t index = 0; index < work->build->count; index++) {
        const blockpage_piece *piece = &work->build->pieces[index];
        if (piece->nothing != BLOCKPAGE_QUIET_NAMED) continue;
        core_buf_put_str(&work->words, core_str_from_cstr(core_buf_len(&work->words) == 0 ? "Nothing now: " : ", "));
        core_buf_put_str(&work->words, (core_str_t){.ptr = piece->title, .len = piece->title_bytes});
    }
    if (core_buf_len(&work->words) > 0) core_buf_put_char(&work->words, '.');
    own_sentence(work);
}

static void own_said(blockpage_work *work) {
    const blockpage *build = work->build;
    if (build->said != NULL) {
        core_buf_put_str(&work->words, core_str_from_cstr(build->said));
    } else if (build->count == 0 && !blockpage_lists_pages(build)) {
        core_str_t nothing = core_str_from_cstr("There is nothing on this page yet.");
        blockpage_clean(&work->words, blockpage_says(build->page.empty) ? build->page.empty : nothing, BLOCKPAGE_WORDS_BYTES);
    }
}

static void own_lost(blockpage_work *work, uint64_t count, const char *name) {
    if (count == 0) return;
    core_buf_put_str(&work->words, core_str_from_cstr(core_buf_len(&work->words) == 0
                                                          ? "This page is too full to show everything. Left out: "
                                                          : ", "));
    core_buf_put_str(&work->words, core_str_from_cstr(name));
}

static void own_quiet(blockpage_work *work) {
    frame_put(&work->data, ",'quiet':[", own_none);
    core_buf_truncate(&work->words, 0);
    own_nothing(work);
    own_said(work);
    own_sentence(work);
    own_lost(work, work->entries_lost, "entries of the menu");
    own_lost(work, work->notes_lost, "notes");
    own_lost(work, work->buttons_lost, "buttons");
    own_lost(work, work->build->ways_lost, "ways to other pages");
    if (core_buf_len(&work->words) > 0) core_buf_put_char(&work->words, '.');
    own_sentence(work);
    core_buf_put_char(&work->data, ']');
}

static core_str_t own_facts(blockpage_work *work) {
    const blockpage_page *page = &work->build->page;
    core_buf_t *out = &work->data;
    if (page->today.len == 0) return own_none;
    frame_put(out, ",'page':", own_none);
    size_t from = core_buf_len(out);
    frame_put(out, "{'today':", own_none);
    frame_put_string(out, page->today);
    frame_put(out, ",'now':", own_none);
    frame_put_string(out, page->now);
    core_buf_put_char(out, '}');
    return (core_str_t){.ptr = core_buf_str(out).ptr + from, .len = core_buf_len(out) - from};
}

static void own_strip_data(blockpage_work *work) {
    const blockpage_strip *strip = work->build->page.strip;
    if (strip == NULL) return;
    blockpage_strip_rows(&work->data, strip);
    work->extra += strip->line_count;
}

static core_str_t own_since(const core_buf_t *out, size_t from) {
    return (core_str_t){.ptr = core_buf_str(out).ptr + from, .len = core_buf_len(out) - from};
}

static void own_route(blockpage_work *work) {
    core_buf_t *out = &work->data;
    frame_put(out, ",'nav':", own_none);
    size_t from = core_buf_len(out);
    frame_put(out, "{'route':", own_none);
    frame_put_string(out, blockpage_menu_lit(work->build));
    core_buf_put_char(out, '}');
    work->route = own_since(out, from);
}

static void own_data(blockpage_work *work) {
    core_buf_t *out = &work->data;
    frame_put(out, "{'_':", own_none);
    size_t from = core_buf_len(out);
    core_buf_put_char(out, '{');
    blockpage_head_words(work);
    blockpage_menu_words(work);
    blockpage_notes_words(work);
    own_quiet(work);
    own_strip_data(work);
    core_buf_put_char(out, '}');
    work->top = own_since(out, from);
    work->facts = own_facts(work);
    own_route(work);
    if (work->build->page.strip != NULL) frame_put(out, ",'try':{'open':false,'all':true}", own_none);
    frame_put(out, ",'~':[]}", core_str_from_cstr(screendoc_answers));
}

static bool blockpage_own_attempt(blockpage_work *work) {
    blockpage *build = work->build;
    work->entries_lost = 0;
    work->notes_lost = 0;
    work->buttons_lost = 0;
    own_parts(work);
    own_data(work);
    if (!blockpage_good(work) || !blockpage_weigh_parts(work) || !blockpage_weigh_data(work, 0)) return false;
    work->piece.all.cost[BLOCKPAGE_DRAWN] = work->piece.all.cost[BLOCKPAGE_COMPONENTS] + work->extra;
    build->own.all = work->piece.all;
    return true;
}

static bool blockpage_own_within(const blockpage *build) {
    blockpage_cost sum;
    blockpage_sum(build, &sum);
    return blockpage_within(&sum);
}

bool blockpage_own(blockpage_work *work) {
    blockpage *build = work->build;
    bool built = blockpage_own_attempt(work);
    if (built && blockpage_own_within(build)) return true;
    if (!blockpage_lists_pages(build) || build->pages_plain) return built;
    build->pages_plain = true;
    blockpage_work_again(work);
    return blockpage_own_attempt(work);
}
