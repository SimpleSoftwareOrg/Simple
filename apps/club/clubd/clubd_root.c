#include "apps/club/clubd/clubd_root.h"

#include <stdint.h>
#include <string.h>

#include "apps/club/app/club_app.h"
#include "apps/club/clubd/clubd_keys.h"
#include "apps/club/clubd/clubd_page.h"
#include "apps/club/clubd/clubd_page_blocks.h"
#include "apps/club/clubd/media_page.h"
#include "apps/club/clubd/media_script.h"
#include "apps/club/clubd/watch/clubd_watch.h"
#include "apps/club/venue/club_venue.h"
#include "lib/mod/mcpserve/mcpserve.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"
#include "systems/house/system/house_system.h"

_Static_assert(MCPSERVE_HASH_BYTES == IO_HASH_BYTES, "a kept answer is named as a blob is");

static bool club_kept_wanted(const void *state, uint32_t row, blobs_wanted *wanted) {
    const mcpserve_kept *kept = state;
    const mcpserve_kept_row *line;
    if (row >= MCPSERVE_KEPT_ROWS) return false;
    line = &kept->rows[row];
    if (line->phase != MCPSERVE_KEPT_STORED) return false;
    memset(wanted, 0, sizeof *wanted);
    wanted->stream = line->stream;
    wanted->bytes = line->bytes;
    memcpy(wanted->hash, line->hash, IO_HASH_BYTES);
    return true;
}

static bool clubd_check(void *context, char *problem, uint32_t capacity) {
    return club_check(context, problem, capacity) && clubd_blocks_check(SIZE_MAX, problem, capacity);
}

const root_config clubd_root_config = {
    .host = &club_host,
    .program = "clubd",
    .bindings = club_bindings,
    .check = clubd_check,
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
    .kept = {.selector = "mcpserve.kept", .wanted = club_kept_wanted, .state_bytes = sizeof(mcpserve_kept),
             .rows = MCPSERVE_KEPT_ROWS},
    .media_page = {.bytes = clubd_media_page, .len = CLUBD_PAGE_BYTES},
    .media_script = {.bytes = clubd_media_script, .len = CLUBD_SCRIPT_BYTES},
    .media_fate = {.context = &house_system, .look = house_media_fate},
    .key_page = &clubd_key_page,
    .key_store = &clubd_key_store,
    .club_page = &clubd_app_page,
    .watch = &clubd_watch_plan,
    .identifiers = club_identifiers,
    .identifier_count = CLUB_IDENTIFIERS,
    .request_times = true,
};
