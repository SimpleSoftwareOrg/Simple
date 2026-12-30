#include "apps/club/app/club_file.h"

#include "apps/club/app/club_app.h"
#include "apps/club/app/club_host_sizes.h"
#include "systems/front/system/front_file.h"
#include "systems/house/system/house_file.h"
#include "systems/inbox/system/inbox_file.h"
#include "systems/money/system/money_file.h"
#include "systems/outside/system/outside_file.h"
#include "systems/posting/system/posting_file.h"
#include "systems/screens/system/screens_file.h"
#include "systems/trade/system/trade_file.h"
#include "systems/venue/system/venue_file.h"

static const ev_system *const file_systems[CLUB_SYSTEMS] = {
    &venue_file_system, &money_file_system,   &outside_file_system, &front_file_system,   &trade_file_system,
    &house_file_system, &posting_file_system, &inbox_file_system,   &screens_file_system,
};

static const ev_application file_application = {
    .name = "club",
    .systems = file_systems,
    .system_count = CLUB_SYSTEMS,
    .routes = club_routes,
    .route_count = CLUB_ROUTES,
};

const evhost_config club_file_host = {
    .application = &file_application,
    .scratch_bytes = CLUB_SCRATCH_BYTES,
    .group_bytes = CLUB_GROUP_BYTES,
    .window_bytes = CLUB_WINDOW_BYTES,
    .block_bytes = CLUB_BLOCK_BYTES,
    .group_steps = CLUB_GROUP_STEPS,
    .wait_kinds = club_waits,
    .wait_kind_count = CLUB_HOST_WAITS,
    .head_cap = CLUB_HEAD_ROWS,
};
