#include "apps/demo/app/demo_app.h"
#include "apps/demo/app/demo_served_sizes.h"
#include "apps/demo/file/demo_parts.h"
#include "apps/demo/file/demo_settings.h"
#include "lib/drv/rootapp/rootapp_export.h"
#include "systems/demo_front/mcp/catalog/mcp_catalog.h"

enum { WIDE_GROUP_BYTES = 2 * SERVED_GROUP_BYTES };

static const evhost_config file_host = {
    .application = &demo_parts_application,
    .scratch_bytes = SERVED_SCRATCH_BYTES,
    .group_bytes = WIDE_GROUP_BYTES,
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
    .check = demo_served_check,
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
};

const rootapp_export simple_application = {.contract = ROOTAPP_CONTRACT,
                                            .text = {ROOTAPP_TEXT_0, ROOTAPP_TEXT_1, ROOTAPP_TEXT_2, ROOTAPP_TEXT_3},
                                            .shape = ROOTAPP_SHAPE,
                                            .config = &file_config};
