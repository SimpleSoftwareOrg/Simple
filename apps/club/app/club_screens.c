#include "apps/club/face/pages.h"
#include "apps/club/screens/clubd_screens_room.h"
#include "systems/screens/book/screens_ask/screens_club.h"

_Static_assert(sizeof(clubd_screens_room) <= SCREENS_CLUB_ROOM_BYTES && _Alignof(clubd_screens_room) <= 16,
               "the screens tool gives the club room for one check, and club_scratch holds both");

static bool club_screens_address(const screens_look *look, core_buf_t *out) {
    const clubd_screens_try tried = {
        .book = look->book, .today = look->today, .name = look->name, .text = look->text, .number = look->number, .kind = look->kind};
    clubd_screens_room *held = clubd_screens_open(look->room, look->room_bytes);
    return held != NULL && clubd_screens_try_address_in(held, &tried, out);
}

static bool club_screens_check(const screens_change *change, core_buf_t *why) {
    const clubd_screens_change asked = {.book = change->book, .name = change->name, .text = change->text, .kind = change->kind, .back = change->back};
    clubd_screens_room *held = clubd_screens_open(change->room, change->room_bytes);
    return held != NULL && clubd_screens_check_in(held, &asked, why);
}

const screens_club screens_of_the_club = {.check = club_screens_check,
                                          .standard = clubd_screens_standard,
                                          .standard_at = clubd_screens_standard_at,
                                          .address = club_screens_address,
                                          .rules = &club_documents};
