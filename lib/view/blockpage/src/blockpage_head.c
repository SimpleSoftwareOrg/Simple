#include "lib/view/blockpage/src/blockpage_internal.h"
#include "lib/view/blockpage/ways/blockpage_ways.h"

static const char head_again[] =
    ",{'id':'_again_row','component':'Column','juiRows':true,'children':['_again']}"
    ",{'id':'_again','component':'Button','variant':'borderless','child':'_again__t','action':{'event':{'name':'_again','context':{}}}"
    ",'@accessibility':{'label':{'@path':'/_/again'}}}"
    ",{'id':'_again__t','component':'Text','variant':'caption','juiTone':'quiet','juiVerbatim':true,'text':{'@path':'/_/as_of'}}";

static const char head_back[] =
    ",{'id':'_back','component':'Button','variant':'borderless','child':'_back__in','@accessibility':{'label':";

static const char head_back_tail[] =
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

bool blockpage_has_ways(const blockpage *build) {
    const blockpage_page *page = &build->page;
    return !build->has_body && (page->earlier.address.len > 0 || page->later.address.len > 0);
}

static void head_words(blockpage_work *work, const char *before, core_str_t words) {
    core_buf_truncate(&work->words, 0);
    core_buf_put_str(&work->words, core_str_from_cstr(before));
    blockpage_clean(&work->words, words, BLOCKPAGE_TITLE_BYTES);
    frame_put_string(&work->parts, core_buf_str(&work->words));
}

static void head_back_button(blockpage_work *work) {
    const blockpage_way *back = &work->build->page.back;
    if (back->address.len == 0) return;
    frame_put(&work->parts, head_back, (core_str_t){0});
    head_words(work, "Back to ", back->says);
    core_buf_put_char(&work->parts, '}');
    blockpage_go(&work->parts, "_back", back->address);
    frame_put(&work->parts, head_back_tail, (core_str_t){0});
    head_words(work, "", back->says);
    core_buf_put_char(&work->parts, '}');
}

static void head_one(blockpage_work *work) {
    const blockpage_page *page = &work->build->page;
    const char *tail = page->as_of.len > 0 ? ",'_again_row']}" : "]}";
    const char *head = page->back.address.len > 0
        ? ",{'id':'_head','component':'Column','children':['_head__top','_head__day']}"
          ",{'id':'_head__top','component':'Row','align':'center','justify':'spaceBetween','children':['_back_row'"
        : ",{'id':'_head','component':'Row','align':'center','children':['_title'";
    frame_put(&work->parts, head, (core_str_t){0});
    frame_put(&work->parts, tail, (core_str_t){0});
    if (page->back.address.len > 0) frame_put(&work->parts, ",{'id':'_head__day','component':'Row','align':'center','children':['_title']}", (core_str_t){0});
}

void blockpage_ways_parts(blockpage_work *work) {
    const blockpage_page *page = &work->build->page;
    blockpage_ways_foot foot = {.earlier_address = page->earlier.address, .later_address = page->later.address,
                                .wide = page->wide, .small_below = BLOCKPAGE_SMALL_BELOW,
                                .earlier_spoken = blockpage_says(page->earlier.spoken),
                                .later_spoken = blockpage_says(page->later.spoken)};
    blockpage_ways_foot_parts(&work->parts, &foot);
}

void blockpage_head_parts(blockpage_work *work) {
    head_one(work);
    frame_put(&work->parts, ",{'id':'_title','component':'Text','weight':1,'text':{'@path':'/_/title'}}", (core_str_t){0});
    if (work->build->page.as_of.len > 0) frame_put(&work->parts, head_again, (core_str_t){0});
    head_back_button(work);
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

static void head_way_data(blockpage_work *work, const char *name, const char *said, const blockpage_way *way) {
    if (way->address.len == 0) return;
    head_data(work, name, "~", way->says);
    if (blockpage_says(way->spoken)) head_data(work, said, "~", way->spoken);
}

void blockpage_head_words(blockpage_work *work) {
    const blockpage_page *page = &work->build->page;
    head_data(work, "title", page->small_title ? "### ~" : "# ~", page->title);
    if (blockpage_names_who(work->build)) head_data(work, "who", "Signed in as ~", page->person);
    if (blockpage_has_ways(work->build)) {
        head_way_data(work, "earlier", "earlier_said", &page->earlier);
        head_way_data(work, "later", "later_said", &page->later);
    }
    if (page->as_of.len == 0) return;
    head_data(work, "as_of", "As of ~", page->as_of);
    head_data(work, "again", "As of ~. Load the page again", page->as_of);
}
