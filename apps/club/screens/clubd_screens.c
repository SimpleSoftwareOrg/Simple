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

void clubd_pages_live_close_in(clubd_screens_room *held, const char *const *names, uint32_t count) {
    clubd_pages_close(&held->pages, names, count);
    clubd_pages_close(&held->tried, names, count);
}

clubd_screens_room *clubd_screens_open(void *room, size_t bytes) {
    clubd_screens_room *held = room;
    if (room == NULL || bytes < sizeof *held) return NULL;
    clubd_program_open(&held->program);
    clubd_pages_live_close_in(held, NULL, 0);
    held->tried.stands = &held->pages;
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

const clubd_pages *clubd_pages_live_tried_in(clubd_screens_room *held, const screenbook_book *book, const clubd_pages_tried *tried) {
    screenfile_desk desk;
    core_arena_t room;
    core_arena_t scratch;
    clubd_screens_desk_in(held, &desk, &room, &scratch);
    const clubd_pages_work work = {.program = desk.program, .scratch = &scratch, .room = &held->work, .tried = *tried};
    return clubd_pages_fresh(&held->tried, book, &work) && held->tried.tried_laid ? &held->tried : NULL;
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
    if (!screens_pages_fresh(held, book, desk->scratch)) return false;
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
    if (change->kind == SCREENBOOK_BLOCK) return screenfile_block_check(desk, &ask);
    const screenfile_page *page = change->kind == SCREENBOOK_PAGE ? screenfile_page_read(desk, &ask) : NULL;
    if (page == NULL || !screens_first_open(page, desk->why) || !screens_place_fits(held, page, change->book, desk)) return false;
    return clubd_screens_blocks_there(page, change, desk->why);
}

bool clubd_screens_check_in(clubd_screens_room *held, const clubd_screens_change *change, core_buf_t *why) {
    core_arena_t room;
    core_arena_t scratch;
    screenfile_desk desk;
    clubd_screens_desk_in(held, &desk, &room, &scratch);
    if (change->back && change->text.len == 0) return clubd_screens_may_leave(&desk, change, why);
    desk.why = why;
    bool good = screens_fits(held, &desk, change);
    if (!good && why != NULL && core_buf_len(why) == 0) core_buf_put_str(why, core_str_from_cstr("document: does not fit this program."));
    return good;
}

static bool screens_has(const screenfile_page *page, core_str_t block) {
    for (uint32_t index = 0; page != NULL && index < page->entry_count; index++) {
        if (core_str_eq(core_str_from_cstr(page->entries[index].block), block)) return true;
    }
    return false;
}

static core_str_t screens_plain(const screenfile_page *page) {
    core_str_t pattern = page == NULL ? (core_str_t){0} : core_str_from_cstr(page->address.pattern);
    return core_str_find(pattern, core_str_from_cstr("{")) == CORE_NPOS ? pattern : (core_str_t){0};
}

static core_str_t screens_home_of(const screenfile_desk *desk, core_str_t block) {
    core_str_t name = {0};
    core_str_t text = {0};
    for (uint32_t index = 0; clubd_screens_standard_at(SCREENBOOK_PAGE, index, &name, &text); index++) {
        size_t mark = core_arena_mark(desk->room);
        const screenfile_page *page = screenfile_page_read(desk, &(screenfile_ask){.name = name, .text = text});
        core_str_t address = screens_plain(page);
        if (address.len > 0 && screens_has(page, block)) return address;
        if (!core_arena_reset_to(desk->room, mark)) break;
    }
    return core_str_from_cstr("/menu");
}

bool clubd_screens_try_address_in(clubd_screens_room *held, const clubd_screens_try *tried, core_buf_t *out) {
    core_arena_t room;
    core_arena_t scratch;
    screenfile_desk desk;
    if (tried->number == 0) return false;
    clubd_screens_desk_in(held, &desk, &room, &scratch);
    if (tried->kind == SCREENBOOK_BLOCK) {
        core_buf_put_str(out, screens_home_of(&desk, tried->name));
    } else {
        const screenfile_page *page = screenfile_page_read(&desk, &(screenfile_ask){.name = tried->name, .text = tried->text});
        if (page == NULL) return false;
        core_buf_put_str(out, core_str_from_cstr(page->address.pattern));
    }
    core_buf_put_str(out, core_str_from_cstr("?try="));
    core_buf_put_u64(out, tried->number);
    return !core_buf_overflow(out);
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
    return clubd_screens_blocks_there(page, &itself, NULL);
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
