#include "apps/factory/root/factory_root.h"

#include <stddef.h>

#include "apps/factory/app/factory_app.h"
#include "apps/factory/root/factory_settings.h"
#include "apps/factory/root/factory_stream.h"
#include "systems/factory_front/mcp/catalog/mcp_catalog.h"

const root_config factory_root_config = {
    .host = &factory_host,
    .program = "factory",
    .bindings = factory_bindings,
    .check = factory_check,
    .check_context = NULL,
    .binding_count = FACTORY_BINDINGS,
    .drivers = factory_drivers,
    .driver_count = FACTORY_DRIVERS,
    .front = FACTORY_FRONT,
    .issuer_kind = FACTORY_MCP_SIGNIN_ISSUER,
    .keys_selector = "signin.keys",
    .endpoints_selector = "endpoints.table",
    .pace_selector = "signin.pace",
    .settings = factory_settings,
    .setting_count = FACTORY_SETTINGS,
    .local_access = true,
};
