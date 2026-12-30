#include "apps/club/face/pages.h"
#include "apps/club/screens/clubd_screens.h"
#include "systems/screens/book/screens_ask/screens_club.h"

static bool club_screens_address(const screens_look *look, core_buf_t *out) {
    const clubd_screens_try tried = {.name = look->name, .text = look->text, .number = look->number, .kind = look->kind};
    return clubd_screens_try_address(&tried, out);
}

static bool club_screens_check(const screens_change *change, core_buf_t *why) {
    const clubd_screens_change asked = {.book = change->book, .name = change->name, .text = change->text, .kind = change->kind, .back = change->back};
    return clubd_screens_check(&asked, why);
}

const screens_club screens_of_the_club = {.check = club_screens_check,
                                          .standard = clubd_screens_standard,
                                          .standard_at = clubd_screens_standard_at,
                                          .address = club_screens_address,
                                          .rules = &club_documents};
