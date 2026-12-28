#include "lib/view/blockpage/src/blockpage_internal.h"

static const char head_again[] =
    ",{'id':'_again_row','component':'Column','juiRows':true,'children':['_again']}"
    ",{'id':'_again','component':'Button','variant':'borderless','child':'_again__t','action':{'event':{'name':'_again','context':{}}}"
    ",'@accessibility':{'label':{'@path':'/_/again'}}}"
    ",{'id':'_again__t','component':'Text','variant':'caption','juiTone':'quiet','juiVerbatim':true,'text':{'@path':'/_/as_of'}}";

static const char head_back[] =
    ",{'id':'_back_row','component':'Column','juiRows':true,'children':['_back']}"
    ",{'id':'_back__in','component':'Row','align':'center','children':['_back__sign','_back__t']}"
    ",{'id':'_back__sign','component':'Icon','name':'arrowBack'},{'id':'_back__t','component':'Text','juiVerbatim':true,'text':";

static bool head_way_kept(blockpage_way *way) {
    if (way->address.len == 0 && way->says.len == 0) return true;
    if (blockpage_address_sound(way->address) && blockpage_says(way->says)) return true;
    *way = (blockpage_way){0};
    return false;
}

void blockpage_ways_keep(blockpage *build) {
    blockpage_page *page = &build->page;
    blockpage_way *const ways[] = {&page->back, &page->earlier, &page->later};
    for (size_t index = 0; index < sizeof ways / sizeof *ways; index++) {
        if (!head_way_kept(ways[index])) build->ways_lost++;
    }
    if (!blockpage_says(page->as_of)) page->as_of = (core_str_t){0};
    if (!blockpage_says(page->title)) page->title = core_str_from_cstr("This page");
}

static void head_words(blockpage_work *work, const char *before, core_str_t words) {
    core_buf_truncate(&work->words, 0);
    core_buf_put_str(&work->words, core_str_from_cstr(before));
    blockpage_clean(&work->words, words, BLOCKPAGE_TITLE_BYTES);
    frame_put_string(&work->parts, core_buf_str(&work->words));
}

static void head_button(blockpage_work *work, const char *name, const blockpage_way *way, const char *child) {
    core_buf_t *out = &work->parts;
    core_str_t none = {0};
    bool back = core_str_eq(core_str_from_cstr(name), core_str_from_cstr("_back"));
    frame_put(out, ",{'id':'~','component':'Button','variant':'borderless','child':'", core_str_from_cstr(name));
    frame_put(out, child, none);
    frame_put(out, "','@accessibility':{'label':", none);
    head_words(work, back ? "Back to " : "", way->says);
    core_buf_put_char(out, '}');
    blockpage_go(out, back ? "_back" : "_go", way->address);
}

static void head_one(blockpage_work *work) {
    const blockpage_page *page = &work->build->page;
    frame_put(&work->parts, ",{'id':'_head','component':'Row','align':'center','children':['_title'", (core_str_t){0});
    frame_put(&work->parts, page->as_of.len > 0 ? ",'_again_row']}" : "]}", (core_str_t){0});
}

static void head_two(blockpage_work *work) {
    const blockpage_page *page = &work->build->page;
    core_buf_t *out = &work->parts;
    core_str_t none = {0};
    bool back = page->back.address.len > 0;
    bool first = back || page->as_of.len > 0;
    frame_put(out, ",{'id':'_head','component':'Column','children':[", none);
    frame_put(out, first ? "'_head__top','_head__day']}" : "'_head__day']}", none);
    if (first) {
        frame_put(out, ",{'id':'_head__top','component':'Row','align':'center','justify':'spaceBetween','children':[", none);
        if (back) frame_put(out, "'_back_row'", none);
        if (page->as_of.len > 0) frame_put(out, back ? ",'_again_row'" : "'_again_row'", none);
        frame_put(out, "]}", none);
    }
    frame_put(out, ",{'id':'_head__day','component':'Row','align':'center','children':[", none);
    if (page->earlier.address.len > 0) frame_put(out, "'_earlier',", none);
    frame_put(out, page->later.address.len > 0 ? "'_title','_later']}" : "'_title']}", none);
}

static void head_ways(blockpage_work *work) {
    const blockpage_page *page = &work->build->page;
    core_str_t none = {0};
    if (page->back.address.len > 0) {
        head_button(work, "_back", &page->back, "_back__in");
        frame_put(&work->parts, head_back, none);
        head_words(work, "", page->back.says);
        core_buf_put_char(&work->parts, '}');
    }
    if (page->earlier.address.len > 0) {
        head_button(work, "_earlier", &page->earlier, "_earlier__t");
        frame_put(&work->parts, ",{'id':'_earlier__t','component':'Text','text':'\u2039'}", none);
    }
    if (page->later.address.len > 0) {
        head_button(work, "_later", &page->later, "_later__t");
        frame_put(&work->parts, ",{'id':'_later__t','component':'Text','text':'\u203a'}", none);
    }
}

void blockpage_head_parts(blockpage_work *work) {
    const blockpage_page *page = &work->build->page;
    if (page->back.address.len + page->earlier.address.len + page->later.address.len > 0) head_two(work);
    else head_one(work);
    frame_put(&work->parts, ",{'id':'_title','component':'Text','weight':1,'text':{'@path':'/_/title'}}", (core_str_t){0});
    if (page->as_of.len > 0) frame_put(&work->parts, head_again, (core_str_t){0});
    head_ways(work);
}

static void head_data(blockpage_work *work, const char *name, const char *pattern, core_str_t words) {
    core_buf_truncate(&work->words, 0);
    for (const char *letter = pattern; *letter != '\0'; letter++) {
        if (*letter == '~') blockpage_clean(&work->words, words, BLOCKPAGE_TITLE_BYTES);
        else core_buf_put_char(&work->words, *letter);
    }
    frame_put(&work->data, "'~':", core_str_from_cstr(name));
    frame_put_string(&work->data, core_buf_str(&work->words));
    core_buf_put_char(&work->data, ',');
}

void blockpage_head_words(blockpage_work *work) {
    const blockpage_page *page = &work->build->page;
    head_data(work, "title", page->small_title ? "### ~" : "# ~", page->title);
    if (blockpage_names_who(work->build)) head_data(work, "who", "Signed in as ~", page->person);
    if (page->as_of.len == 0) return;
    head_data(work, "as_of", "As of ~", page->as_of);
    head_data(work, "again", "As of ~. Read again", page->as_of);
}
