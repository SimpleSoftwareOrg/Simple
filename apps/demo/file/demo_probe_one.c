#include "apps/demo/app/demo_app.h"
#include "apps/demo/app/demo_served_sizes.h"
#include "apps/demo/file/demo_probe.h"
#include "apps/demo/file/demo_settings.h"
#include "lib/drv/rootapp/rootapp_export.h"
#include "systems/demo_front/mcp/catalog/mcp_catalog.h"
#include "systems/demo_front/system/front_file.h"
#include "systems/demo_kiosk/system/kiosk_file.h"
#include "systems/demo_tally/system/tally_served_file.h"

static const ev_system *const file_systems[] = {&kiosk_file_system, &tally_served_file_system, &demo_front_file_system};

static const ev_application file_application = {
    .name = "demo",
    .systems = file_systems,
    .system_count = sizeof file_systems / sizeof file_systems[0],
    .routes = demo_served_routes,
    .route_count = DEMO_SERVED_ROUTES,
};

static const evhost_config file_host = {
    .application = &file_application,
    .scratch_bytes = SERVED_SCRATCH_BYTES,
    .group_bytes = SERVED_GROUP_BYTES,
    .window_bytes = SERVED_WINDOW_BYTES,
    .block_bytes = SERVED_BLOCK_BYTES,
    .group_steps = SERVED_GROUP_STEPS,
    .wait_kinds = demo_served_waits,
    .wait_kind_count = DEMO_SERVED_WAITS,
};

static const root_config file_config = {
    .host = &file_host,
    .program = "demo",
    .bindings = demo_served_bindings,
    .check = demo_probe_check,
    .binding_count = DEMO_SERVED_BINDINGS,
    .front = DEMO_SERVED_FRONT,
    .issuer_kind = MCP_SIGNIN_ISSUER,
    .keys_selector = "signin.keys",
    .endpoints_selector = "endpoints.table",
    .pace_selector = "signin.pace",
    .settings = demo_first_settings,
    .setting_count = DEMO_SETTINGS,
    .request_times = true,
    .local_access = true,
    .club_page = &demo_probe_page,
    .watch = &demo_probe_watch,
};

const rootapp_export simple_application = {.contract = ROOTAPP_CONTRACT,
                                            .text = {ROOTAPP_TEXT_0, ROOTAPP_TEXT_1, ROOTAPP_TEXT_2, ROOTAPP_TEXT_3},
                                            .shape = ROOTAPP_SHAPE,
                                            .config = &file_config};
