#include "apps/club/app/tests/club_shape_lock.h"

#include <stddef.h>

#include "apps/club/app/club_shape.h"
#include "apps/club/app/shape_lock_club.h"
#include "apps/club/app/shape_lock_front.h"
#include "apps/club/app/shape_lock_house.h"
#include "apps/club/app/shape_lock_inbox.h"
#include "apps/club/app/shape_lock_money.h"
#include "apps/club/app/shape_lock_outside.h"
#include "apps/club/app/shape_lock_posting.h"
#include "apps/club/app/shape_lock_screens.h"
#include "apps/club/app/shape_lock_trade.h"
#include "apps/club/app/shape_lock_venue.h"
#include "lib/base/core/buf.h"

static char g_lock[CLUB_SHAPE_BYTES];

static void put(core_buf_t *text, const unsigned char *bytes, size_t len) {
    core_buf_put_str(text, (core_str_t){(const char *)bytes, len});
}

core_str_t club_shape_lock(void) {
    core_buf_t text;
    if (!core_buf_init(&text, g_lock, sizeof g_lock)) return (core_str_t){NULL, 0};
    put(&text, club_shape_lock_club, club_shape_lock_club_len);
    put(&text, club_shape_lock_venue, club_shape_lock_venue_len);
    put(&text, club_shape_lock_money, club_shape_lock_money_len);
    put(&text, club_shape_lock_outside, club_shape_lock_outside_len);
    put(&text, club_shape_lock_front, club_shape_lock_front_len);
    put(&text, club_shape_lock_trade, club_shape_lock_trade_len);
    put(&text, club_shape_lock_house, club_shape_lock_house_len);
    put(&text, club_shape_lock_posting, club_shape_lock_posting_len);
    put(&text, club_shape_lock_inbox, club_shape_lock_inbox_len);
    put(&text, club_shape_lock_screens, club_shape_lock_screens_len);
    return core_buf_overflow(&text) ? (core_str_t){NULL, 0} : (core_str_t){g_lock, core_buf_len(&text)};
}
