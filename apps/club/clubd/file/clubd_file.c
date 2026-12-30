#include "apps/club/clubd/file/clubd_file_keys.h"

#include <stdint.h>

#include "apps/club/app/club_app.h"
#include "apps/club/app/club_file.h"
#include "apps/club/clubd/clubd_kept.h"
#include "apps/club/clubd/clubd_keys.h"
#include "apps/club/clubd/clubd_page.h"
#include "apps/club/clubd/clubd_page_room.h"
#include "apps/club/clubd/media_page.h"
#include "apps/club/clubd/media_script.h"
#include "apps/club/clubd/watch/clubd_watch.h"
#include "apps/club/venue/club_venue.h"
#include "lib/drv/rootapp/rootapp_export.h"
#include "lib/mod/mcpserve/mcpserve.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"
#include "systems/house/system/house_file.h"
#include "systems/house/system/house_system.h"

static const root_config file_config = {
    .host = &club_file_host,
    .program = "clubd",
    .bindings = club_bindings,
    .check = club_check,
    .check_context = NULL,
    .counts = club_counts,
    .binding_count = CLUB_BINDINGS,
    .front = CLUB_FRONT,
    .issuer_kind = MCP_SIGNIN_ISSUER,
    .keys_selector = "signin.keys",
    .endpoints_selector = "endpoints.table",
    .pace_selector = "signin.pace",
    .settings = club_settings,
    .setting_count = CLUB_SETTINGS,
    .kept = {.selector = "mcpserve.kept", .wanted = clubd_kept_wanted, .state_bytes = sizeof(mcpserve_kept),
             .rows = MCPSERVE_KEPT_ROWS},
    .media_page = {.bytes = clubd_media_page, .len = CLUBD_PAGE_BYTES},
    .media_script = {.bytes = clubd_media_script, .len = CLUBD_SCRIPT_BYTES},
    .media_fate = {.context = &house_file_system, .look = house_media_fate},
    .key_page = &clubd_file_key_page,
    .key_store = &clubd_key_store,
    .club_page = &clubd_room_page,
    .watch = &clubd_watch_plan,
    .identifiers = club_identifiers,
    .identifier_count = CLUB_IDENTIFIERS,
    .request_times = true,
};

const rootapp_export simple_application = {.contract = ROOTAPP_CONTRACT,
                                            .text = {ROOTAPP_TEXT_0, ROOTAPP_TEXT_1, ROOTAPP_TEXT_2, ROOTAPP_TEXT_3},
                                            .shape = ROOTAPP_SHAPE,
                                            .config = &file_config};
