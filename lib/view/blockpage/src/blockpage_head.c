#include "lib/view/blockpage/head/blockpage_head_line.h"
#include "lib/view/blockpage/src/blockpage_internal.h"
#include "lib/view/blockpage/ways/blockpage_ways.h"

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

void blockpage_ways_parts(blockpage_work *work) {
    const blockpage_page *page = &work->build->page;
    blockpage_ways_foot foot = {.has_earlier = page->earlier.address.len > 0, .has_later = page->later.address.len > 0,
                                .wide = page->wide, .small_below = BLOCKPAGE_SMALL_BELOW,
                                .earlier_spoken = blockpage_says(page->earlier.spoken),
                                .later_spoken = blockpage_says(page->later.spoken)};
    blockpage_ways_foot_parts(&work->parts, &foot);
}

void blockpage_head_parts(blockpage_work *work) {
    const blockpage_page *page = &work->build->page;
    const blockpage_head_line line = {.back_address = page->back.address, .back_says = page->back.says,
                                      .title_bytes = BLOCKPAGE_TITLE_BYTES, .dated = page->as_of.len > 0};
    blockpage_head_line_parts(&work->parts, &work->words, &line);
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
    frame_put(&work->data, "'~_to':", core_str_from_cstr(name));
    frame_put_string(&work->data, way->address);
    core_buf_put_char(&work->data, ',');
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
