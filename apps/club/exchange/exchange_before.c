#include <stdint.h>

#include "apps/club/app/club_app.h"
#include "apps/club/app/club_host_sizes.h"
#include "apps/club/clubd/clubd_kept.h"
#include "apps/club/clubd/clubd_keys.h"
#include "apps/club/clubd/clubd_page.h"
#include "apps/club/clubd/clubd_page_room.h"
#include "apps/club/clubd/file/clubd_file_keys.h"
#include "apps/club/clubd/media_page.h"
#include "apps/club/clubd/media_script.h"
#include "apps/club/exchange/exchange_before.h"
#include "apps/club/exchange/exchange_front.h"
#include "apps/club/venue/club_venue.h"
#include "lib/mod/mcpserve/mcpserve.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"
#include "systems/house/system/house_file.h"
#include "systems/house/system/house_system.h"
#include "systems/inbox/system/inbox_file.h"
#include "systems/money/system/money_file.h"
#include "systems/outside/system/outside_file.h"
#include "systems/posting/system/posting_file.h"
#include "systems/trade/system/trade_file.h"
#include "systems/venue/system/venue_file.h"

enum { BEFORE_SYSTEMS = CLUB_SYSTEMS - 1, SCREENS_ROUTES = 9, SCREENS_BINDINGS = 3 };

static const ev_system *const systems[BEFORE_SYSTEMS] = {
    &venue_file_system, &money_file_system, &outside_file_system, &exchange_front,
    &trade_file_system, &house_file_system, &posting_file_system, &inbox_file_system,
};

static const ev_application application = {
    .name = "club",
    .systems = systems,
    .system_count = BEFORE_SYSTEMS,
    .routes = club_routes,
    .route_count = CLUB_ROUTES - SCREENS_ROUTES,
};

static const evhost_config host = {
    .application = &application,
    .scratch_bytes = CLUB_SCRATCH_BYTES,
    .group_bytes = CLUB_GROUP_BYTES,
    .window_bytes = CLUB_WINDOW_BYTES,
    .block_bytes = CLUB_BLOCK_BYTES,
    .group_steps = CLUB_GROUP_STEPS,
    .wait_kinds = club_waits,
    .wait_kind_count = CLUB_HOST_WAITS,
    .head_cap = CLUB_HEAD_ROWS,
};

const root_config exchange_before_config = {
    .host = &host,
    .program = "clubd",
    .bindings = club_bindings,
    .check = club_check,
    .counts = club_counts,
    .binding_count = CLUB_BINDINGS - SCREENS_BINDINGS,
    .front = CLUB_FRONT,
    .issuer_kind = MCP_SIGNIN_ISSUER,
    .keys_selector = "signin.keys",
    .endpoints_selector = "endpoints.table",
    .pace_selector = "signin.pace",
    .settings = club_settings,
    .setting_count = CLUB_SETTINGS,
    .kept = {.selector = "mcpserve.kept", .wanted = clubd_kept_wanted, .state_bytes = sizeof(mcpserve_kept), .rows = MCPSERVE_KEPT_ROWS},
    .media_page = {.bytes = clubd_media_page, .len = CLUBD_PAGE_BYTES},
    .media_script = {.bytes = clubd_media_script, .len = CLUBD_SCRIPT_BYTES},
    .media_fate = {.context = &house_file_system, .look = house_media_fate},
    .key_page = &clubd_file_key_page,
    .key_store = &clubd_key_store,
    .club_page = &clubd_room_page,
    .identifiers = club_identifiers,
    .identifier_count = CLUB_IDENTIFIERS,
    .request_times = true,
};
