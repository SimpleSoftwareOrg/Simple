#include "apps/club/screens/clubd_screens.h"

#include <string.h>

#include "apps/club/face/screens_texts.h"
#include "apps/club/screens/clubd_screens_blocks.h"
#include "apps/club/screens/clubd_screens_places.h"
#include "apps/club/screens/clubd_screens_room.h"

enum { SCREENS_PLACES = sizeof clubd_screens_places / sizeof clubd_screens_places[0] };

typedef struct screens_line {
    core_str_t name;
    core_str_t text;
    uint32_t number;
    uint8_t kind;
    uint8_t reserved[3];
} screens_line;

static bool screens_line_next(uint32_t *place, size_t *start, screens_line *line) {
    if (*place >= SCREENS_PLACES) return false;
    const clubd_screens_place *held = &clubd_screens_places[*place];
    const size_t end = *start + held->line_bytes;
    if (end > face_screens_texts_len) return false;
    *line = (screens_line){.name = core_str_from_cstr(held->name),
                           .text = {(const char *)face_screens_texts + end - 1 - held->text_bytes, held->text_bytes},
                           .number = held->number,
                           .kind = held->kind};
    *start = end;
    ++*place;
    return true;
}

static bool screens_text(uint8_t kind, core_str_t name, screens_line *line) {
    size_t start = 0;
    for (uint32_t place = 0; screens_line_next(&place, &start, line);) {
        if (line->kind == kind && core_str_eq(line->name, name)) return true;
    }
    return false;
}

bool clubd_screens_standard(uint8_t kind, core_str_t name, core_str_t *text) {
    screens_line line;
    if (!screens_text(kind, name, &line)) return false;
    *text = line.text;
    return true;
}

uint32_t clubd_screens_standard_number(uint8_t kind, core_str_t name) {
    screens_line line;
    return screens_text(kind, name, &line) ? line.number : 0;
}

bool clubd_screens_standard_at(uint8_t kind, uint32_t index, core_str_t *name, core_str_t *text) {
    size_t start = 0;
    uint32_t passed = 0;
    screens_line line;
    for (uint32_t place = 0; screens_line_next(&place, &start, &line);) {
        if (line.kind != kind) continue;
        passed++;
        if (passed <= index) continue;
        *name = line.name;
        *text = line.text;
        return true;
    }
    return false;
}

clubd_screens_room *clubd_screens_open(void *room, size_t bytes) {
    clubd_screens_room *held = room;
    if (room == NULL || bytes < sizeof *held) return NULL;
    clubd_program_open(&held->program);
    held->pages.stands = NULL;
    clubd_pages_close(&held->pages, NULL, 0);
    return held;
}

void clubd_screens_desk_in(clubd_screens_room *held, screenfile_desk *desk, core_arena_t *room, core_arena_t *scratch) {
    *desk = (screenfile_desk){.program = &held->program.program, .room = room, .scratch = scratch};
    CORE_ARENA_START(room, held->read);
    CORE_ARENA_START(scratch, held->scratch);
}

static bool screens_pages_fresh(clubd_screens_room *held, const screenbook_book *book, core_arena_t *scratch) {
    const clubd_pages_work work = {.program = &held->program.program, .scratch = scratch, .room = &held->work};
    return clubd_pages_fresh(&held->pages, book, &work);
}

const clubd_pages *clubd_pages_live_in(clubd_screens_room *held, const screenbook_book *book) {
    screenfile_desk desk;
    core_arena_t room;
    core_arena_t scratch;
    clubd_screens_desk_in(held, &desk, &room, &scratch);
    return screens_pages_fresh(held, book, &scratch) ? &held->pages : NULL;
}

const clubd_pages *clubd_pages_tried_in(clubd_screens_room *held, clubd_pages *pages, const screenbook_book *book, const clubd_pages_tried *tried) {
    screenfile_desk desk;
    core_arena_t room;
    core_arena_t scratch;
    clubd_screens_desk_in(held, &desk, &room, &scratch);
    const clubd_pages_work work = {.program = desk.program, .scratch = &scratch, .room = &held->work, .tried = *tried};
    pages->stands = &held->pages;
    return clubd_pages_fresh(pages, book, &work) && pages->tried_laid ? pages : NULL;
}

static bool screens_menu_fits(const clubd_screens_room *held, const screenfile_page *page, core_buf_t *why) {
    static const char full[] = "menu: all 15 places are taken, so take another page out of the menu first or leave 'menu' out.";
    if (clubd_pages_menu_takes(&held->pages, page)) return true;
    if (why != NULL) core_buf_put_str(why, core_str_from_cstr(full));
    return false;
}

static bool screens_place_fits(clubd_screens_room *held, const screenfile_page *page, const screenbook_book *book, const screenfile_desk *desk) {
    static const char *const faults[] = {
        [PAGEADDRESS_SOUND] = "",
        [PAGEADDRESS_BAD_ROW] = "address: this page has no sound name, title or address. One that comes with the program keeps its 'address' and its 'thing'.",
        [PAGEADDRESS_BAD_PATTERN] = "address: is / and words of small letters, digits, _ and -, or a value such as {night}, {till}, {line} or {form}.",
        [PAGEADDRESS_RESERVED] = "address: the program keeps this address for itself.",
        [PAGEADDRESS_AMBIGUOUS] = "address: another page already answers at it.",
        [PAGEADDRESS_NO_PARENT] = "parent: is no page.",
        [PAGEADDRESS_TOO_LONG] = "address: is too long, or there are too many pages.",
        [PAGEADDRESS_CIRCLE] = "parent: the pages lead back to themselves.",
    };
    if (!screens_pages_fresh(held, book, desk->scratch) || !screens_menu_fits(held, page, desk->why)) return false;
    pageaddress_fault fault = clubd_pages_fits(&held->pages, page);
    if (fault != PAGEADDRESS_SOUND && desk->why != NULL) core_buf_put_str(desk->why, core_str_from_cstr(faults[fault]));
    return fault == PAGEADDRESS_SOUND;
}

static bool screens_first_open(const screenfile_page *page, core_buf_t *why) {
    if (!core_str_eq(core_str_from_cstr(page->address.pattern), core_str_from_cstr("/")) || page->need.kind == SCREENBLOCK_BASIC) return true;
    if (why != NULL) core_buf_put_str(why, core_str_from_cstr("need: the first page stays open to everybody: [\"basic\"]."));
    return false;
}

static bool screens_fits(clubd_screens_room *held, const screenfile_desk *desk, const clubd_screens_change *change) {
    const screenfile_ask ask = {.name = change->name, .text = change->text};
    if (change->kind == SCREENBOOK_BLOCK) return screenfile_block_check(desk, &ask) && clubd_screens_block_placed(desk, change);
    const screenfile_page *page = change->kind == SCREENBOOK_PAGE ? screenfile_page_read(desk, &ask) : NULL;
    if (page == NULL || !screens_first_open(page, desk->why) || !screens_place_fits(held, page, change->book, desk)) return false;
    return clubd_screens_blocks_there(desk, page, change);
}

static bool screens_menu_gives_way(clubd_screens_room *held, const clubd_screens_change *change, core_buf_t *why) {
    core_arena_t room;
    core_arena_t scratch;
    screenfile_desk desk;
    core_str_t text = {0};
    if (change->kind != SCREENBOOK_PAGE || !clubd_screens_standard(change->kind, change->name, &text)) return true;
    clubd_screens_desk_in(held, &desk, &room, &scratch);
    const screenfile_page *page = screenfile_page_read(&desk, &(screenfile_ask){.name = change->name, .text = text});
    return page == NULL || !screens_pages_fresh(held, change->book, &scratch) || screens_menu_fits(held, page, why);
}

bool clubd_screens_check_in(clubd_screens_room *held, const clubd_screens_change *change, core_buf_t *why) {
    core_arena_t room;
    core_arena_t scratch;
    screenfile_desk desk;
    clubd_screens_desk_in(held, &desk, &room, &scratch);
    if (change->back && change->text.len == 0) return clubd_screens_may_leave(&desk, change, why) && screens_menu_gives_way(held, change, why);
    desk.why = why;
    bool good = screens_fits(held, &desk, change);
    if (!good && why != NULL && core_buf_len(why) == 0) core_buf_put_str(why, core_str_from_cstr("document: does not fit this program."));
    return good;
}

static bool screens_line_fits(clubd_screens_room *held, const screens_line *line, size_t bytes) {
    core_arena_t room;
    core_arena_t scratch;
    screenfile_desk desk;
    clubd_screens_desk_in(held, &desk, &room, &scratch);
    if (!core_arena_init(&room, held->read, bytes)) return false;
    const clubd_screens_change itself = {.name = line->name, .text = line->text, .kind = line->kind};
    if (line->kind != SCREENBOOK_PAGE) return screens_fits(held, &desk, &itself);
    const screenfile_page *page = screenfile_page_read(&desk, &(screenfile_ask){.name = line->name, .text = line->text});
    if (page == NULL || !screens_first_open(page, NULL) || !screens_pages_fresh(held, NULL, &scratch)) return false;
    return clubd_screens_blocks_there(&desk, page, &itself);
}

core_str_t clubd_screens_unfit_in(clubd_screens_room *held, size_t room) {
    size_t start = 0;
    screens_line line;
    for (uint32_t place = 0; screens_line_next(&place, &start, &line);) {
        if (!screens_line_fits(held, &line, room < sizeof held->read ? room : sizeof held->read)) return line.name;
    }
    return (core_str_t){0};
}

static bool screens_line_stands(clubd_screens_room *held, const screens_line *line, screenshelf *shelf) {
    static const uint32_t forms[] = {SCREENFILE_WIDE, SCREENFILE_NARROW, SCREENFILE_PRESSED};
    core_arena_t room;
    core_arena_t scratch;
    screenfile_desk desk;
    screenfile_ask ask = {.name = line->name, .text = line->text, .number = line->number};
    clubd_screens_desk_in(held, &desk, &room, &scratch);
    if (line->kind == SCREENBOOK_PAGE) return screenshelf_page(shelf, &desk, &(screenfile_ask){.name = line->name, .text = line->text}) != NULL;
    for (size_t index = 0; index < sizeof forms / sizeof forms[0]; index++) {
        ask.form = forms[index];
        CORE_ARENA_START(&room, held->read);
        if (screenshelf_block(shelf, &desk, &ask) == NULL) return false;
    }
    return true;
}

core_str_t clubd_screens_stand_in(clubd_screens_room *held, screenshelf *shelf) {
    size_t start = 0;
    screens_line line;
    screenshelf_clear(shelf);
    for (uint32_t place = 0; screens_line_next(&place, &start, &line);) {
        if (!screens_line_stands(held, &line, shelf)) return line.name;
    }
    screenshelf_stand(shelf);
    return (core_str_t){0};
}
