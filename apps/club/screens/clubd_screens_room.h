#ifndef APPS_CLUB_SCREENS_CLUBD_SCREENS_ROOM_H
#define APPS_CLUB_SCREENS_CLUBD_SCREENS_ROOM_H

#include <stdbool.h>
#include <stddef.h>

#include "apps/club/screens/clubd_pages.h"
#include "apps/club/screens/clubd_program.h"
#include "apps/club/screens/clubd_screens.h"

enum { CLUBD_SCREENS_READ_BYTES = 65536, CLUBD_SCREENS_SCRATCH_BYTES = 1048576 };

typedef struct clubd_screens_room {
    _Alignas(CLUBD_PAGES_ALIGN) unsigned char read[CLUBD_SCREENS_READ_BYTES];
    _Alignas(CLUBD_PAGES_ALIGN) unsigned char scratch[CLUBD_SCREENS_SCRATCH_BYTES];
    clubd_pages pages;
    clubd_pages tried;
    clubd_pages_room work;
    clubd_program_room program;
} clubd_screens_room;

__attribute__((warn_unused_result)) clubd_screens_room *clubd_screens_open(void *room, size_t bytes);
void clubd_screens_desk_in(clubd_screens_room *held, screenfile_desk *desk, core_arena_t *room, core_arena_t *scratch);
__attribute__((warn_unused_result)) bool clubd_screens_check_in(clubd_screens_room *held, const clubd_screens_change *change, core_buf_t *why);
__attribute__((warn_unused_result)) bool clubd_screens_try_address_in(clubd_screens_room *held, const clubd_screens_try *tried, core_buf_t *out);
__attribute__((warn_unused_result)) core_str_t clubd_screens_unfit_in(clubd_screens_room *held, size_t room);
__attribute__((warn_unused_result)) core_str_t clubd_screens_stand_in(clubd_screens_room *held, screenshelf *shelf);
__attribute__((warn_unused_result)) const clubd_pages *clubd_pages_live_in(clubd_screens_room *held, const screenbook_book *book);
__attribute__((warn_unused_result)) const clubd_pages *clubd_pages_live_tried_in(clubd_screens_room *held, const screenbook_book *book,
                                                                                const clubd_pages_tried *tried);
void clubd_pages_live_close_in(clubd_screens_room *held, const char *const *names, uint32_t count);

#endif
