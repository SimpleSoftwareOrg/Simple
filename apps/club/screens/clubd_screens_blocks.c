#include "apps/club/screens/clubd_screens_blocks.h"

#include <stddef.h>
#include <stdint.h>

typedef enum { BLOCKS_EMPTIED = 0, BLOCKS_THINNED, BLOCKS_LED_BACK } blocks_touch;

static void blocks_say(core_buf_t *why, const char *words) {
    if (why != NULL) core_buf_put_str(why, core_str_from_cstr(words));
}

static void blocks_name(core_buf_t *why, core_str_t name, uint32_t before) {
    if (before > 0) blocks_say(why, ", ");
    if (why != NULL) core_buf_put_str(why, name);
}

static bool blocks_is_there(const screenbook_book *book, core_str_t name) {
    screenbook_found kept;
    core_str_t text = {0};
    if (clubd_screens_standard(SCREENBOOK_BLOCK, name, &text)) return true;
    return book != NULL && screenbook_now(book, &(screenbook_name){.kind = SCREENBOOK_BLOCK, .name = name, .whose = SCREENBOOK_THE_CLUB}, &kept);
}

static uint32_t blocks_try_of(const screenbook_book *book, core_str_t name) {
    uint32_t newest = 0;
    for (uint32_t place = 0; book != NULL && place < SCREENBOOK_VERSIONS; place++) {
        const screenbook_version *version = &book->versions[place];
        if (version->number <= newest || version->kept || version->kind != SCREENBOOK_BLOCK) continue;
        if (core_str_eq((core_str_t){.ptr = version->name, .len = version->name_bytes}, name)) newest = version->number;
    }
    return newest;
}

static void blocks_missing(const screenbook_book *book, core_str_t name, core_buf_t *why) {
    uint32_t number = blocks_try_of(book, name);
    if (why == NULL) return;
    core_buf_put_str(why, core_str_from_cstr(core_buf_len(why) == 0 ? "blocks: " : "\nblocks: "));
    core_buf_put_str(why, name);
    if (number == 0) {
        core_buf_put_str(why, core_str_from_cstr(" is not there. A page names blocks of the program or kept ones."));
        return;
    }
    core_buf_put_str(why, core_str_from_cstr(" is only a try. Keep it first: number "));
    core_buf_put_u64(why, number);
    core_buf_put_char(why, '.');
}

static bool blocks_all_there(const screenfile_page *page, const screenbook_book *book, core_buf_t *why) {
    bool good = true;
    for (uint32_t index = 0; index < page->entry_count; index++) {
        core_str_t name = core_str_from_cstr(page->entries[index].block);
        if (blocks_is_there(book, name)) continue;
        blocks_missing(book, name, why);
        good = false;
    }
    return good;
}

static uint32_t blocks_gone(const screenfile_page *page, const screenbook_book *book, core_buf_t *why) {
    uint32_t gone = 0;
    for (uint32_t index = 0; index < page->entry_count; index++) {
        core_str_t name = core_str_from_cstr(page->entries[index].block);
        if (blocks_is_there(book, name)) continue;
        blocks_name(why, name, gone);
        gone++;
    }
    return gone;
}

static bool blocks_one_part(core_str_t pattern) {
    uint32_t parts = 0u;
    for (size_t index = 0u; index < pattern.len; index++) parts += pattern.ptr[index] == '{' ? 1u : 0u;
    return parts == 1u;
}

static bool blocks_month_read(const pageaddress_row *row) {
    core_str_t name = core_str_from_cstr(row->name);
    if (core_str_find(core_str_from_cstr(row->pattern), core_str_from_cstr("{month}")) == CORE_NPOS) return false;
    return core_str_eq(name, core_str_from_cstr("money_month")) || core_str_eq(name, core_str_from_cstr("money_gaps"));
}

uint8_t clubd_screens_page_places(const pageaddress_row *row) {
    if (row == NULL || row->pattern == NULL || row->name == NULL) return 0u;
    core_str_t pattern = core_str_from_cstr(row->pattern);
    if (!blocks_one_part(pattern)) return 0u;
    uint8_t places = PAGEBLOCKS_PLACE_THING;
    if (core_str_find(pattern, core_str_from_cstr("{night}")) != CORE_NPOS) places |= PAGEBLOCKS_PLACE_NIGHT;
    if (blocks_month_read(row)) places |= PAGEBLOCKS_PLACE_MONTH;
    return places;
}

static bool blocks_text_of(const screenbook_book *book, core_str_t name, core_str_t *text) {
    screenbook_found kept;
    if (book != NULL && screenbook_now(book, &(screenbook_name){.kind = SCREENBOOK_BLOCK, .name = name, .whose = SCREENBOOK_THE_CLUB}, &kept)) {
        *text = kept.text;
        return true;
    }
    return clubd_screens_standard(SCREENBOOK_BLOCK, name, text);
}

static bool blocks_one_form_fits(const screenfile_desk *quiet, size_t mark, const screenfile_ask *ask, uint8_t places) {
    const screenfile_block *block = screenfile_block_read(quiet, ask);
    bool good = block != NULL && pageblocks_bound_fits_place(&block->bound, places);
    return core_arena_reset_to(quiet->room, mark) && good;
}

static bool blocks_form_fits(const screenfile_desk *desk, core_str_t name, core_str_t text, uint8_t places) {
    screenfile_desk quiet = *desk;
    quiet.why = NULL;
    size_t mark = core_arena_mark(quiet.room);
    screenfile_ask ask = {.name = name, .text = text, .form = SCREENFILE_WIDE};
    const screenfile_block *wide = screenfile_block_read(&quiet, &ask);
    if (wide == NULL) return core_arena_reset_to(quiet.room, mark);
    bool good = pageblocks_bound_fits_place(&wide->bound, places);
    bool narrow = wide->has_narrow;
    bool pressed = wide->has_pressed;
    if (!core_arena_reset_to(quiet.room, mark)) return false;
    ask.form = SCREENFILE_NARROW;
    if (good && narrow) good = blocks_one_form_fits(&quiet, mark, &ask, places);
    ask.form = SCREENFILE_PRESSED;
    if (good && pressed) good = blocks_one_form_fits(&quiet, mark, &ask, places);
    return good;
}

static void blocks_say_place(core_buf_t *why, core_str_t name) {
    if (why == NULL) return;
    core_buf_put_str(why, core_str_from_cstr(core_buf_len(why) == 0u ? "blocks: " : "\nblocks: "));
    core_buf_put_str(why, name);
    core_buf_put_str(why, core_str_from_cstr(": "));
    core_buf_put_str(why, core_str_from_cstr(pageblocks_form_place_why));
}

static bool blocks_place_ok(const screenfile_desk *desk, const screenfile_page *page, const screenbook_book *book) {
    uint8_t places = clubd_screens_page_places(&page->address);
    bool good = true;
    for (uint32_t index = 0; index < page->entry_count; index++) {
        core_str_t name = core_str_from_cstr(page->entries[index].block);
        core_str_t text = {0};
        if (blocks_text_of(book, name, &text) && blocks_form_fits(desk, name, text, places)) continue;
        blocks_say_place(desk->why, name);
        good = false;
    }
    return good;
}

static bool blocks_page_names(const screenfile_page *page, core_str_t block) {
    for (uint32_t index = 0; page != NULL && index < page->entry_count; index++) {
        if (core_str_eq(core_str_from_cstr(page->entries[index].block), block)) return true;
    }
    return false;
}

static bool blocks_page_fits_block(const screenfile_desk *desk, const clubd_screens_change *change, const screenfile_ask *ask) {
    screenfile_desk quiet = *desk;
    quiet.why = NULL;
    size_t mark = core_arena_mark(quiet.room);
    const screenfile_page *page = screenfile_page_read(&quiet, ask);
    bool good = true;
    if (blocks_page_names(page, change->name)) {
        good = blocks_form_fits(&quiet, change->name, change->text, clubd_screens_page_places(&page->address));
        if (!good) blocks_say_place(desk->why, ask->name);
    }
    return core_arena_reset_to(quiet.room, mark) && good;
}

static bool blocks_standard_pages_fit(const screenfile_desk *desk, const clubd_screens_change *change) {
    core_str_t name = {0};
    core_str_t text = {0};
    screenbook_found kept;
    bool good = true;
    for (uint32_t index = 0; clubd_screens_standard_at(SCREENBOOK_PAGE, index, &name, &text); index++) {
        const screenbook_name asked = {.kind = SCREENBOOK_PAGE, .name = name, .whose = SCREENBOOK_THE_CLUB};
        if (change->book != NULL && screenbook_now(change->book, &asked, &kept)) continue;
        if (!blocks_page_fits_block(desk, change, &(screenfile_ask){.name = name, .text = text})) good = false;
    }
    return good;
}

bool clubd_screens_block_placed(const screenfile_desk *desk, const clubd_screens_change *change) {
    screenbook_found kept;
    bool good = true;
    if (blocks_form_fits(desk, change->name, change->text, 0u)) return true;
    good = blocks_standard_pages_fit(desk, change);
    for (uint32_t place = 0; change->book != NULL && place < change->book->document_count && place < SCREENBOOK_DOCUMENTS; place++) {
        const screenbook_document *document = &change->book->documents[place];
        if (document->kind != SCREENBOOK_PAGE || document->whose != SCREENBOOK_THE_CLUB) continue;
        core_str_t page_name = {.ptr = document->name, .len = document->name_bytes};
        const screenbook_name asked = {.kind = SCREENBOOK_PAGE, .name = page_name, .whose = SCREENBOOK_THE_CLUB};
        if (!screenbook_now(change->book, &asked, &kept)) continue;
        if (!blocks_page_fits_block(desk, change, &(screenfile_ask){.name = page_name, .text = kept.text})) good = false;
    }
    return good;
}

bool clubd_screens_blocks_there(const screenfile_desk *desk, const screenfile_page *page, const clubd_screens_change *change) {
    core_buf_t *why = desk->why;
    if (!change->back) return blocks_all_there(page, change->book, why) && blocks_place_ok(desk, page, change->book);
    uint32_t gone = blocks_gone(page, change->book, NULL);
    if (gone == 0) return true;
    blocks_say(why, gone == page->entry_count ? "blocks: none of its blocks is there now: " : "It stands without blocks that are not there now: ");
    if (blocks_gone(page, change->book, why) > 0) blocks_say(why, ".");
    return gone < page->entry_count;
}

static bool blocks_touches(const screenfile_page *page, const clubd_screens_change *change, blocks_touch touch) {
    uint32_t named = 0;
    uint32_t others = 0;
    if (touch == BLOCKS_LED_BACK) return page->address.parent != NULL && core_str_eq(core_str_from_cstr(page->address.parent), change->name);
    for (uint32_t index = 0; index < page->entry_count; index++) {
        core_str_t name = core_str_from_cstr(page->entries[index].block);
        bool leaves = core_str_eq(name, change->name);
        named += leaves ? 1 : 0;
        others += !leaves && blocks_is_there(change->book, name) ? 1 : 0;
    }
    return named > 0 && (others == 0) == (touch == BLOCKS_EMPTIED);
}

static bool blocks_page_touched(const screenfile_desk *desk, const clubd_screens_change *change, const screenbook_document *document, blocks_touch touch) {
    const screenbook_name asked = {.kind = SCREENBOOK_PAGE, .name = {.ptr = document->name, .len = document->name_bytes}, .whose = SCREENBOOK_THE_CLUB};
    size_t mark = core_arena_mark(desk->room);
    screenbook_found kept;
    if (document->kind != SCREENBOOK_PAGE || document->whose != SCREENBOOK_THE_CLUB || !screenbook_now(change->book, &asked, &kept)) return false;
    const screenfile_page *page = screenfile_page_read(desk, &(screenfile_ask){.name = asked.name, .text = kept.text});
    bool touched = page != NULL && blocks_touches(page, change, touch);
    return core_arena_reset_to(desk->room, mark) && touched;
}

static uint32_t blocks_pages(const screenfile_desk *desk, const clubd_screens_change *change, blocks_touch touch, core_buf_t *why) {
    uint32_t count = 0;
    for (uint32_t place = 0; change->book != NULL && place < change->book->document_count && place < SCREENBOOK_DOCUMENTS; place++) {
        const screenbook_document *document = &change->book->documents[place];
        if (!blocks_page_touched(desk, change, document, touch)) continue;
        if (count == 0) blocks_say(why, touch == BLOCKS_THINNED ? "It is gone from these pages: " : "These pages need it: ");
        blocks_name(why, (core_str_t){.ptr = document->name, .len = document->name_bytes}, count);
        count++;
    }
    return count;
}

bool clubd_screens_may_leave(const screenfile_desk *desk, const clubd_screens_change *change, core_buf_t *why) {
    bool page = change->kind == SCREENBOOK_PAGE;
    core_str_t text = {0};
    if (clubd_screens_standard(change->kind, change->name, &text)) return true;
    if (blocks_pages(desk, change, page ? BLOCKS_LED_BACK : BLOCKS_EMPTIED, why) > 0) {
        blocks_say(why, page ? ". Their way back leads to it. Change them first." : ". They would be empty without it. Change them first.");
        return false;
    }
    if (!page && blocks_pages(desk, change, BLOCKS_THINNED, why) > 0) blocks_say(why, ".");
    return true;
}
