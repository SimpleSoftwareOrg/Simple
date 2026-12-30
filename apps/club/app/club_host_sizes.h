#ifndef APPS_CLUB_APP_CLUB_HOST_SIZES_H
#define APPS_CLUB_APP_CLUB_HOST_SIZES_H

#include "apps/club/app/club_app.h"
#include "apps/club/app/club_group.h"
#include "apps/club/app/club_screens.h"
#include "lib/mod/declare/declare.h"
#include "lib/mod/http/http.h"
#include "lib/mod/mcpserve/mcpserve.h"
#include "lib/mod/mcpserve/reply/reply.h"
#include "lib/mod/signin/fetch/signin_fetch.h"
#include "lib/mod/signin/signin.h"
#include "systems/inbox/system/inbox_system.h"
#include "systems/money/system/money_system.h"
#include "systems/outside/system/outside_system.h"
#include "systems/venue/system/venue_system.h"

enum {
    CLUB_GROUP_BYTES = 4194304,
    CLUB_WINDOW_BYTES = 73728,
    CLUB_BLOCK_BYTES = 4096,
    CLUB_WINDOWS = CLUB_SYSTEMS + 1,
    CLUB_INBOX_BYTES = VENUE_INBOX_BYTES + MONEY_INBOX_BYTES + OUTSIDE_INBOX_BYTES + INBOX_INBOX_BYTES,
    CLUB_HOST_BYTES = CLUB_GROUP_BYTES + RAWFILE_COMMIT_BYTES + CLUB_WINDOWS * CLUB_WINDOW_BYTES + CLUB_INBOX_BYTES,
    CLUB_REPLAY_BYTES = 2 * (CLUB_GROUP_BYTES + RAWFILE_COMMIT_BYTES) + CLUB_WINDOWS * CLUB_WINDOW_BYTES,
    CLUB_MEMORY_BYTES = CLUB_HOST_BYTES > CLUB_REPLAY_BYTES ? CLUB_HOST_BYTES : CLUB_REPLAY_BYTES,
    CLUB_HEAD_LENGTHS = 2,
    CLUB_HEAD_ROWS = CLUB_SYSTEMS * EV_SCOPE_COUNT * CLUB_HEAD_LENGTHS
};

enum {
    CLUB_ROOM_ALIGN = 16,
    CLUB_ROOM_TWO = sizeof(mcpserve_scratch) > sizeof(reply_scratch) ? sizeof(mcpserve_scratch) : sizeof(reply_scratch),
    CLUB_ROOM_THREE = CLUB_ROOM_TWO > sizeof(declare_scratch) ? CLUB_ROOM_TWO : sizeof(declare_scratch),
    CLUB_ROOM_FOUR = CLUB_ROOM_THREE > sizeof(signin_fetch_scratch) ? CLUB_ROOM_THREE : sizeof(signin_fetch_scratch),
    CLUB_ROOM_FIVE = CLUB_ROOM_FOUR > sizeof(signin_scratch) ? CLUB_ROOM_FOUR : sizeof(signin_scratch),
    CLUB_ROOM_SIX = CLUB_ROOM_FIVE > sizeof(http_route_scratch) ? CLUB_ROOM_FIVE : sizeof(http_route_scratch),
    CLUB_ROOM_SEVEN = CLUB_ROOM_SIX > sizeof(screens_ask_scratch) ? CLUB_ROOM_SIX : sizeof(screens_ask_scratch),
    CLUB_ROOM_EIGHT = CLUB_ROOM_SEVEN > VENUE_SCRATCH_BYTES ? CLUB_ROOM_SEVEN : VENUE_SCRATCH_BYTES,
    CLUB_ROOM_NINE = CLUB_ROOM_EIGHT > MONEY_SCRATCH_BYTES ? CLUB_ROOM_EIGHT : MONEY_SCRATCH_BYTES,
    CLUB_ROOM_TEN = CLUB_ROOM_NINE > OUTSIDE_SCRATCH_BYTES ? CLUB_ROOM_NINE : OUTSIDE_SCRATCH_BYTES,
    CLUB_ROOM_MOST = CLUB_ROOM_TEN > INBOX_SCRATCH_BYTES ? CLUB_ROOM_TEN : INBOX_SCRATCH_BYTES,
    CLUB_SCRATCH_BYTES = (CLUB_ROOM_MOST + CLUB_ROOM_ALIGN - 1) / CLUB_ROOM_ALIGN * CLUB_ROOM_ALIGN
};

#endif
