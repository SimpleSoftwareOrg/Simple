#include "lib/view/screenfile/shelf/screenshelf.h"

#include <string.h>

void screenshelf_clear(screenshelf *shelf) {
    CORE_ARENA_START(&shelf->arena, shelf->bytes);
    shelf->standing_bytes = 0;
    shelf->standing = 0;
    shelf->count = 0;
    shelf->full = false;
}

void screenshelf_stand(screenshelf *shelf) {
    shelf->standing_bytes = core_arena_mark(&shelf->arena);
    shelf->standing = shelf->count;
}

void screenshelf_make_room(screenshelf *shelf) {
    if (!shelf->full || shelf->count == shelf->standing || !core_arena_reset_to(&shelf->arena, shelf->standing_bytes)) return;
    shelf->count = shelf->standing;
    shelf->full = false;
}

static bool shelf_is(const screenfile_ask *one, const screenfile_ask *other) {
    return one->form == other->form && one->number == other->number && core_str_eq(one->name, other->name) && core_str_eq(one->text, other->text);
}

static const screenshelf_slot *shelf_find(const screenshelf *shelf, const screenfile_ask *ask, bool page) {
    for (uint32_t index = 0; index < shelf->count; index++) {
        const screenshelf_slot *slot = &shelf->slots[index];
        if ((slot->page != NULL) == page && shelf_is(&slot->ask, ask)) return slot;
    }
    return NULL;
}

static bool shelf_keep(screenshelf *shelf, core_str_t given, core_str_t *kept) {
    char *place = core_arena_alloc(&shelf->arena, given.len + 1, 1);
    if (place == NULL) return false;
    if (given.len > 0) memcpy(place, given.ptr, given.len);
    *kept = (core_str_t){.ptr = place, .len = given.len};
    return true;
}

static screenshelf_slot *shelf_open(screenshelf *shelf, const screenfile_ask *ask) {
    if (shelf->count == SCREENSHELF_SLOTS) return NULL;
    screenshelf_slot *slot = &shelf->slots[shelf->count];
    *slot = (screenshelf_slot){.ask = *ask};
    return shelf_keep(shelf, ask->name, &slot->ask.name) && shelf_keep(shelf, ask->text, &slot->ask.text) ? slot : NULL;
}

static screenfile_desk shelf_desk(screenshelf *shelf, const screenfile_desk *desk) {
    return (screenfile_desk){.program = desk->program, .room = &shelf->arena, .scratch = desk->scratch, .keeps = true};
}

static bool shelf_read_block(screenshelf *shelf, const screenfile_desk *desk, screenshelf_slot *slot) {
    const screenfile_desk own = shelf_desk(shelf, desk);
    if (slot == NULL) return false;
    if (slot->ask.form == SCREENFILE_WIDE && !screenfile_glance_at(&own, &slot->ask, &slot->glance)) return false;
    slot->block = screenfile_block_read(&own, &slot->ask);
    return slot->block != NULL;
}

static bool shelf_read_page(screenshelf *shelf, const screenfile_desk *desk, screenshelf_slot *slot) {
    const screenfile_desk own = shelf_desk(shelf, desk);
    if (slot == NULL) return false;
    slot->page = screenfile_page_read(&own, &slot->ask);
    return slot->page != NULL;
}

static const screenshelf_slot *shelf_take(screenshelf *shelf, const screenfile_desk *desk, const screenfile_ask *ask, bool page) {
    const screenshelf_slot *found = shelf_find(shelf, ask, page);
    size_t mark = core_arena_mark(&shelf->arena);
    if (found != NULL || shelf->full) return found;
    screenshelf_slot *slot = shelf_open(shelf, ask);
    if (page ? shelf_read_page(shelf, desk, slot) : shelf_read_block(shelf, desk, slot)) {
        shelf->count++;
        return slot;
    }
    if (!core_arena_reset_to(&shelf->arena, mark)) shelf->full = true;
    return NULL;
}

static uint32_t shelf_form(const screenfile_block *wide, uint32_t form) {
    if ((form & SCREENFILE_NARROW) != 0 && wide->has_narrow) return SCREENFILE_NARROW;
    return (form & SCREENFILE_PRESSED) != 0 && wide->has_pressed ? SCREENFILE_PRESSED : SCREENFILE_WIDE;
}

static const screenshelf_slot *shelf_block(screenshelf *shelf, const screenfile_desk *desk, const screenfile_ask *ask) {
    screenfile_ask asked = *ask;
    asked.form = SCREENFILE_WIDE;
    const screenshelf_slot *wide = shelf_take(shelf, desk, &asked, false);
    if (wide == NULL) return NULL;
    asked.form = shelf_form(wide->block, ask->form);
    return asked.form == SCREENFILE_WIDE ? wide : shelf_take(shelf, desk, &asked, false);
}

const screenfile_block *screenshelf_block(screenshelf *shelf, const screenfile_desk *desk, const screenfile_ask *ask) {
    const screenshelf_slot *slot = shelf == NULL ? NULL : shelf_block(shelf, desk, ask);
    if (slot != NULL) return slot->block;
    const screenfile_block *found = screenfile_block_read(desk, ask);
    if (found != NULL && shelf != NULL) shelf->full = true;
    return found;
}

const screenfile_page *screenshelf_page(screenshelf *shelf, const screenfile_desk *desk, const screenfile_ask *ask) {
    const screenshelf_slot *slot = shelf == NULL ? NULL : shelf_take(shelf, desk, ask, true);
    if (slot != NULL) return slot->page;
    const screenfile_page *found = screenfile_page_read(desk, ask);
    if (found != NULL && shelf != NULL) shelf->full = true;
    return found;
}

bool screenshelf_glance(screenshelf *shelf, const screenfile_desk *desk, const screenfile_ask *ask, screenfile_glance *glance) {
    const screenshelf_slot *slot = shelf == NULL ? NULL : shelf_block(shelf, desk, ask);
    if (slot == NULL) return screenfile_glance_at(desk, ask, glance);
    *glance = slot->glance;
    return true;
}
