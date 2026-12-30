#include "apps/club/screens/clubd_screens_room.h"

static clubd_screens_room held_room;
static clubd_pages held_tried;

static clubd_screens_room *held(void) {
    if (held_room.program.program.areas != NULL) return &held_room;
    return clubd_screens_open(&held_room, sizeof held_room);
}

const screenfile_program *clubd_program(void) {
    return &held()->program.program;
}

void clubd_screens_desk(screenfile_desk *desk, core_arena_t *room, core_arena_t *scratch) {
    clubd_screens_desk_in(held(), desk, room, scratch);
}

bool clubd_screens_check(const clubd_screens_change *change, core_buf_t *why) {
    return clubd_screens_check_in(held(), change, why);
}

bool clubd_screens_try_address(const clubd_screens_try *tried, core_buf_t *out) {
    return clubd_screens_try_address_in(held(), tried, out);
}

core_str_t clubd_screens_unfit(size_t room) {
    return clubd_screens_unfit_in(held(), room);
}

core_str_t clubd_screens_stand(screenshelf *shelf) {
    return clubd_screens_stand_in(held(), shelf);
}

const clubd_pages *clubd_pages_live(const screenbook_book *book) {
    return clubd_pages_live_in(held(), book);
}

const clubd_pages *clubd_pages_live_tried(const screenbook_book *book, const clubd_pages_tried *tried) {
    return clubd_pages_tried_in(held(), &held_tried, book, tried);
}

void clubd_pages_live_close(const char *const *names, uint32_t count) {
    clubd_pages_close(&held()->pages, names, count);
    clubd_pages_close(&held_tried, names, count);
}
