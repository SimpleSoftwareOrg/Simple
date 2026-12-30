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

typedef union club_scratch {
    mcpserve_scratch serve;
    reply_scratch reply;
    declare_scratch declare;
    signin_fetch_scratch fetch;
    signin_scratch signin;
    http_route_scratch route;
    unsigned char venue[VENUE_SCRATCH_BYTES];
    unsigned char money[MONEY_SCRATCH_BYTES];
    unsigned char outside[OUTSIDE_SCRATCH_BYTES];
    unsigned char inbox[INBOX_SCRATCH_BYTES];
    screens_ask_scratch screens;
} club_scratch;

#endif
