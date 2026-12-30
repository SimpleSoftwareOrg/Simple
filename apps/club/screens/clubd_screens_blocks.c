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

bool clubd_screens_blocks_there(const screenfile_page *page, const clubd_screens_change *change, core_buf_t *why) {
    if (!change->back) return blocks_all_there(page, change->book, why);
    uint32_t gone = blocks_gone(page, change->book, NULL);
    if (gone == 0) return true;
    blocks_say(why, gone == page->entry_count ? "blocks: none of its blocks is there now: " : "It stands without blocks that are not there now: ");
    (void)blocks_gone(page, change->book, why);
    blocks_say(why, ".");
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
