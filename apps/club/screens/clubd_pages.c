#include "apps/club/screens/clubd_pages.h"

#include <string.h>

#include "apps/club/screens/clubd_screens.h"

void clubd_pages_close(clubd_pages *pages, const char *const *names, uint32_t count) {
    pages->closed = names;
    pages->closed_count = count;
    pages->made = false;
}

const pageaddress_row *clubd_pages_row(const clubd_pages *pages, const char *name) {
    for (uint32_t index = 0; name != NULL && index < pages->count; index++) {
        if (core_str_eq(core_str_from_cstr(pages->rows[index].name), core_str_from_cstr(name))) return &pages->rows[index];
    }
    return NULL;
}

const clubd_page_about *clubd_pages_about(const clubd_pages *pages, const char *name) {
    const pageaddress_row *row = clubd_pages_row(pages, name);
    return row == NULL ? NULL : &pages->about[row - pages->rows];
}

bool clubd_pages_menu_takes(const clubd_pages *pages, const screenfile_page *page) {
    const clubd_page_about *stands = clubd_pages_about(pages, page->address.name);
    uint32_t count = 0;
    if (page->menu_place == 0 || (stands != NULL && stands->menu_place != 0)) return true;
    for (uint32_t index = 0; index < pages->count; index++) count += pages->about[index].menu_place != 0 && !pages->about[index].closed ? 1 : 0;
    return count < CLUBD_PAGES_MENU;
}

static const char *pages_text(clubd_pages *pages, const char *text) {
    size_t bytes = text == NULL ? 0 : strlen(text) + 1;
    char *place = text == NULL ? NULL : core_arena_alloc(&pages->texts, bytes, 1);
    if (place != NULL) memcpy(place, text, bytes);
    return place;
}

static bool pages_put_row(clubd_pages *pages, const pageaddress_row *from, pageaddress_row *row) {
    *row = *from;
    row->name = pages_text(pages, from->name);
    row->pattern = pages_text(pages, from->pattern);
    row->parent = pages_text(pages, from->parent);
    row->title = pages_text(pages, from->title);
    row->thing = pages_text(pages, from->thing);
    row->says = pages_text(pages, from->says);
    if (row->name == NULL || row->pattern == NULL || row->title == NULL || row->thing == NULL) return false;
    return (from->parent == NULL || row->parent != NULL) && (from->says == NULL || row->says != NULL);
}

static bool pages_put(clubd_pages *pages, uint32_t place, const screenfile_page *page) {
    clubd_page_about *about = &pages->about[place];
    pageaddress_row row;
    if (!pages_put_row(pages, &page->address, &row)) return false;
    const char *icon = pages_text(pages, page->icon);
    const char *menu_with = pages_text(pages, page->menu_with);
    if (icon == NULL || menu_with == NULL) return false;
    pages->rows[place] = row;
    about->icon = icon;
    about->need = page->need;
    about->menu_place = page->menu_place;
    about->menu_with = menu_with;
    about->menu_with_place = page->menu_with_place;
    return true;
}

static uint32_t pages_place(const clubd_pages *pages, const char *name) {
    const pageaddress_row *row = clubd_pages_row(pages, name);
    uint32_t place = 0;
    while (place < pages->count && &pages->rows[place] != row) place++;
    return place;
}

static bool pages_moved(const clubd_pages *pages, uint32_t place, const pageaddress_row *given) {
    const pageaddress_row *row = &pages->rows[place];
    if (place == pages->count || !pages->about[place].built_in) return false;
    if (!core_str_eq(core_str_from_cstr(row->pattern), core_str_from_cstr(given->pattern))) return true;
    return !core_str_eq(core_str_from_cstr(row->thing), core_str_from_cstr(given->thing));
}

static pageaddress_fault pages_set(clubd_pages *pages, uint32_t place, const screenfile_page *page) {
    uint16_t bad = 0;
    if (place == pages->count) {
        pages->about[place] = (clubd_page_about){0};
        pages->count++;
    }
    if (!pages_put(pages, place, page)) return PAGEADDRESS_TOO_LONG;
    pages->about[place].kept = pages->laying;
    return pageaddress_sound(pages->rows, pages->count, &bad);
}

static pageaddress_fault pages_lay(clubd_pages *pages, const screenfile_page *page) {
    uint32_t place = pages_place(pages, page->address.name);
    if (place == PAGEADDRESS_ROWS_MAX) return PAGEADDRESS_TOO_LONG;
    if (pages_moved(pages, place, &page->address)) return PAGEADDRESS_BAD_ROW;
    pageaddress_row row = pages->rows[place];
    clubd_page_about about = pages->about[place];
    uint16_t count = pages->count;
    size_t mark = core_arena_mark(&pages->texts);
    pageaddress_fault fault = pages_set(pages, place, page);
    if (fault == PAGEADDRESS_SOUND) return fault;
    pages->rows[place] = row;
    pages->about[place] = about;
    pages->count = count;
    return core_arena_reset_to(&pages->texts, mark) ? fault : PAGEADDRESS_TOO_LONG;
}

static bool pages_shut(const clubd_pages *pages, const char *name) {
    for (uint32_t index = 0; index < pages->closed_count; index++) {
        if (core_str_eq(core_str_from_cstr(pages->closed[index]), core_str_from_cstr(name))) return true;
    }
    return false;
}

static void pages_closing(clubd_pages *pages) {
    for (uint32_t pass = 0; pass < pages->count; pass++) {
        bool more = false;
        for (uint32_t index = 0; index < pages->count; index++) {
            const clubd_page_about *parent = clubd_pages_about(pages, pages->rows[index].parent);
            bool closed = pages_shut(pages, pages->rows[index].name) || (parent != NULL && parent->closed);
            if (!closed || pages->about[index].closed) continue;
            pages->about[index].closed = true;
            more = true;
        }
        if (!more) return;
    }
}

static bool pages_take(clubd_pages *pages, core_str_t name, core_str_t text, const clubd_pages_work *work) {
    core_arena_t room;
    if (!core_arena_init(&room, work->room->read, sizeof work->room->read)) return false;
    const screenfile_desk desk = {.program = work->program, .room = &room, .scratch = work->scratch};
    const screenfile_page *page = screenfile_page_read(&desk, &(screenfile_ask){.name = name, .text = text});
    if (page != NULL && pages_lay(pages, page) == PAGEADDRESS_SOUND) return true;
    pages->left_out++;
    return false;
}

static bool pages_standard(clubd_pages *pages, const clubd_pages_work *work) {
    core_str_t name = {0};
    core_str_t text = {0};
    uint32_t wanted = 0;
    while (clubd_screens_standard_at(SCREENBOOK_PAGE, wanted, &name, &text)) wanted++;
    for (bool more = true; more && pages->count < wanted;) {
        uint32_t before = pages->count;
        more = false;
        for (uint32_t index = 0; clubd_screens_standard_at(SCREENBOOK_PAGE, index, &name, &text); index++) {
            if (pages_take(pages, name, text, work) && pages->count > before) more = true;
        }
    }
    for (uint32_t index = 0; index < pages->count; index++) pages->about[index].built_in = true;
    pages->left_out = 0;
    return pages->count == wanted;
}

static bool pages_take_tried(clubd_pages *pages, const clubd_pages_work *work) {
    pages->tried_laid = pages_take(pages, work->tried.name, work->tried.text, work);
    return pages->tried_laid;
}

static bool pages_take_stored(clubd_pages *pages, const screenbook_book *book, core_str_t name, const clubd_pages_work *work) {
    screenbook_found found;
    if (work->tried.number != 0 && core_str_eq(name, work->tried.name)) return pages_take_tried(pages, work);
    return screenbook_now(book, &(screenbook_name){.kind = SCREENBOOK_PAGE, .name = name}, &found) && pages_take(pages, name, found.text, work);
}

static uint32_t pages_names(const screenbook_book *book, const clubd_pages_work *work) {
    core_str_t *names = work->room->names;
    uint32_t count = screenbook_names(book, SCREENBOOK_PAGE, names, SCREENBOOK_DOCUMENTS);
    if (work->tried.number == 0 || count == SCREENBOOK_DOCUMENTS) return count;
    for (uint32_t index = 0; index < count; index++) {
        if (core_str_eq(names[index], work->tried.name)) return count;
    }
    names[count] = work->tried.name;
    return count + 1;
}

static void pages_stored(clubd_pages *pages, const screenbook_book *book, const clubd_pages_work *work) {
    core_str_t *names = work->room->names;
    uint32_t left = pages_names(book, work);
    uint32_t before = UINT32_MAX;
    while (left > 0 && left < before) {
        before = left;
        left = 0;
        for (uint32_t index = 0; index < before; index++) {
            if (pages_take_stored(pages, book, names[index], work)) continue;
            names[left] = names[index];
            left++;
        }
    }
    pages->left_out = left;
}

static void pages_empty(clubd_pages *pages) {
    pages->count = 0;
    pages->made = false;
    pages->laying = false;
    pages->tried_laid = false;
    memset(pages->about, 0, sizeof pages->about);
    CORE_ARENA_START(&pages->texts, pages->text);
}

bool clubd_pages_fresh(clubd_pages *pages, const screenbook_book *book, const clubd_pages_work *work) {
    uint64_t changes = book == NULL ? 0 : screenbook_changes(book);
    if (pages->made && pages->changes == changes && pages->tried == work->tried.number) return true;
    pages_empty(pages);
    pages->tried = work->tried.number;
    pages->changes = changes;
    if (!pages_standard(pages, work)) return false;
    pages_closing(pages);
    pages->laying = true;
    if (book != NULL) pages_stored(pages, book, work);
    pages->laying = false;
    pages_closing(pages);
    pages->made = true;
    return true;
}

pageaddress_fault clubd_pages_fits(clubd_pages *pages, const screenfile_page *page) {
    pages->made = false;
    return pages_lay(pages, page);
}
