#include "apps/club/screens/clubd_screens.h"

#include <string.h>

#include "apps/club/face/screens_texts.h"
#include "apps/club/screens/clubd_pages.h"
#include "apps/club/screens/clubd_program.h"
#include "apps/club/screens/clubd_screens_blocks.h"
#include "lib/base/core/parse.h"

enum { SCREENS_ROOM_BYTES = 65536, SCREENS_SCRATCH_BYTES = 1048576, SCREENS_LINES_MOST = 256 };

typedef struct screens_line {
    core_str_t name;
    core_str_t text;
    uint32_t number;
    uint8_t kind;
    uint8_t reserved[3];
} screens_line;

static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char screens_room[SCREENS_ROOM_BYTES];
static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char screens_scratch[SCREENS_SCRATCH_BYTES];
static clubd_pages screens_pages;

static bool screens_line_next(core_str_t *rest, screens_line *line) {
    const core_str_t space = core_str_from_cstr(" ");
    core_str_t whole = {0};
    core_str_t kind = {0};
    core_str_t number = {0};
    core_str_t tail = {0};
    uint64_t read = 0;
    if (!core_str_split_once(*rest, core_str_from_cstr("\n"), &whole, rest)) return false;
    if (!core_str_split_once(whole, space, &kind, &tail) || !core_str_split_once(tail, space, &number, &tail)) return false;
    if (!core_str_split_once(tail, space, &line->name, &line->text) || !core_parse_u64(number, &read)) return false;
    line->number = read & UINT16_MAX;
    line->kind = core_str_eq(kind, core_str_from_cstr("page")) ? SCREENBOOK_PAGE : SCREENBOOK_BLOCK;
    return true;
}

static uint32_t screens_all(const screens_line **lines) {
    static screens_line all[SCREENS_LINES_MOST];
    static uint32_t count;
    core_str_t rest = {(const char *)face_screens_texts, face_screens_texts_len};
    *lines = all;
    if (count > 0) return count;
    while (count < SCREENS_LINES_MOST && screens_line_next(&rest, &all[count])) count++;
    return count;
}

static const screens_line *screens_text(uint8_t kind, core_str_t name) {
    const screens_line *lines = NULL;
    uint32_t count = screens_all(&lines);
    for (uint32_t index = 0; index < count; index++) {
        if (lines[index].kind == kind && core_str_eq(lines[index].name, name)) return &lines[index];
    }
    return NULL;
}

bool clubd_screens_standard(uint8_t kind, core_str_t name, core_str_t *text) {
    const screens_line *line = screens_text(kind, name);
    if (line != NULL) *text = line->text;
    return line != NULL;
}

uint32_t clubd_screens_standard_number(uint8_t kind, core_str_t name) {
    const screens_line *line = screens_text(kind, name);
    return line == NULL ? 0 : line->number;
}

bool clubd_screens_standard_at(uint8_t kind, uint32_t index, core_str_t *name, core_str_t *text) {
    const screens_line *lines = NULL;
    uint32_t count = screens_all(&lines);
    uint32_t passed = 0;
    for (uint32_t place = 0; place < count; place++) {
        if (lines[place].kind != kind) continue;
        passed++;
        if (passed <= index) continue;
        *name = lines[place].name;
        *text = lines[place].text;
        return true;
    }
    return false;
}

void clubd_screens_desk(screenfile_desk *desk, core_arena_t *room, core_arena_t *scratch) {
    *desk = (screenfile_desk){.program = clubd_program(), .room = room, .scratch = scratch};
    CORE_ARENA_START(room, screens_room);
    CORE_ARENA_START(scratch, screens_scratch);
}

static bool screens_place_fits(const screenfile_page *page, const screenbook_book *book, const screenfile_desk *desk) {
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
    if (!clubd_pages_fresh(&screens_pages, book, desk->scratch)) return false;
    pageaddress_fault fault = clubd_pages_fits(&screens_pages, page);
    if (fault != PAGEADDRESS_SOUND && desk->why != NULL) core_buf_put_str(desk->why, core_str_from_cstr(faults[fault]));
    return fault == PAGEADDRESS_SOUND;
}

static bool screens_first_open(const screenfile_page *page, core_buf_t *why) {
    if (!core_str_eq(core_str_from_cstr(page->address.pattern), core_str_from_cstr("/")) || page->need.kind == SCREENBLOCK_BASIC) return true;
    if (why != NULL) core_buf_put_str(why, core_str_from_cstr("need: the first page stays open to everybody: [\"basic\"]."));
    return false;
}

static bool screens_fits(const screenfile_desk *desk, const clubd_screens_change *change) {
    const screenfile_ask ask = {.name = change->name, .text = change->text};
    if (change->kind == SCREENBOOK_BLOCK) return screenfile_block_check(desk, &ask);
    const screenfile_page *page = change->kind == SCREENBOOK_PAGE ? screenfile_page_read(desk, &ask) : NULL;
    if (page == NULL || !screens_first_open(page, desk->why) || !screens_place_fits(page, change->book, desk)) return false;
    return clubd_screens_blocks_there(page, change, desk->why);
}

bool clubd_screens_check(const clubd_screens_change *change, core_buf_t *why) {
    core_arena_t room;
    core_arena_t scratch;
    screenfile_desk desk;
    clubd_screens_desk(&desk, &room, &scratch);
    if (change->back && change->text.len == 0) return clubd_screens_may_leave(&desk, change, why);
    desk.why = why;
    bool good = screens_fits(&desk, change);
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

bool clubd_screens_try_address(const clubd_screens_try *tried, core_buf_t *out) {
    core_arena_t room;
    core_arena_t scratch;
    screenfile_desk desk;
    if (tried->number == 0) return false;
    clubd_screens_desk(&desk, &room, &scratch);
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

static bool screens_line_fits(const screens_line *line, size_t bytes) {
    core_arena_t room;
    core_arena_t scratch;
    screenfile_desk desk;
    clubd_screens_desk(&desk, &room, &scratch);
    if (!core_arena_init(&room, screens_room, bytes)) return false;
    const clubd_screens_change itself = {.name = line->name, .text = line->text, .kind = line->kind};
    if (line->kind != SCREENBOOK_PAGE) return screens_fits(&desk, &itself);
    const screenfile_page *page = screenfile_page_read(&desk, &(screenfile_ask){.name = line->name, .text = line->text});
    if (page == NULL || !screens_first_open(page, NULL) || !clubd_pages_fresh(&screens_pages, NULL, &scratch)) return false;
    return clubd_screens_blocks_there(page, &itself, NULL);
}

core_str_t clubd_screens_unfit(size_t room) {
    const screens_line *lines = NULL;
    uint32_t count = screens_all(&lines);
    for (uint32_t index = 0; index < count; index++) {
        if (!screens_line_fits(&lines[index], room < SCREENS_ROOM_BYTES ? room : SCREENS_ROOM_BYTES)) return lines[index].name;
    }
    return (core_str_t){0};
}

static bool screens_line_stands(const screens_line *line, screenshelf *shelf) {
    static const uint32_t forms[] = {SCREENFILE_WIDE, SCREENFILE_NARROW, SCREENFILE_PRESSED};
    core_arena_t room;
    core_arena_t scratch;
    screenfile_desk desk;
    screenfile_ask ask = {.name = line->name, .text = line->text, .number = line->number};
    clubd_screens_desk(&desk, &room, &scratch);
    if (line->kind == SCREENBOOK_PAGE) return screenshelf_page(shelf, &desk, &(screenfile_ask){.name = line->name, .text = line->text}) != NULL;
    for (size_t index = 0; index < sizeof forms / sizeof forms[0]; index++) {
        ask.form = forms[index];
        CORE_ARENA_START(&room, screens_room);
        if (screenshelf_block(shelf, &desk, &ask) == NULL) return false;
    }
    return true;
}

core_str_t clubd_screens_stand(screenshelf *shelf) {
    const screens_line *lines = NULL;
    uint32_t count = screens_all(&lines);
    screenshelf_clear(shelf);
    for (uint32_t index = 0; index < count; index++) {
        if (!screens_line_stands(&lines[index], shelf)) return lines[index].name;
    }
    screenshelf_stand(shelf);
    return (core_str_t){0};
}
